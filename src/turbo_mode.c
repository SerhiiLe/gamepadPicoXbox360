// Фільтр клавіш для конфігурування режиму Turbo та імітації натискань в цьому режимі.

#include <hardware/timer.h>
#include <pico/time.h>
#include "turbo_mode.h"
#include "config.h"
#include "rgb_led.h"

// Флаги активності режиму Турбо для кожної конкретної кнопки
static bool turbo_a = false;
static bool turbo_b = false;
static bool turbo_x = false;
static bool turbo_y = false;
static bool turbo_lb = false;
static bool turbo_rb = false;

static uint16_t held_a = 0;
static uint16_t held_b = 0;
static uint16_t held_x = 0;
static uint16_t held_y = 0;
static uint16_t held_lb = 0;
static uint16_t held_rb = 0;
// сколько циклов надо пропускать перед началом авто нажатий, как на клавиатуре, сначала одиночные нажатия, потом автомат
static const uint16_t turbo_held_delay[] = {0, 200, 400, 800};
#define TURBO_DELAY_COUNT (sizeof(turbo_held_delay) / sizeof(turbo_held_delay[0]))
#define TURBO_DELAY_IDX_DEF (TURBO_DELAY_COUNT > 2 ? TURBO_DELAY_COUNT - 2: 0)
static uint8_t turbo_held_idx = TURBO_DELAY_IDX_DEF;

// Режими стиків (false = стандарт з deadzone + кривою, true = прямий без deadzone і кривої)
static bool stick_left_raw = false;
static bool stick_right_raw = false;
static uint8_t anti_deadzone_left = 0;
static uint8_t anti_deadzone_right = 0;
// размер ступеньки для компенсации мертвой зоны в играх, где она жестко вшита
static const float anti_deadzone[] = {0.0f, 0.06f, 0.12f, 0.18f};
#define ANTI_DEADZONE_COUNT (sizeof(anti_deadzone) / sizeof(anti_deadzone[0]))

// Режими курків (false = плавний, true = миттєвий 0/255)
static bool trigger_left_instant = false;
static bool trigger_right_instant = false;

// Швидкості авто натискань (півперіоди в мкс: ~5 Гц, ~10 Гц, ~15 Гц)
static const uint32_t turbo_half_periods_us[] = { 100000, 50000, 33000 };
#define TURBO_SPEED_COUNT (sizeof(turbo_half_periods_us) / sizeof(turbo_half_periods_us[0]))
static uint8_t turbo_speed_idx = 1; // За замовчуванням ~15 Гц

#define TURBO_STICK_THRESHOLD   20000
#define TURBO_TRIGGER_THRESHOLD 128

static bool combo_ready = true;

// Таймери для реалізації затримки видачі Back/Start в гру
static uint64_t back_press_start_us = 0;
static uint64_t start_press_start_us = 0;
static uint64_t combo_release_guard_us = 0;
static uint64_t combo_hold_guard_us = 0;

void reset_all_turbo(void) {
    turbo_a = false;
    turbo_b = false;
    turbo_x = false;
    turbo_y = false;
    turbo_lb = false;
    turbo_rb = false;
    stick_left_raw = false;
    stick_right_raw = false;
    anti_deadzone_left = 0;
    anti_deadzone_right = 0;
    turbo_held_idx = TURBO_DELAY_IDX_DEF;
    turbo_speed_idx = 1;
}

