#pragma once

#define FW_VERSION      "1.7.0"
#define FW_DATE         __DATE__

// === PID регулятор (выход 0..999 = скважность ШИМ) ===
// Единицы: Kp - единиц выхода на 1 °C, Ki - на °C*с, Kd - на °C/с.
// Ti = Kp/Ki = 10 с, Td = Kd/Kp ~ 0.33 с. Подстройка: см. README.
#define PID_KP          15.0f
#define PID_KI          1.5f
#define PID_KD          5.0f
#define PID_I_MAX       800.0f   // потолок интегральной части (в единицах выхода)
#define PID_I_WINDOW    30.0f    // интегрируем только при |ошибка| < 30 °C
#define PID_D_FILTER    0.3f     // сглаживание производной (0..1, меньше = сильнее)
#define PID_OUT_MAX     999.0f

// === Температурные ограничения ===
#define TEMP_MIN        50
#define TEMP_MAX        480
#define TEMP_DEFAULT    320
#define TEMP_STEP       5

// === Режимы сна ===
#define SLEEP_TEMP_DEFAULT      150
#define SLEEP_TIMEOUT_DEFAULT   300
#define OFF_TIMEOUT_DEFAULT     600

// === Калибровка (3 точки: ADC -> температура) ===
#define CAL_POINT1_ADC  100
#define CAL_POINT1_TEMP 100
#define CAL_POINT2_ADC  400
#define CAL_POINT2_TEMP 250
#define CAL_POINT3_ADC  800
#define CAL_POINT3_TEMP 400

// === Тайминги ===
#define HEATER_PWM_FREQ     15000

#define STATE_LOOP_MS       50     // опрос вибро/кнопок и автомат состояний
#define CONTROL_LOOP_MS     100    // цикл: пауза нагрева -> замер -> ПИД -> нагрев
#define TEMP_SETTLE_US      3000   // пауза после отключения нагрева до замера (мкс)
#define TEMP_SAMPLES        16     // замеров АЦП за цикл
#define TEMP_TRIM           3      // отбрасывать столько минимумов и максимумов
#define VIN_EVERY_N_CYCLES  5      // напряжение питания измеряем раз в N циклов

// === Датчик тока (PA3, выход ОУ) ===
// ОУ усиливает падение на шунте 0.01 Ом; 0.5 В/А = 0.01 Ом * усиление 50.
// Ток меряем импульсом 100% ШИМ, пока нагрев штатно выключен на время
// замера температуры: постоянный ток даёт точный отсчёт без усреднения
// по скважности. Показываем средний ток = пиковый * скважность.
#define CURR_SENSE_V_PER_A  0.50f
#define CURR_EVERY_N_CYCLES 5      // раз в N циклов (0.5 с при цикле 100 мс)
#define CURR_SETTLE_US      1000   // пауза после включения ключа до замера
#define CURR_SAMPLES        8      // отсчётов АЦП за один замер

// === Защита ===
#define SENSOR_OPEN_ADC     4085   // АЦП выше этого = обрыв датчика, нагрев выключен
#define OVERTEMP_CUTOFF     500.0f // выше - нагрев выключен до остывания на 30 °C
#define DEBOUNCE_MS         30
#define BUTTON_REPEAT_MS    150

// === Дисплей ===
#define DISPLAY_WIDTH   128
#define DISPLAY_HEIGHT  32
#define DISPLAY_I2C_ADDR 0x3C

// === Зуммер ===
#define BUZZER_FREQ_HZ  2500
#define BUZZER_BEEP_MS  80
