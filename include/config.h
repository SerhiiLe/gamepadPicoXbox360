#ifndef CONFIG_H
#define CONFIG_H

// WS2812 RGB LED (RP2040-Zero onboard NeoPixel)
#define PIN_WS2812_LED  16

// Rumble Motor PWM Output. Don`t change! Не міняти!
#define PIN_MOTOR_LEFT  17 // Сильний (низькочастотний) мотор
#define PIN_MOTOR_RIGHT 18 // Слабкий (високочастотний) мотор

// Мапінг кнопок на GPIO піни RP2040-Zero (крім зайнятих RGB=16 та ADC=26-29)
#define PIN_BTN_A      8
#define PIN_BTN_B      7
#define PIN_BTN_X      9
#define PIN_BTN_Y      6

#define PIN_BTN_LB     2
#define PIN_BTN_RB     3

#define PIN_BTN_BACK   15
#define PIN_BTN_START  5
#define PIN_BTN_GUIDE  10  // Центральна кнопка Xbox

#define PIN_BTN_LS     19  // Натискання лівого стіка
#define PIN_BTN_RS     4   // Натискання правого стіка

#define PIN_DPAD_UP    14
#define PIN_DPAD_DOWN  12
#define PIN_DPAD_LEFT  13
#define PIN_DPAD_RIGHT 11

// Цифрові кнопки, які стануть аналоговими курками LT / RT
#define PIN_BTN_LT     0
#define PIN_BTN_RT     1

// Analog Stick ADC Pins
#define ADC_STICK_LX        0 // 26  // ADC0
#define ADC_STICK_LY        1 // 27  // ADC1
#define ADC_STICK_RX        3 // 29  // ADC3
#define ADC_STICK_RY        2 // 28  // ADC2

#define INVERT_DIRECTION_LX     true
#define INVERT_DIRECTION_LY     true
#define INVERT_DIRECTION_RX     true
#define INVERT_DIRECTION_RY     true

// Analog Stick Deadzone percentage (0..100)
#define DEADZONE_PERCENT 1.5f

// Нелинейность отклика стиков (0.0f = линейный, 0.5f..0.8f = мягкий старт, 1.0f = кубический)
#define STICK_CURVE_FACTOR  0.45f

// ADC Resolution (RP2040 uses 12-bit ADC: 0..4095)
#define ADC_MIN_VALUE       18
#define ADC_MAX_VALUE       4095
#define ADC_DEFAULT_CENTER  2056

// Combo = Start + Back + target button
#define COMBO_DELAY_US 100000 // Затримка 100 мс

// Максимальная стабильность (для шумных потенциометров): min_cutoff = 1.0f, d_cutoff = 1.0f, beta = 10.0f.
// Сбалансированный универсальный вариант (без изломов): min_cutoff = 3.0f, d_cutoff = 3.0f, beta = 8.0f.
// Спортивный режим (для чистых датчиков Холла / TMR): min_cutoff = 5.0f, d_cutoff = 5.0f, beta = 5.0f.

// Нижний порог отсечения шума в фильтре (8.0f .. 1.0f Гц чем меньше, тем быстрее реакция, но больше шум)
#define MIN_CUTOFF 2.2f

// Частота пересмотра коэффициента EMA фильтра (1 .. 8 Гц)
#define D_CUTOFF 4.0f

// Коэффициент скорости — насколько быстро убирать задержку при отсечении шума (5.0f .. 30.0f)
#define BETA 15.0f

// Интервал отсылки данных. При изменении надо пересчитывать менять значения ниже
#define REPORT_INTERVAL_US  1000 // 1000 мкс = 1 мс (1000 Гц) (4000 = 250 Гц)

// сколько тиков пропускать для избежания дребезга. Если тики по 1 мс, то 6.
#define DEBOUNCE_LOCKOUT_TICKS  10

// 🔥 НАЛАШТУВАННЯ ШВИДКОСТІ НАТИСКАННЯ:
// Чим більша швидкість, тим швидше курок дотискується до максимуму.
// Значення 15.0f означає, що від 0 до 255 курок пройде приблизно за 70-80 мс. (255/15*4ms=68ms)
#define TRIGGER_SPEED_PRESS   2.5f
#define TRIGGER_SPEED_RELEASE 5.0f // Назад курок зазвичай повертається швидше (пружина)

#endif // CONFIG_H
