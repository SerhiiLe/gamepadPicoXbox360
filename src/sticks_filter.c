// Фільтрація аналогових значень для зменшення дрижання

#include "config.h"
#include "sticks_filter.h"
#include "sticks_calib.h"

#include <math.h>

#define M_PI_F 3.14159265f

// Задаем период опроса в микросекундах (1000 = 1000 Гц, 4000 = 250 Гц)
#define POLL_INTERVAL_US 1000

typedef struct {
    float beta_scaled;  // Предрасчитанный коэффициент: beta * (1_000_000 / DT_US)
    float alpha_d;      // Предрасчитанный коэффициент сглаживания скорости
    float tau_const;    // Предрасчитанная константа: 1 / (2 * PI * dt_sec)
    float x_prev[4];    // Предыдущая позиция
    float dx_prev[4];   // Предыдущее изменение позиции (без деления на dt)
} OneEuroFilterFast;

// One Euro Fast фильтр шума (вместо простого EMA)
float one_euro_fast_update(float x, int8_t adc) {
    static bool axes_init[4] = {false, false, false, false};
    static OneEuroFilterFast axes;
    if (!axes_init[adc]) {
        float dt_sec = (float)REPORT_INTERVAL_US * 1e-6f; // Перевод мкс в секунды (1000 -> 0.001f)
        float freq = 1.0f / dt_sec;              // Частота в Гц (1000.0f)

        axes.beta_scaled = BETA * freq;            // Вшиваем частоту прямо в beta
        axes.tau_const = 1.0f / (2.0f * M_PI_F * dt_sec);

        // Считаем alpha_d один раз при старте
        float tau_d = 1.0f / (2.0f * M_PI_F * D_CUTOFF);
        axes.alpha_d = 1.0f / (1.0f + tau_d / dt_sec);

        axes.x_prev[adc] = x;
        axes.dx_prev[adc] = 0.0f;

        axes_init[adc] = true;
        return x;
    }

    // 1. Скорость изменения нормализованного сигнала
    float dx = x - axes.x_prev[adc];
    float dx_hat = axes.alpha_d * dx + (1.0f - axes.alpha_d) * axes.dx_prev[adc];

    // 2. Адаптивная частота среза (чем быстрее рывок, тем выше cutoff)
    float cutoff = MIN_CUTOFF + axes.beta_scaled * fabsf(dx_hat);

    // 3. Сглаживание с динамическим коэффициентом (одно деление на цикл)
    float alpha = cutoff / (cutoff + axes.tau_const);
    float x_hat = alpha * x + (1.0f - alpha) * axes.x_prev[adc];

    axes.x_prev[adc] = x_hat;
    axes.dx_prev[adc] = dx_hat;

    return x_hat;
}

// Нормализация сырых значений ADC в диапазон -1.0 .. 1.0 с коррекцией центра и ошибок окружности
static float normalize_axis_raw(int16_t raw_adc, int8_t adc_index) {
    if (adc_index >= 4) return 0;

    float norm = 0.0f;
    if (raw_adc < calib_ram.center[adc_index]) {
        int16_t span = calib_ram.center[adc_index] - calib_ram.min_val[adc_index];
        if (span < 1) span = 1;
        norm = (float)(raw_adc - calib_ram.center[adc_index]) / (float)span;
    } else {
        int16_t span = calib_ram.max_val[adc_index] - calib_ram.center[adc_index];
        if (span < 1) span = 1;
        norm = (float)(raw_adc - calib_ram.center[adc_index]) / (float)span;
    }

    norm = one_euro_fast_update(norm, adc_index);

    if (norm < -1.0f) norm = -1.0f;
    if (norm > 1.0f) norm = 1.0f;
    return norm;
}

// Комплексная обработка сырого значения ADC, наложение мертвой зоны, корректировки кривой и ступенька anti deadzone
void process_stick_radial(int16_t raw_x, int16_t raw_y, int8_t adcX, int8_t adcY, bool raw_mode, float anti_deadzone, int16_t *out_x, int16_t *out_y) {
    // 1. Normalize raw ADC to square domain [-1.0, 1.0]
    float u = normalize_axis_raw(raw_x, adcX);
    float v = normalize_axis_raw(raw_y, adcY);

    // 2. Map Square domain [-1.0, 1.0] to Circular domain [-1.0, 1.0] (Elliptical Grid Mapping)
    float circle_x = u * sqrtf(1.0f - (v * v * 0.5f));
    float circle_y = v * sqrtf(1.0f - (u * u * 0.5f));

    float norm_u = circle_x;
    float norm_v = circle_y;

    if (!raw_mode) {
        // 3. Radial Deadzone in Circular Domain
        float magnitude = sqrtf(circle_x * circle_x + circle_y * circle_y);
        float deadzone = (float)(DEADZONE_PERCENT) / 100.0f;

        if (magnitude < deadzone) {
            *out_x = 0;
            *out_y = 0;
            return;
        }

        float range = 1.0f - deadzone;

        float scaled_magnitude = (magnitude - deadzone) / range;
        if (scaled_magnitude > 1.0f) scaled_magnitude = 1.0f;

        // Нелинейная кривая для плавного старта без рывка: (1 - k)*x + k*x^3
        float curved_magnitude = (1.0f - STICK_CURVE_FACTOR) * scaled_magnitude
                               + STICK_CURVE_FACTOR * (scaled_magnitude * scaled_magnitude * scaled_magnitude);

        // Добавляем стартовую ступеньку и сжимаем кривую в диапазон [anti_deadzone .. 1.0]
        float final_magnitude = anti_deadzone > 0 ? 
            anti_deadzone + (1.0f - anti_deadzone) * curved_magnitude:
            curved_magnitude;

        float scale = final_magnitude / magnitude;
        norm_u = circle_x * scale;
        norm_v = circle_y * scale;
    }

    if (norm_u < -1.0f) norm_u = -1.0f;
    if (norm_u > 1.0f) norm_u = 1.0f;
    if (norm_v < -1.0f) norm_v = -1.0f;
    if (norm_v > 1.0f) norm_v = 1.0f;

    *out_x = (int16_t)(norm_u * 32767.0f);
    *out_y = (int16_t)(norm_v * 32767.0f);

}
