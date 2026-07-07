/**
 * @file main.cpp
 * @brief rf433-sniffer entry point.
 *
 * Pipeline:
 *   CC1101 (OOK direct) → ISR → PulseBuffer → PulseAnalyzer →
 *   DecoderRegistry → JSON → Serial
 *
 * Interactive serial commands:
 *   discover   – Deep analysis of next captured frame
 *   learn [N]  – Accumulate N captures and infer protocol structure
 *   stop       – Cancel learn session
 *   status     – Show statistics and RSSI
 *   raw        – Dump next frame as raw pulse durations
 *   help       – Show command list
 *
 * Adding a new protocol:
 *   1. Create YourProtocol.h/.cpp in Protocols/
 *   2. Inherit from Decoder, implement detect/decode/toJSON/print
 *   3. Add a static instance below and register with registry.add()
 *   That's it. No other files need modification.
 */

#include <Arduino.h>
#include "Config.h"
#include "RFReceiver.h"
#include "Analyzer/PulseAnalyzer.h"
#include "Analyzer/ReverseEngineer.h"
#include "DecoderRegistry.h"

// ── Protocol includes ───────────────────────────────────────────────
#include "Protocols/Oregon.h"
#include "Protocols/FineOffset.h"
#include "Protocols/LaCrosse.h"
#include "Protocols/Nexus.h"
#include "Protocols/Rubicson.h"
#include "Protocols/Inkbird.h"
#include "Protocols/Ambient.h"
#include "Protocols/UnknownPWM.h"
#include "Protocols/UnknownManchester.h"
#include "Protocols/UnknownDistance.h"

// ═════════════════════════════════════════════════════════════════════
//  STATIC ALLOCATION – Zero heap, deterministic RAM
// ═════════════════════════════════════════════════════════════════════

// Core objects
static RFReceiver      receiver;
static PulseAnalyzer   analyzer;
static DecoderRegistry registry;
static ReverseEngineer reverseEng;

// Protocol decoders – static instances, no new/delete
static OregonDecoder          dec_oregon;
static FineOffsetDecoder      dec_fineOffset;
static LaCrosseDecoder        dec_lacrosse;
static NexusDecoder           dec_nexus;
static RubicsonDecoder        dec_rubicson;
static InkbirdDecoder         dec_inkbird;
static AmbientDecoder         dec_ambient;
static UnknownPWMDecoder      dec_unknownPWM;
static UnknownManchesterDecoder dec_unknownManchester;
static UnknownDistanceDecoder dec_unknownDistance;

// Frame extraction buffers (static)
static uint16_t frameDurations[RF433_MAX_PULSES];
static uint8_t  frameLevels[RF433_MAX_PULSES];

// JSON output buffer
static char jsonBuf[RF433_JSON_BUFFER];

// Serial command buffer
static char cmdBuf[64];
static size_t cmdPos = 0;

// ── Operating modes ─────────────────────────────────────────────────
enum class Mode : uint8_t {
    NORMAL,       // Decode known protocols, log JSON
    DISCOVER,     // Deep-analyse next frame, then return to NORMAL
    LEARN,        // Accumulate frames for statistical analysis
    RAW           // Dump next frame as raw pulses, then return to NORMAL
};
static Mode currentMode = Mode::NORMAL;

// Stats
static uint32_t frameCount    = 0;
static uint32_t decodedCount  = 0;
static uint32_t unknownCount  = 0;
static uint32_t lastStatsMs   = 0;

// ═════════════════════════════════════════════════════════════════════
//  SERIAL COMMAND PARSER
// ═════════════════════════════════════════════════════════════════════

static void printHelp() {
    Serial.println(F("\n┌─────────────────────────────────────────┐"));
    Serial.println(F("│         rf433-sniffer COMMANDS           │"));
    Serial.println(F("├─────────────────────────────────────────┤"));
    Serial.println(F("│ discover     Deep-analyse next signal   │"));
    Serial.println(F("│ learn [N]    Learn device (N captures)  │"));
    Serial.println(F("│ stop         Cancel learn session       │"));
    Serial.println(F("│ status       Show stats & RSSI          │"));
    Serial.println(F("│ raw          Dump next frame as pulses  │"));
    Serial.println(F("│ help         Show this message          │"));
    Serial.println(F("└─────────────────────────────────────────┘"));
}