void gamepad_turbo_process(XInputReport* report, bool* override_led, uint32_t* led_out) {
    uint64_t now_us = time_us_64();

    // 1. ЗАХИСТ ВІДПУСКАННЯ КОМБІНАЦІЇ
    if (combo_release_guard_us != 0) {
        if (now_us - combo_release_guard_us < COMBO_DELAY_US) {
            // Повністю пригнічуємо кнопки, поки пальці розтискають комбінацію
            report->back = 0;
            report->start = 0;
        } else {
            combo_release_guard_us = 0; // Час захисту комбінації сплинув
        }
    }

    // імітувати утримання обох клавіш призначення режиму turbo
    if (combo_hold_guard_us != 0) {
        if (now_us - combo_hold_guard_us < COMBO_DELAY_US*2) {
            if (report->back || report->start) {
                report->back = 1;
                report->start = 1;
            }
        } else {
            combo_hold_guard_us = 0;
        }
    }

    // Відстежуємо фізичні натискання кнопок для таймерів
    if (report->back && back_press_start_us == 0)   back_press_start_us = now_us;
    if (!report->back)                              back_press_start_us = 0;
    if (report->start && start_press_start_us == 0) start_press_start_us = now_us;
    if (!report->start)                             start_press_start_us = 0;

    // Перевіряємо, чи натиснуті ОБИДВІ кнопки одночасно
    bool is_combo = report->back && report->start;

    // Перевіряємо, чи не натиснутий жоден із керуючих елементів налаштування
    bool controls_idle = !report->button_a && !report->button_b && !report->button_x &&
                         !report->button_y && !report->left_bumper && !report->right_bumper &&
                         !report->dpad_up && !report->dpad_down &&
                         !report->dpad_left && !report->dpad_right &&
                         report->left_trigger <= TURBO_TRIGGER_THRESHOLD &&
                         report->right_trigger <= TURBO_TRIGGER_THRESHOLD &&
                         report->thumb_ly <= TURBO_STICK_THRESHOLD &&
                         report->thumb_ly >= -TURBO_STICK_THRESHOLD &&
                         report->thumb_ry <= TURBO_STICK_THRESHOLD &&
                         report->thumb_ry >= -TURBO_STICK_THRESHOLD &&
                         report->thumb_lx <= TURBO_STICK_THRESHOLD &&
                         report->thumb_lx >= -TURBO_STICK_THRESHOLD &&
                         report->thumb_rx <= TURBO_STICK_THRESHOLD &&
                         report->thumb_rx >= -TURBO_STICK_THRESHOLD &&
                         !report->guide;

    if (is_combo) {
        // Якщо затиснута комбінація, блокуємо їх видачу на ПК
        report->back = 0;
        report->start = 0;
        combo_release_guard_us = now_us; // Ставимо мітку захисту відпускання
        combo_hold_guard_us = now_us;

        if (controls_idle) {
            combo_ready = true;
        } else if (combo_ready) {
            bool combo_dir = true;
            // Кнопки дії (вкл/викл турбо)
            if (report->button_a)     { turbo_a = !turbo_a;   combo_ready = false; combo_dir = turbo_a; }
            if (report->button_b)     { turbo_b = !turbo_b;   combo_ready = false; combo_dir = turbo_b; }
            if (report->button_x)     { turbo_x = !turbo_x;   combo_ready = false; combo_dir = turbo_x; }
            if (report->button_y)     { turbo_y = !turbo_y;   combo_ready = false; combo_dir = turbo_y; }
            if (report->left_bumper)  { turbo_lb = !turbo_lb; combo_ready = false; combo_dir = turbo_lb; }
            if (report->right_bumper) { turbo_rb = !turbo_rb; combo_ready = false; combo_dir = turbo_rb; }

            bool fl_limit = false;
            // Швидкість турбо (D-Pad Вверх / Вниз)
            if (report->dpad_up) {
                if (turbo_speed_idx < TURBO_SPEED_COUNT - 1) turbo_speed_idx++;
                else fl_limit = true;
                combo_ready = false;
                combo_dir = true;
            }
            if (report->dpad_down) {
                if (turbo_speed_idx > 0) turbo_speed_idx--;
                else fl_limit = true;
                combo_ready = false;
                combo_dir = false;
            }

            // задержка между нажатием кнопки и началом генерации нажатий
            if (report->dpad_right) {
                if (turbo_held_idx < TURBO_DELAY_COUNT - 1) turbo_held_idx++;
                else fl_limit = true;
                combo_ready = false;
                combo_dir = true;
            }
            if (report->dpad_left) {
                if (turbo_held_idx > 0) turbo_held_idx--;
                else fl_limit = true;
                combo_ready = false;
                combo_dir = false;
            }

            // Режим стиків (Вверх = прямий без deadzone/кривої, Вниз = стандарт)
            if (report->thumb_ly > TURBO_STICK_THRESHOLD)       { stick_left_raw = true;   combo_ready = false; combo_dir = true; }
            else if (report->thumb_ly < -TURBO_STICK_THRESHOLD) { stick_left_raw = false;  combo_ready = false; combo_dir = false; }

            if (report->thumb_ry > TURBO_STICK_THRESHOLD)       { stick_right_raw = true;  combo_ready = false; combo_dir = true; }
            else if (report->thumb_ry < -TURBO_STICK_THRESHOLD) { stick_right_raw = false; combo_ready = false; combo_dir = false; }

            // Режим стиків (Вправо = збільшити anti deadzone, Вліво = зменшити anti deadzone)
            if (report->thumb_lx > TURBO_STICK_THRESHOLD) {
                if (anti_deadzone_left < ANTI_DEADZONE_COUNT - 1) anti_deadzone_left++;
                else fl_limit = true;
                combo_ready = false;
                combo_dir = true;
            } else
            if (report->thumb_lx < -TURBO_STICK_THRESHOLD) {
                if (anti_deadzone_left > 0) anti_deadzone_left--;
                else fl_limit = true;
                combo_ready = false;
                combo_dir = false;
            }

            if (report->thumb_rx > TURBO_STICK_THRESHOLD) {
                if (anti_deadzone_right < ANTI_DEADZONE_COUNT - 1) anti_deadzone_right++;
                else fl_limit = true;
                combo_ready = false;
                combo_dir = true;
            } else
            if (report->thumb_rx < -TURBO_STICK_THRESHOLD) {
                if (anti_deadzone_right > 0) anti_deadzone_right--;
                else fl_limit = true;
                combo_ready = false;
                combo_dir = false;
            }

            // Режим курків LT / RT (плавний / миттєвий)
            if (report->left_trigger > TURBO_TRIGGER_THRESHOLD)  { trigger_left_instant = !trigger_left_instant;   combo_ready = false; combo_dir = trigger_left_instant; }
            if (report->right_trigger > TURBO_TRIGGER_THRESHOLD) { trigger_right_instant = !trigger_right_instant; combo_ready = false; combo_dir = trigger_right_instant; }

            // Полный сброс всех настроек turbo
            if (report->guide) { reset_all_turbo(); combo_ready = false; fl_limit = true; }

            if (!combo_ready) {
                // Спалах для підтвердження налаштування
                if (fl_limit) rgb_led_set_color(120,120,120);
                else
                if (combo_dir) rgb_led_set_color(120, 0, 0);
                else rgb_led_set_color(0, 0, 120);
                sleep_ms(150);
            }
        }
    } else {
        // Якщо жодна кнопка дії не натиснута, скидаємо блокування комбінації
        if (controls_idle) {
            combo_ready = true;
        }

        // --- ЛОГІКА ЗВИЧАЙНИХ НАТИСКАНЬ ЗАТРИМКИ ---
        if (combo_release_guard_us == 0) {
            // Якщо натиснуто тільки Back, і COMBO_DELAY_US мс ще НЕ пройшло — ховаємо її від ПК (чекаємо Start)
            if (report->back && !report->start) {
                if (now_us - back_press_start_us < COMBO_DELAY_US) {
                    report->back = 0;
                }
            }
            // Якщо натиснуто тільки Start, і COMBO_DELAY_US мс ще НЕ пройшло — ховаємо її від ПК (чекаємо Back)
            if (report->start && !report->back) {
                if (now_us - start_press_start_us < COMBO_DELAY_US) {
                    report->start = 0;
                }
            }
        }
    }

    // якщо активовано режим призначення кнопок turbo, то пригнічуємо всі органи керування
    if (combo_hold_guard_us != 0) {
        report->button_a = 0;
        report->button_b = 0;
        report->button_x = 0;
        report->button_y = 0;
        report->left_bumper = 0;
        report->right_bumper = 0;
        report->left_stick_click = 0;
        report->right_stick_click = 0;
        report->dpad_up = 0;
        report->dpad_down = 0;
        report->dpad_left = 0;
        report->dpad_right = 0;
        report->left_trigger = 0;
        report->right_trigger = 0;
        report->thumb_lx = 0;
        report->thumb_ly = 0;
        report->thumb_rx = 0;
        report->thumb_ry = 0;
        report->guide = 0;
        *led_out = rgb_led_color_pack(5, 5, 5);
        *override_led = true;
        return;
    }

    // --- ГЕНЕРАЦІЯ КЛІКІВ ТА ПЛАВНОЇ ІНДИКАЦІЇ ---
    uint64_t click_clock = now_us / turbo_half_periods_us[turbo_speed_idx];
    bool turbo_pulse = click_clock & 1;
    bool led_pulse = (click_clock / 2) & 1; // Частота блимання світлодіода в ритмі натискань

    *override_led = false;

    // счётчик тактов с момента нажатия
    if (report->button_a && turbo_a) held_a++; else held_a = 0;
    if (report->button_b && turbo_b) held_b++; else held_b = 0;
    if (report->button_x && turbo_x) held_x++; else held_x = 0;
    if (report->button_y && turbo_y) held_y++; else held_y = 0;
    if (report->left_bumper && turbo_lb) held_lb++; else held_lb = 0;
    if (report->right_bumper && turbo_rb) held_rb++; else held_rb = 0;

    // Перевіряємо утримання активованих Турбо-кнопок і застосовуємо автоклік
    uint16_t delay_now = turbo_held_delay[turbo_held_idx];
    if (held_a > delay_now) { report->button_a = turbo_pulse; *override_led = true; }
    if (held_b > delay_now) { report->button_b = turbo_pulse; *override_led = true; }
    if (held_x > delay_now) { report->button_x = turbo_pulse; *override_led = true; }
    if (held_y > delay_now) { report->button_y = turbo_pulse; *override_led = true; }
    if (held_lb > delay_now) { report->left_bumper  =  turbo_pulse; *override_led = true; }
    if (held_rb > delay_now) { report->right_bumper = !turbo_pulse; *override_led = true; } // Протифаза до LB для почергового L1/R1

    // Якщо в цей момент користувач утримує будь-яку активну Турбо-кнопку
    if (*override_led) {
        *led_out = led_pulse ? rgb_led_color_pack(15, 15, 15) : 0;
    }
}

TurboModeSettings turbo_is_stick_left(void)  { TurboModeSettings tm = {stick_left_raw, anti_deadzone[anti_deadzone_left]}; return tm; }
TurboModeSettings turbo_is_stick_right(void) { TurboModeSettings tm = {stick_right_raw, anti_deadzone[anti_deadzone_right]}; return tm; }
bool turbo_is_trigger_left_instant(void)     { return trigger_left_instant; }
bool turbo_is_trigger_right_instant(void)    { return trigger_right_instant; }
