#include "pwm.h"

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
void pwmAttach(uint8_t pin, uint8_t channel, uint32_t freq,
               uint8_t resBits) {
    ledcAttachChannel(pin, freq, resBits, channel);
}
void pwmWrite(uint8_t pin, uint8_t channel, uint32_t duty) {
    (void)channel;
    ledcWrite(pin, duty);
}
void pwmTone(uint8_t pin, uint8_t channel, uint32_t freq) {
    (void)channel;
    ledcWriteTone(pin, freq);
}
#else
void pwmAttach(uint8_t pin, uint8_t channel, uint32_t freq,
               uint8_t resBits) {
    ledcSetup(channel, freq, resBits);
    ledcAttachPin(pin, channel);
}
void pwmWrite(uint8_t pin, uint8_t channel, uint32_t duty) {
    (void)pin;
    ledcWrite(channel, duty);
}
void pwmTone(uint8_t pin, uint8_t channel, uint32_t freq) {
    (void)pin;
    ledcWriteTone(channel, freq);
}

#endif
