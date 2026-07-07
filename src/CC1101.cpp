/**
 * @file CC1101.cpp
 * @brief CC1101 SPI driver implementation – OOK direct-mode reception.
 *
 * Register values derived from TI SmartRF Studio for:
 *   433.92 MHz, OOK, asynchronous serial / direct mode.
 */

#include "CC1101.h"

// ── SPI helpers ─────────────────────────────────────────────────────

void CC1101::spiWrite(uint8_t reg, uint8_t value) {
    digitalWrite(_cs, LOW);
    while (digitalRead(RF433_CC1101_MISO));   // wait for chip ready
    SPI.transfer(reg | CC1101Reg::WRITE_SINGLE);
    SPI.transfer(value);
    digitalWrite(_cs, HIGH);
}

uint8_t CC1101::spiRead(uint8_t reg) {
    digitalWrite(_cs, LOW);
    while (digitalRead(RF433_CC1101_MISO));
    SPI.transfer(reg | CC1101Reg::READ_SINGLE);
    uint8_t val = SPI.transfer(0x00);
    digitalWrite(_cs, HIGH);
    return val;
}

void CC1101::spiStrobe(uint8_t strobe) {
    digitalWrite(_cs, LOW);
    while (digitalRead(RF433_CC1101_MISO));
    SPI.transfer(strobe);
    digitalWrite(_cs, HIGH);
}

uint8_t CC1101::readStatus(uint8_t reg) {
    digitalWrite(_cs, LOW);
    while (digitalRead(RF433_CC1101_MISO));
    SPI.transfer(reg | CC1101Reg::READ_BURST);
    uint8_t val = SPI.transfer(0x00);
    digitalWrite(_cs, HIGH);
    return val;
}

// ── Hardware reset ──────────────────────────────────────────────────

void CC1101::reset() {
    digitalWrite(_cs, HIGH);
    delayMicroseconds(30);
    digitalWrite(_cs, LOW);
    delayMicroseconds(30);
    digitalWrite(_cs, HIGH);
    delayMicroseconds(45);

    spiStrobe(CC1101Reg::SRES);
    delay(10);
}

// ── Public API ──────────────────────────────────────────────────────

bool CC1101::begin(uint8_t cs, uint8_t gdo0, uint8_t gdo2,
                   uint8_t mosi, uint8_t miso, uint8_t sck) {
    _cs   = cs;
    _gdo0 = gdo0;
    _gdo2 = gdo2;

    pinMode(_cs,   OUTPUT);
    pinMode(_gdo0, INPUT);
    pinMode(_gdo2, INPUT);

    SPI.begin(sck, miso, mosi, _cs);
    SPI.setFrequency(4000000);          // 4 MHz – well within CC1101 spec
    SPI.setBitOrder(MSBFIRST);
    SPI.setDataMode(SPI_MODE0);

    reset();

    return isConnected();
}

bool CC1101::isConnected() {
    // CC1101 VERSION register should return 0x14
    uint8_t ver = readStatus(CC1101Reg::VERSION);
    return (ver == 0x14 || ver == 0x04);
}

void CC1101::setFrequency(float mhz) {
    // FREQ = (f_carrier / f_xosc) * 2^16
    // f_xosc = 26 MHz for CC1101
    uint32_t freq = static_cast<uint32_t>((mhz * 1000000.0f / 26000000.0f) * 65536.0f);
    spiWrite(CC1101Reg::FREQ2, (freq >> 16) & 0xFF);
    spiWrite(CC1101Reg::FREQ1, (freq >>  8) & 0xFF);
    spiWrite(CC1101Reg::FREQ0, (freq      ) & 0xFF);
}

