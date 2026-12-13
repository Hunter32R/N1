#include "settings.h"
#include "config.h"
#include <EEPROM.h>

#define SETTINGS_ADDR   0
#define SETTINGS_MAGIC  0xDEADBEEF

Settings settings;

Settings::Settings() {
    resetToDefaults();
}

void Settings::begin() {
    load();
}

void Settings::resetToDefaults() {
    data.magic = SETTINGS_MAGIC;
    data.targetTemp = TEMP_DEFAULT;
    data.sleepTemp = SLEEP_TEMP_DEFAULT;
    data.sleepTimeout = SLEEP_TIMEOUT_DEFAULT;
    data.offTimeout = OFF_TIMEOUT_DEFAULT;
    data.brightness = 200;
    data.buzzerEnabled = 1;
    data.calMask = 0;
    data.manualStart = 0;
    data.calADC[0] = CAL_POINT1_ADC;
    data.calADC[1] = CAL_POINT2_ADC;
    data.calADC[2] = CAL_POINT3_ADC;
    data.calTemp[0] = CAL_POINT1_TEMP;
    data.calTemp[1] = CAL_POINT2_TEMP;
    data.calTemp[2] = CAL_POINT3_TEMP;
    data.crc32 = calcCRC32(&data);
}

void Settings::load() {
    uint32_t magic = 0;
    EEPROM.get(SETTINGS_ADDR, magic);
    
    if (magic != SETTINGS_MAGIC) {
        resetToDefaults();
        save();
        return;
    }
    
    EEPROM.get(SETTINGS_ADDR, data);
    
    uint32_t crc = calcCRC32(&data);
    if (crc != data.crc32) {
        resetToDefaults();
        save();
    }
}

void Settings::save() {
    data.crc32 = calcCRC32(&data);

    /*
     * EEPROM.put() у STM32duino пишет байт за байтом, и КАЖДЫЙ изменившийся
     * байт стирает и перезаписывает страницу флеша (десятки мс остановки МК
     * и износ). Поэтому собираем изменения в RAM-буфере и сбрасываем во флеш
     * один раз - и только если что-то реально изменилось.
     */
    const uint8_t *p = (const uint8_t *)&data;
    eeprom_buffer_fill();
    bool changed = false;
    for (size_t i = 0; i < sizeof(Settings_t); i++) {
        if (eeprom_buffered_read_byte(SETTINGS_ADDR + i) != p[i]) {
            eeprom_buffered_write_byte(SETTINGS_ADDR + i, p[i]);
            changed = true;
        }
    }
    if (changed) eeprom_buffer_flush();
}

bool Settings::isMagicValid() const {
    return data.magic == SETTINGS_MAGIC;
}

uint32_t Settings::calcCRC32(const Settings_t* s) {
    uint32_t crc = 0xFFFFFFFF;
    const uint8_t* ptr = (const uint8_t*)s;
    size_t len = sizeof(Settings_t) - sizeof(uint32_t);
    
    for (size_t i = 0; i < len; i++) {
        crc ^= ptr[i];
        for (int j = 0; j < 8; j++) {
            crc = (crc >> 1) ^ (0xEDB88320 & (-(crc & 1)));
        }
    }
    return ~crc;
}
