#pragma once

// === Версия прошивки ===
#define FW_VERSION      "1.0.0"
#define FW_DATE         __DATE__

// === PID регулятор ===
#define PID_KP          3.5f
#define PID_KI          0.04f
#define PID_KD          1.8f
#define PID_INTEGRAL_MAX 800.0f
#define PID_OUT_MAX     999.0f

// === Температурные ограничения ===
#define TEMP_MIN        50
#define TEMP_MAX        480
#define TEMP_DEFAULT    320
#define TEMP_STEP       5

// === Режимы сна и выключения ===
#define SLEEP_TEMP_DEFAULT      150     // Температура в режиме сна
#define SLEEP_TIMEOUT_DEFAULT   300     // Секунд до сна (5 мин)
#define OFF_TIMEOUT_DEFAULT     600     // Секунд до выключения (10 мин)

// === Калибровка (3 точки: ADC -> температура) ===
// Значения по умолчанию — требуют калибровки через меню!
#define CAL_POINT1_ADC  100
#define CAL_POINT1_TEMP 100
#define CAL_POINT2_ADC  400
#define CAL_POINT2_TEMP 250
#define CAL_POINT3_ADC  800
#define CAL_POINT3_TEMP 400

// === Тайминги ===
#define HEATER_PWM_FREQ     15000       // 15 kHz (не слышно)
#define CONTROL_LOOP_MS     50          // Период цикла PID (20 Hz)
#define TEMP_READ_MS        250         // Чтение температуры
#define DEBOUNCE_MS         30
#define BUTTON_REPEAT_MS    150         // Автоповтор при удержании

// === Дисплей ===
#define DISPLAY_WIDTH   128
#define DISPLAY_HEIGHT  32
#define DISPLAY_I2C_ADDR 0x3C

// === Зуммер ===
#define BUZZER_FREQ_HZ  2500
#define BUZZER_BEEP_MS  80