void CC1101::configureOOKDirect() {
    /*
     * GDO0 = 0x0D → Serial Data Output (async, direct mode)
     * GDO2 = 0x0E → Carrier Sense
     *
     * MDMCFG2:
     *   [6:4] = 011 → OOK modulation
     *   [2:0] = 000 → No sync word
     *
     * MDMCFG4 / MDMCFG3:
     *   Receiver filter BW ≈ 325 kHz (wide enough for OOK sensors)
     *
     * PKTCTRL0:
     *   [1:0] = 10 → Infinite packet length
     *   [5:4] = 11 → Asynchronous serial mode
     *
     * AGC: Optimised for OOK – fast attack, slow decay.
     */

    spiWrite(CC1101Reg::IOCFG0,   0x0D);  // GDO0 = serial data out
    spiWrite(CC1101Reg::IOCFG2,   0x0E);  // GDO2 = carrier sense

    spiWrite(CC1101Reg::PKTCTRL0, 0x32);  // Async serial, infinite length
    spiWrite(CC1101Reg::PKTCTRL1, 0x00);  // No address check
    spiWrite(CC1101Reg::PKTLEN,   0xFF);

    spiWrite(CC1101Reg::SYNC1,    0x00);  // Sync word disabled
    spiWrite(CC1101Reg::SYNC0,    0x00);

    spiWrite(CC1101Reg::MDMCFG4,  0x87);  // RX BW ≈ 325 kHz
    spiWrite(CC1101Reg::MDMCFG3,  0x32);
    spiWrite(CC1101Reg::MDMCFG2,  0x30);  // OOK, no sync
    spiWrite(CC1101Reg::MDMCFG1,  0x22);  // 2 preamble bytes (ignored)
    spiWrite(CC1101Reg::MDMCFG0,  0xF8);

    spiWrite(CC1101Reg::CHANNR,   0x00);
    spiWrite(CC1101Reg::DEVIATN,  0x00);

    spiWrite(CC1101Reg::FREND1,   0xB6);
    spiWrite(CC1101Reg::FREND0,   0x11);

    // AGC configuration – optimized for OOK
    spiWrite(CC1101Reg::AGCCTRL2, 0x03);  // MAX_DVGA_GAIN = 0, LNA max
    spiWrite(CC1101Reg::AGCCTRL1, 0x40);  // Carrier sense relative thresh
    spiWrite(CC1101Reg::AGCCTRL0, 0x91);  // Medium hysteresis, 16 samples

    // Frequency synthesizer calibration (from SmartRF)
    spiWrite(CC1101Reg::FSCAL3,   0xEA);
    spiWrite(CC1101Reg::FSCAL2,   0x2A);
    spiWrite(CC1101Reg::FSCAL1,   0x00);
    spiWrite(CC1101Reg::FSCAL0,   0x1F);

    spiWrite(CC1101Reg::TEST2,    0x81);
    spiWrite(CC1101Reg::TEST1,    0x35);
    spiWrite(CC1101Reg::TEST0,    0x09);

    spiWrite(CC1101Reg::FSCTRL1,  0x06);
    spiWrite(CC1101Reg::FSCTRL0,  0x00);

    spiWrite(CC1101Reg::MCSM1,    0x30);  // Stay in RX after packet
    spiWrite(CC1101Reg::MCSM0,    0x18);  // Auto-calibrate on IDLE→RX

    spiWrite(CC1101Reg::FOCCFG,   0x16);
    spiWrite(CC1101Reg::BSCFG,    0x6C);

    spiWrite(CC1101Reg::WOREVT1,  0x87);
    spiWrite(CC1101Reg::WOREVT0,  0x6B);
    spiWrite(CC1101Reg::WORCTRL,  0xFB);

    spiWrite(CC1101Reg::RCCTRL1,  0x41);
    spiWrite(CC1101Reg::RCCTRL0,  0x00);
}

void CC1101::startReceive() {
    spiStrobe(CC1101Reg::SIDLE);
    spiStrobe(CC1101Reg::SFRX);
    spiStrobe(CC1101Reg::SRX);
}

void CC1101::idle() {
    spiStrobe(CC1101Reg::SIDLE);
}

int16_t CC1101::readRSSI() {
    uint8_t raw = readStatus(CC1101Reg::RSSI);
    int16_t rssi;
    if (raw >= 128) {
        rssi = static_cast<int16_t>((raw - 256) / 2 - 74);
    } else {
        rssi = static_cast<int16_t>(raw / 2 - 74);
    }
    return rssi;
}
