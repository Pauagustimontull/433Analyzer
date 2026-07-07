/**
 * @file RFReceiver.h
 * @brief High-level RF receiver – ties CC1101, ISR, and PulseBuffer together.
 *
 * Attaches an edge-triggered interrupt on GDO0 and measures inter-edge
 * durations with microsecond resolution using ESP32's `esp_timer_get_time()`.
 */
#pragma once

#include "CC1101.h"
#include "PulseBuffer.h"

/**
 * @class RFReceiver
 * @brief Orchestrates CC1101 + ISR → PulseBuffer pipeline.
 */
class RFReceiver {
public:
    RFReceiver();

    /**
     * Initialise the CC1101 and start receiving.
     * @param freqMHz Carrier frequency (default 433.92).
     * @return true if CC1101 responded.
     */
    bool begin(float freqMHz = DEFAULT_FREQ_MHZ);

    /** Stop receiving and detach ISR. */
    void stop();

    /** Resume receiving (re-attach ISR). */
    void resume();

    /** Access the pulse buffer (for the analyzer). */
    PulseBuffer& buffer() { return _buffer; }

    /** Read current RSSI from CC1101 (dBm). */
    int16_t rssi();

    /** Check CC1101 health. */
    bool isConnected() { return _radio.isConnected(); }

    /** Get operating frequency. */
    float getFrequency() const { return _freqMHz; }

private:
    CC1101      _radio;
    PulseBuffer _buffer;
    float       _freqMHz = DEFAULT_FREQ_MHZ;
    bool        _running = false;

    /** ISR – must be static (C linkage). Instance pointer in static var. */
    static void IRAM_ATTR isr();
    static RFReceiver* _instance;
    static volatile uint32_t _lastEdgeUs;
};