static void printStatus() {
    int16_t rssi = receiver.rssi();
    Serial.println(F("\n────────── STATUS ──────────"));
    Serial.printf("  Mode:             %s\n",
        currentMode == Mode::NORMAL   ? "NORMAL" :
        currentMode == Mode::DISCOVER ? "DISCOVER (waiting)" :
        currentMode == Mode::LEARN    ? "LEARN (accumulating)" :
                                        "RAW (waiting)");
    Serial.printf("  Frames captured:  %lu\n", (unsigned long)frameCount);
    Serial.printf("  Decoded (known):  %lu\n", (unsigned long)decodedCount);
    Serial.printf("  Unknown signals:  %lu\n", (unsigned long)unknownCount);
    Serial.printf("  Current RSSI:     %d dBm\n", rssi);
    Serial.printf("  Free heap:        %lu bytes\n", (unsigned long)ESP.getFreeHeap());
    Serial.printf("  Uptime:           %lu s\n", (unsigned long)(millis() / 1000));
    if (reverseEng.isLearning()) {
        const LearnResult& lr = reverseEng.learnState();
        Serial.printf("  Learn progress:   %u / %u\n",
                      (unsigned)lr.captureCount, (unsigned)lr.targetCount);
    }
    Serial.println(F("───────────────────────────\n"));
}

static void processCommand(const char* cmd) {
    // Trim whitespace
    while (*cmd == ' ' || *cmd == '\t') cmd++;

    if (strncmp(cmd, "help", 4) == 0) {
        printHelp();
    }
    else if (strncmp(cmd, "discover", 8) == 0) {
        currentMode = Mode::DISCOVER;
        Serial.println(F("[MODE] DISCOVER – waiting for next signal..."));
    }
    else if (strncmp(cmd, "learn", 5) == 0) {
        int n = 50;   // default captures
        const char* arg = cmd + 5;
        while (*arg == ' ') arg++;
        if (*arg >= '0' && *arg <= '9') {
            n = atoi(arg);
            if (n < 5)   n = 5;
            if (n > RE_MAX_CAPTURES) n = RE_MAX_CAPTURES;
        }
        currentMode = Mode::LEARN;
        reverseEng.learnStart((size_t)n);
    }
    else if (strncmp(cmd, "stop", 4) == 0) {
        if (reverseEng.isLearning()) {
            reverseEng.learnFinish();
        }
        currentMode = Mode::NORMAL;
        Serial.println(F("[MODE] Returned to NORMAL"));
    }
    else if (strncmp(cmd, "status", 6) == 0) {
        printStatus();
    }
    else if (strncmp(cmd, "raw", 3) == 0) {
        currentMode = Mode::RAW;
        Serial.println(F("[MODE] RAW – will dump next frame as pulses..."));
    }
    else {
        Serial.printf("[CMD] Unknown command: '%s' – type 'help'\n", cmd);
    }
}

static void checkSerial() {
    while (Serial.available()) {
        char c = Serial.read();
        if (c == '\n' || c == '\r') {
            if (cmdPos > 0) {
                cmdBuf[cmdPos] = '\0';
                processCommand(cmdBuf);
                cmdPos = 0;
            }
        } else if (cmdPos < sizeof(cmdBuf) - 1) {
            cmdBuf[cmdPos++] = c;
        }
    }
}

// ═════════════════════════════════════════════════════════════════════
//  RAW DUMP
// ═════════════════════════════════════════════════════════════════════

static void dumpRaw(const uint16_t* dur, const uint8_t* lvl, size_t count) {
    Serial.println(F("\n────────── RAW PULSE DUMP ──────────"));
    Serial.printf("Pulses: %u\n", (unsigned)count);
    for (size_t i = 0; i < count; i++) {
        Serial.printf("%c%u ", lvl[i] ? '+' : '-', dur[i]);
        if ((i + 1) % 16 == 0) Serial.println();
    }
    Serial.println(F("\n────────────────────────────────────"));
}

// ═════════════════════════════════════════════════════════════════════
//  SETUP
// ═════════════════════════════════════════════════════════════════════

