#ifndef SENSOR_READING_H
#define SENSOR_READING_H

#include <DHT.h>

// Calibrated soil moisture and rain reading.
//
// Calibration (22 Dec 2026, from live readings of this hardware):
//   Soil probe in dry air : raw ~3400      Soil probe in water : raw ~1940-2030
//   Rain board dry        : raw ~3430      Rain board wet      : raw ~1760-1900
//
// The sensors' supply currently dips every few seconds, which pulls ALL analog
// readings down by ~16% at once (dry soil then reads ~2800, dry rain ~2870).
// A dip only ever LOWERS a reading, so we keep the last FILTER_WINDOW samples
// and use the highest one: that ignores dips of up to several seconds.
// Cost: a change towards "wetter" shows up after up to FILTER_WINDOW seconds.
// Fix the power/GND wiring as well; this filter is a safety net, not a cure.

class SensorReading {
private:
    static const int FILTER_WINDOW = 8;  // samples (update() is called once per second)
    static const int OVERSAMPLE = 16;    // ADC reads averaged per sample

    DHT& dht;
    int soilPin;
    int rainPin;
    int ldrPin;

    int soilDryRaw;    // raw value that means 0% moisture
    int soilWetRaw;    // raw value that means 100% moisture
    int rainOnBelow;   // switch to "Rain" when raw drops below this
    int rainOffAbove;  // switch back to "Dry" when raw rises above this

    int soilHist[FILTER_WINDOW];
    int rainHist[FILTER_WINDOW];
    int histIdx = 0;
    int histCount = 0;
    bool raining = false;

    float lastTemp = 29.0f;
    float lastHum = 68.0f;

    int readAveraged(int pin) {
        long sum = 0;
        for (int i = 0; i < OVERSAMPLE; i++) {
            sum += analogRead(pin);
        }
        return (int)(sum / OVERSAMPLE);
    }

    int windowMax(const int* hist) {
        int m = hist[0];
        for (int i = 1; i < histCount; i++) {
            if (hist[i] > m) m = hist[i];
        }
        return m;
    }

public:
    SensorReading(DHT& dhtObj, int sPin, int rPin, int lPin,
                  int soilDry, int soilWet, int rainOn, int rainOff)
        : dht(dhtObj), soilPin(sPin), rainPin(rPin), ldrPin(lPin),
          soilDryRaw(soilDry), soilWetRaw(soilWet),
          rainOnBelow(rainOn), rainOffAbove(rainOff) {}

    // Take one filtered sample of soil and rain. Call once per sensor cycle.
    void update() {
        soilHist[histIdx] = readAveraged(soilPin);
        rainHist[histIdx] = readAveraged(rainPin);
        histIdx = (histIdx + 1) % FILTER_WINDOW;
        if (histCount < FILTER_WINDOW) histCount++;
    }

    float getTemperature() {
        float t = dht.readTemperature();
        if (!isnan(t)) {
            lastTemp = t;
        }
        return lastTemp;
    }

    float getHumidity() {
        float h = dht.readHumidity();
        if (!isnan(h)) {
            lastHum = h;
        }
        return lastHum;
    }

    int getSoilRaw() {
        if (histCount == 0) update();
        return windowMax(soilHist);
    }

    float getSoilMoisture() {
        int raw = getSoilRaw();
        float percent = (float)(soilDryRaw - raw) * 100.0f / (float)(soilDryRaw - soilWetRaw);
        return constrain(percent, 0.0f, 100.0f);
    }

    int getRainRaw() {
        if (histCount == 0) update();
        return windowMax(rainHist);
    }

    // Two thresholds (hysteresis) so a reading hovering near one line
    // does not flicker between "Rain" and "Dry".
    String getRainStatus(int rainRaw) {
        if (raining) {
            if (rainRaw > rainOffAbove) raining = false;
        } else {
            if (rainRaw < rainOnBelow) raining = true;
        }
        return raining ? "Rain" : "Dry";
    }

    float getLdrValue() {
        return (float)analogRead(ldrPin);
    }

    String getLightStatus(float lightPercent) {
        if (lightPercent > 70.0f) return "Bright";
        if (lightPercent > 30.0f) return "Medium";
        return "Dark";
    }
};

#endif
