#pragma once

#define FW_VERSION      "1.9.0"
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
// Калибровка по трём ФИКСИРОВАННЫМ температурам. Пользователь для каждой
// подбирает уровень АЦП: прошивка держит жало на этом уровне, а человек
// поднимает/опускает его, пока образцовый термометр не покажет нужные градусы.
// Значения АЦП ниже - примерные, нужны только пока калибровка не выполнена.
#define CAL_POINT1_TEMP 250
#define CAL_POINT2_TEMP 300
#define CAL_POINT3_TEMP 350
#define CAL_POINT1_ADC  400
#define CAL_POINT2_ADC  560
#define CAL_POINT3_ADC  680
#define CAL_ADC_MIN     100
#define CAL_ADC_MAX     (SENSOR_OPEN_ADC - 150)   // выше - близко к обрыву датчика
#define CAL_ADC_STABLE  4                          // |АЦП - цель| не больше: «вышли на уровень»
#define CAL_TIMEOUT_MS  120000UL                   // нет нажатий - калибровка прерывается, нагрев выключается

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
// «Нет нагрева»: мощность >= NOHEAT_POWER_PCT непрерывно NOHEAT_TIME_S секунд,
// а температура выросла меньше чем на NOHEAT_MIN_RISE_C - нагреватель оборван
// или датчик не греется вместе с жалом. Нагрев блокируется до нажатия ENTER.
#define NOHEAT_POWER_PCT    90
#define NOHEAT_TIME_S       20
#define NOHEAT_MIN_RISE_C   10.0f
#define NOHEAT_MAX_TEMP_C   200.0f   // выше - большая тепловая нагрузка допустима, не считаем
#define DEBOUNCE_MS         30

// === Кнопки ===
// «+» / «−» срабатывают сразу при нажатии, при удержании идёт автоповтор
// с ускорением. ENTER: короткое нажатие - по отпусканию, долгое - по удержанию.
#define BUTTON_LONG_MS              700
#define BUTTON_REPEAT_START_MS      400
#define BUTTON_REPEAT_SLOW_MS       140
#define BUTTON_REPEAT_FAST_MS       60
#define BUTTON_REPEAT_FAST_AFTER_MS 1600

// === Дисплей ===
#define DISPLAY_WIDTH   128
#define DISPLAY_HEIGHT  32
#define DISPLAY_I2C_ADDR 0x3C

// === Зуммер ===
#define BUZZER_FREQ_HZ  2500
#define BUZZER_BEEP_MS  80
