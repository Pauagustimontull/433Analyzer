/**
 * @file RFReceiver.cpp
 * @brief RF Receiver implementation with edge-timing ISR.
 */

#include "RFReceiver.h"
#include <esp_timer.h>

// ── Static members for ISR context ──────────────────────────────────
RFReceiver*       RFReceiver::_instance   = nullptr;
volatile uint32_t RFReceiver::_lastEdgeUs = 0;

// ── ISR ─────────────────────────────────────────────────────────────
void IRAM_ATTR RFReceiver::isr() {
    uint32_t now = (uint32_t)esp_timer_get_time();   // µs monotonic
    uint32_t dt  = now - _lastEdgeUs;
    _lastEdgeUs  = now;

    if (dt < 50) return;                              // debounce < 50 µs

    if (dt > RF433_GAP_THRESHOLD) {
        // Gap detected – end of frame
        _instance->_buffer.markGap();
    } else {
        uint8_t level = digitalRead(_instance->_radio.getGDO0Pin());
        _instance->_buffer.push(
            (dt > 65535) ? 65535 : static_cast<uint16_t>(dt),
            level
        );
    }
}

// ── Constructor ─────────────────────────────────────────────────────
RFReceiver::RFReceiver() {
    _instance = this;   // singleton pattern for ISR access
}

// ── Public API ──────────────────────────────────────────────────────
bool RFReceiver::begin(float freqMHz) {
    _freqMHz = freqMHz;

    if (!_radio.begin()) {
        Serial.println(F("[RF] CC1101 not detected!"));
        return false;
    }

    Serial.printf("[RF] CC1101 connected. Setting %.2f MHz OOK direct mode\n", freqMHz);

    _radio.setFrequency(freqMHz);
    _radio.configureOOKDirect();
    _radio.startReceive();

    // Attach edge interrupt on GDO0
    _lastEdgeUs = (uint32_t)esp_timer_get_time();
    attachInterrupt(digitalPinToInterrupt(_radio.getGDO0Pin()), isr, CHANGE);
    _running = true;

    Serial.println(F("[RF] Receiver started – listening for OOK signals"));
    return true;
}

void RFReceiver::stop() {
    if (_running) {
        detachInterrupt(digitalPinToInterrupt(_radio.getGDO0Pin()));
        _radio.idle();
        _running = false;
    }
}

void RFReceiver::resume() {
    if (!_running) {
        _radio.startReceive();
        _lastEdgeUs = (uint32_t)esp_timer_get_time();
        attachInterrupt(digitalPinToInterrupt(_radio.getGDO0Pin()), isr, CHANGE);
        _running = true;
    }
}

int16_t RFReceiver::rssi() {
    return _radio.readRSSI();
}