void setup() {
    Serial.begin(115200);
    delay(1000);

    Serial.println(F("\n"));
    Serial.println(F("╔═══════════════════════════════════════════════╗"));
    Serial.println(F("║           rf433-sniffer v2.0.0                ║"));
    Serial.println(F("║     CC1101 OOK Signal Analyzer for ESP32      ║"));
    Serial.println(F("║   Static alloc · Discover · Learn modes       ║"));
    Serial.println(F("╚═══════════════════════════════════════════════╝"));
    Serial.println();

    // ── Register decoders (static instances, no heap) ───────────────
    // ORDER: Most specific → least specific → unknown catch-all
    registry.add(&dec_oregon);
    registry.add(&dec_fineOffset);
    registry.add(&dec_lacrosse);
    registry.add(&dec_nexus);
    registry.add(&dec_rubicson);
    registry.add(&dec_inkbird);
    registry.add(&dec_ambient);

    // Catch-all inference decoders (always last)
    registry.add(&dec_unknownPWM);
    registry.add(&dec_unknownManchester);
    registry.add(&dec_unknownDistance);

    Serial.printf("[INIT] %u decoders registered (static, zero heap)\n",
                  (unsigned)registry.count());
    Serial.printf("[INIT] Free heap: %lu bytes\n",
                  (unsigned long)ESP.getFreeHeap());

    // ── Initialize CC1101 ───────────────────────────────────────────
    if (!receiver.begin(DEFAULT_FREQ_MHZ)) {
        Serial.println(F("[FATAL] CC1101 initialization failed!"));
        Serial.println(F("        Check SPI wiring:"));
        Serial.printf( "        CS=%d  GDO0=%d  MOSI=%d  MISO=%d  SCK=%d\n",
                        RF433_CC1101_CS, RF433_CC1101_GDO0,
                        RF433_CC1101_MOSI, RF433_CC1101_MISO,
                        RF433_CC1101_SCK);
        while (true) { delay(1000); Serial.print('.'); }
    }

    Serial.printf("[INIT] Listening on %.2f MHz – OOK direct mode\n",
                  DEFAULT_FREQ_MHZ);

    printHelp();
    Serial.println(F("[INIT] Ready. Waiting for signals...\n"));
    lastStatsMs = millis();
}

// ═════════════════════════════════════════════════════════════════════
//  MAIN LOOP
// ═════════════════════════════════════════════════════════════════════

void loop() {
    // ── Serial command polling ──────────────────────────────────────
    checkSerial();

    // ── Check for captured frame ────────────────────────────────────
    if (!receiver.buffer().frameReady()) {
        delay(1);
        return;
    }

    size_t pulseCount = receiver.buffer().extractFrame(
        frameDurations, frameLevels, RF433_MAX_PULSES
    );

    if (pulseCount < RF433_MIN_PULSES) return;
    frameCount++;

    // ── Analyse pulse train ─────────────────────────────────────────
    AnalysisResult analysis;
    bool analysed = analyzer.analyse(frameDurations, frameLevels,
                                      pulseCount, analysis);

    // ── Mode-dependent processing ───────────────────────────────────

    switch (currentMode) {

        // ── RAW: dump and return to normal ──────────────────────────
        case Mode::RAW:
            dumpRaw(frameDurations, frameLevels, pulseCount);
            if (analysed) PulseAnalyzer::printResult(analysis);
            currentMode = Mode::NORMAL;
            break;

        // ── DISCOVER: deep analysis of one frame ────────────────────
        case Mode::DISCOVER: {
            if (!analysed) {
                Serial.printf("[DISCOVER] Frame unclassifiable (%u pulses)\n",
                              (unsigned)pulseCount);
                break;
            }
            DiscoverResult disc;
            if (reverseEng.discover(analysis, disc)) {
                ReverseEngineer::printDiscover(disc);
            } else {
                Serial.println(F("[DISCOVER] Could not decode bits"));
                PulseAnalyzer::printResult(analysis);
            }
            currentMode = Mode::NORMAL;
            Serial.println(F("[MODE] Returned to NORMAL"));
            break;
        }

        // ── LEARN: accumulate frames ────────────────────────────────
        case Mode::LEARN: {
            if (!analysed) break;

            bool done = reverseEng.learnFeed(analysis);
            if (done) {
                // learnFinish() already prints results
                currentMode = Mode::NORMAL;
                Serial.println(F("[MODE] Returned to NORMAL"));
            }
            break;
        }

        // ── NORMAL: protocol decode chain ───────────────────────────
        case Mode::NORMAL:
        default: {
            if (!analysed) return;

            Decoder* matched = registry.process(analysis);
            if (matched) {
                bool isUnknown = (strncmp(matched->name(), "Unknown", 7) == 0);
                if (isUnknown) unknownCount++;
                else           decodedCount++;

                matched->print();

                size_t jsonLen = matched->toJSON(jsonBuf, sizeof(jsonBuf));
                if (jsonLen > 0) Serial.println(jsonBuf);
            } else {
                unknownCount++;
            }
            break;
        }
    }

    // ── Periodic stats (every 60s) ──────────────────────────────────
    if (millis() - lastStatsMs > 60000) {
        lastStatsMs = millis();
        printStatus();
    }
}
