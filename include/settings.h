#pragma once
#include <Arduino.h>

typedef struct {
    uint32_t magic;
    int16_t  targetTemp;
    int16_t  sleepTemp;
    uint16_t sleepTimeout;
    uint16_t offTimeout;
    uint8_t  brightness;
    uint8_t  buzzerEnabled;
    uint8_t  calMask;       // бит i = точка i откалибрована по реальному АЦП
    uint8_t  manualStart;   // 0 = автозапуск по вибрации включён (по умолчанию), 1 = только кнопкой
    uint16_t calADC[3];
    int16_t  calTemp[3];
    uint32_t crc32;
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
