#pragma once
#include <Arduino.h>

// Структура настроек, сохраняемых во Flash
typedef struct {
    uint32_t magic;             // 0xDEADBEEF — маркер валидности
    int16_t  targetTemp;        // Целевая температура
    int16_t  sleepTemp;         // Температура сна
    uint16_t sleepTimeout;      // Таймаут сна (сек)
    uint16_t offTimeout;        // Таймаут выключения (сек)
    uint8_t  brightness;        // Яркость дисплея (0-255)
    uint8_t  buzzerEnabled;     // 0/1
    uint16_t calADC[3];         // Калибровка: ADC
    int16_t  calTemp[3];        // Калибровка: Температура
    uint32_t crc32;             // Контрольная сумма
} Settings_t;

class Settings {
public:
    Settings();
    void begin();
    void load();
    void save();
    void resetToDefaults();
    
    Settings_t data;
    
private:
    uint32_t calcCRC32(const Settings_t* s);
    bool isMagicValid() const;
};

extern Settings settings;
