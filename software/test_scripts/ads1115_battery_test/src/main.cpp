/**
 * ADS1115 battery test: an Arduino Nano reads a 3S LiPo through the ADS1115, using
 * three voltage dividers on the balance lead.
 *
 *   balance pin 1 (cell 1, about 4.2 V)  -> 20k / 10k divider -> ADS A0
 *   balance pin 2 (cells 1+2, about 8.4 V)  -> 20k / 10k divider -> ADS A1
 *   balance pin 3 (whole pack, about 12.6 V) -> 20k / 10k divider -> ADS A2
 *   balance ground, ADS GND and Nano GND all joined together
 *   ADS SDA -> Nano A4, ADS SCL -> Nano A5, ADS VDD -> Nano 5V
 *
 * A 20k over 10k divider gives pin voltage = battery voltage / 3. A full pack puts
 * 4.2 V on A2, which is above the ADS1115's +-4.096 V range, so we use the +-6.144 V
 * range. That is only safe with the ADS1115 powered from 5 V: an input must never go
 * above VDD + 0.3 V.
 *
 * Each cell is found by subtracting the taps: cell 1 = A0, cell 2 = A1 - A0,
 * cell 3 = A2 - A1, pack = A2.
 *
 * Open the serial monitor at 115200 baud. One line is printed per second.
 */
#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_ADS1X15.h>

// ---- Wiring and divider values ---------------------------------------------
const uint8_t ADS_ADDRESS = 0x48;               // ADDR pin to GND
const float R_TOP = 20000.0f;                   // ohms, from the battery tap to the ADS pin
const float R_BOTTOM = 10000.0f;                // ohms, from the ADS pin to ground
const float DIVIDER = (R_TOP + R_BOTTOM) / R_BOTTOM;   // 3.0, pin volts x 3 = battery volts

// ---- Calibration -------------------------------------------------------------
// Resistors are never exact. Measure each tap with a multimeter, then set each factor to
//   multimeter reading / the tap voltage printed here
// (for example 12.61 / 12.55 = 1.005) and upload again.
float CAL[3] = {1.000f, 1.000f, 1.000f};

// ---- Behaviour ---------------------------------------------------------------
const uint8_t AVERAGES = 8;                     // readings averaged per channel
const unsigned long PRINT_MS = 1000;
#define CSV_OUTPUT 0                            // 1 = print CSV lines for a spreadsheet

// ---- Limits (same numbers as CLAUDE.md) -------------------------------------
const float PACK_WARN_V = 10.8f;
const float PACK_STOP_V = 10.2f;
const float CELL_STOP_V = 3.3f;
// A LiPo cell is never outside this range. If we read one, the wiring is wrong.
const float CELL_MIN_PLAUSIBLE_V = 2.0f;
const float CELL_MAX_PLAUSIBLE_V = 4.4f;
// Raw ADC counts: 32767 is the top of the range.
const int16_t RAW_OVERRANGE = 32000;
const int16_t RAW_NEGATIVE = -200;

Adafruit_ADS1115 ads;

/**
 * Read one ADS channel several times and average it. Returns the pin voltage and
 * gives back the averaged raw count.
 */
float readPinVolts(uint8_t channel, int16_t &rawOut) {
    long sum = 0;
    for (uint8_t i = 0; i < AVERAGES; i++)
        sum += ads.readADC_SingleEnded(channel);
    rawOut = (int16_t)(sum / AVERAGES);
    return ads.computeVolts(rawOut);
}

void setup() {
    Serial.begin(115200);
    while (!Serial && millis() < 2000) {
    }

    Wire.begin();
    while (!ads.begin(ADS_ADDRESS)) {
        Serial.println("ADS1115 not found at 0x48. Check SDA to A4, SCL to A5, 5V and GND.");
        delay(2000);
    }
    ads.setGain(GAIN_TWOTHIRDS);                // +-6.144 V, 0.1875 mV per count
    ads.setDataRate(RATE_ADS1115_128SPS);

#if CSV_OUTPUT
    Serial.println("ms,raw0,raw1,raw2,pin0_V,pin1_V,pin2_V,cell1_V,cell2_V,cell3_V,pack_V,status");
#else
    Serial.println("ADS1115 battery test. Divider 20k/10k, gain +-6.144 V.");
    Serial.println("Check each divider output with a multimeter before you trust this.");
#endif
}

void loop() {
    static unsigned long lastPrint = 0;
    if (millis() - lastPrint < PRINT_MS)
        return;
    lastPrint = millis();

    int16_t raw[3];
    float pin[3];       // voltage at each ADS pin
    float tap[3];       // battery voltage at each balance tap, after the divider and calibration
    for (uint8_t i = 0; i < 3; i++) {
        pin[i] = readPinVolts(i, raw[i]);
        tap[i] = pin[i] * DIVIDER * CAL[i];
    }

    float cell[3] = {tap[0], tap[1] - tap[0], tap[2] - tap[1]};
    float pack = tap[2];

    float cellMin = cell[0], cellMax = cell[0];
    bool over = false, negative = false, implausible = false;
    for (uint8_t i = 0; i < 3; i++) {
        if (cell[i] < cellMin)
            cellMin = cell[i];
        if (cell[i] > cellMax)
            cellMax = cell[i];
        if (raw[i] >= RAW_OVERRANGE)
            over = true;
        if (raw[i] < RAW_NEGATIVE)
            negative = true;
        if (cell[i] < CELL_MIN_PLAUSIBLE_V || cell[i] > CELL_MAX_PLAUSIBLE_V)
            implausible = true;
    }

    const char *status;
    if (over)
        status = "OVERRANGE: an input is at the top of the range, check the divider and 5V";
    else if (negative)
        status = "NEGATIVE: check divider wiring and that all grounds are joined";
    else if (implausible)
        status = "CELLS OUT OF RANGE: check the A0, A1, A2 order and the balance plug";
    else if (pack < PACK_STOP_V || cellMin < CELL_STOP_V)
        status = "STOP: battery too low";
    else if (pack < PACK_WARN_V)
        status = "LOW: warn";
    else
        status = "OK";

#if CSV_OUTPUT
    Serial.print(millis());
    for (uint8_t i = 0; i < 3; i++) {
        Serial.print(',');
        Serial.print(raw[i]);
    }
    for (uint8_t i = 0; i < 3; i++) {
        Serial.print(',');
        Serial.print(pin[i], 4);
    }
    for (uint8_t i = 0; i < 3; i++) {
        Serial.print(',');
        Serial.print(cell[i], 3);
    }
    Serial.print(',');
    Serial.print(pack, 3);
    Serial.print(',');
    Serial.println(status);
#else
    for (uint8_t i = 0; i < 3; i++) {
        Serial.print("A");
        Serial.print(i);
        Serial.print(" raw ");
        Serial.print(raw[i]);
        Serial.print(" pin ");
        Serial.print(pin[i], 4);
        Serial.print(" V tap ");
        Serial.print(tap[i], 3);
        Serial.println(" V");
    }
    Serial.print("cells ");
    Serial.print(cell[0], 3);
    Serial.print(" ");
    Serial.print(cell[1], 3);
    Serial.print(" ");
    Serial.print(cell[2], 3);
    Serial.print(" V | pack ");
    Serial.print(pack, 3);
    Serial.print(" V | spread ");
    Serial.print((cellMax - cellMin) * 1000.0f, 0);
    Serial.print(" mV | ");
    Serial.println(status);
    Serial.println();
#endif
}
