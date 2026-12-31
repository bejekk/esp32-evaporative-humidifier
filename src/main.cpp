#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <Update.h>
#include <Preferences.h>
#include <BLE.h>
#include <psa/crypto.h>
#include <esp_timer.h>
#include <driver/gpio.h>
#include <rom/ets_sys.h>
#include <time.h>
#include <math.h>

#include "config.h"
#include "web_ui.h"

// --- Xiaomi GATT UUIDs (one-time boot / manual Refresh) & passive BLE broadcast UUIDs ---
static const BLEUUID XIAOMI_SVC_UUID("ebe0ccb0-7a0a-4b0c-8a1a-6ff2997da3a6");
static const BLEUUID XIAOMI_DATA_UUID("ebe0ccc1-7a0a-4b0c-8a1a-6ff2997da3a6");
static const BLEUUID MIBEACON_UUID((uint16_t)0xFE95);
static const BLEUUID PVVX_ATC_UUID((uint16_t)0x181A);
static const BLEUUID BTHOME_UUID((uint16_t)0xFCD2);
static constexpr uint32_t PASSIVE_SCAN_INTERVAL_MS = 45000;  // every 45 s - zero Wi-Fi interference
static constexpr uint32_t PASSIVE_SCAN_DURATION_MS = 3200;   // catches MiBeacon packet (~2.5 s interval)
static constexpr uint32_t HISTORY_LOG_INTERVAL_MS = 60000;

// --- State Structures ---
struct HistoryPoint {
    uint8_t humidity;
    float tempC;
    uint32_t ts; // Unix timestamp (seconds, 0 if NTP not synced yet)
};

struct Settings {
    bool power = true;
    bool autoMode = true;       // true = AUTO (hysteresis), false = MANUAL
    int targetHumidity = 50;    // 30..80 %
    int hysteresis = 2;         // 1..10 % (on <= target-hyst, off >= target+hyst)
    int autoPwm = 75;           // 20..100 %
    int manualPwm = 50;         // 0..100 %
    bool nightMode = false;
    int nightMaxPwm = 35;       // 20..60 %
    float filterHours = 0.0f;
    String sensorSource = "auto"; // "auto" (Xiaomi -> BME280 fallback), "xiaomi", "bme280"
};

struct BmeState {
    bool ok = false;
    uint8_t addr = 0;
    uint8_t chipId = 0;
    float tempC = NAN;
    float humidity = NAN;
    float pressureHpa = NAN;
    uint32_t lastReadMs = 0;
};

struct SensorState {
    bool valid = false;
    bool bleBusy = false;
    float tempC = NAN;
    uint8_t humidity = 0;
    uint16_t batteryMv = 0;
    uint8_t batteryPct = 0;
    int8_t bleRssi = 0;
    uint32_t lastReadMs = 0;
    uint32_t okCount = 0;
    uint32_t failCount = 0;
    String lastError = "";
    String format = "";
};

// --- Global Objects ---
WebServer server(80);
Preferences prefs;
Adafruit_BME280 bme;
SemaphoreHandle_t stateMutex = nullptr;

Settings cfg;
SensorState sensor;
BmeState bmeState;
HistoryPoint xiaomiHistBuf[HISTORY_CAPACITY];
size_t xiaomiHistCount = 0;
size_t xiaomiHistHead = 0;
HistoryPoint bmeHistBuf[HISTORY_CAPACITY];
size_t bmeHistCount = 0;
size_t bmeHistHead = 0;

// --- Runtime State ---
bool autoHumidifying = false;
int appliedPwm = 0;
uint32_t currentRpm = 0;
bool fanStall = false;
unsigned long stallStartMs = 0;
unsigned long timerEndMs = 0;       // 0 = timer off
bool timerActive = false;

volatile bool blePollNow = true;
volatile bool otaInProgress = false;

// --- 25 kHz Crosstalk-Immune RPM Measurement (LOW-state sampling via esp_timer) ---
// A 25 kHz PWM crosstalk spike lasts < 20 us, whereas a genuine open-collector TACH pulse holds LOW for 10-50 ms.
// Sample 4x every 9 us (~27 us) every 1.5 ms: only a solid LOW across >= 3 ms (2 consecutive ticks) counts as LOW!
static esp_timer_handle_t tachTimer = nullptr;
static volatile uint32_t tachPulses = 0;
static volatile uint32_t tachLastPulseUs = 0;
static volatile uint32_t tachPeriodSumUs = 0;
static volatile uint32_t tachPeriodCount = 0;
static bool tachStateLow = false;
static uint8_t tachLowStreak = 0;
static uint8_t tachHighStreak = 0;

static void IRAM_ATTR onTachSampleTimer(void* arg) {
    (void)arg;
    // 4 rapid reads spread across ~27 us (nearly a full 40 us 25 kHz PWM period)
    bool solidLow = true;
    for (int i = 0; i < 4; i++) {
        if (gpio_get_level((gpio_num_t)FAN_TACH_PIN) != 0) {
            solidLow = false;
            break;
        }
        if (i < 3) {
            ets_delay_us(9);
        }
    }

    if (solidLow) {
        tachHighStreak = 0;
        if (tachLowStreak < 255) tachLowStreak++;
        if (!tachStateLow && tachLowStreak >= 2) {
            tachStateLow = true;
            uint32_t now = (uint32_t)esp_timer_get_time();
            uint32_t prev = tachLastPulseUs;
            tachLastPulseUs = now;
            uint32_t c = tachPulses + 1;
            tachPulses = c;
            if (prev != 0) {
                uint32_t period = now - prev;
                // Valid half-revolution period for 100..6000 RPM (5 ms .. 300 ms)
                if (period >= 5000 && period <= 300000) {
                    tachPeriodSumUs = tachPeriodSumUs + period;
                    tachPeriodCount = tachPeriodCount + 1;
                }
            }
        }
    } else {
        tachLowStreak = 0;
        if (tachHighStreak < 255) tachHighStreak++;
        if (tachStateLow && tachHighStreak >= 2) {
            tachStateLow = false;
        }
    }
}

uint32_t getCurrentUnixTs() {
    time_t now = time(nullptr);
    return (now > 1700000000) ? (uint32_t)now : 0;
}

// --- Passive BLE Advertisement Decoders (MiBeacon AES-CCM / pvvx / ATC1441 / BTHome v2) ---
struct DecodedReading {
    bool ok = false;
    bool hasTemp = false;
    bool hasHum = false;
    bool hasBatMv = false;
    bool hasBatPct = false;
    float tempC = NAN;
    float humPct = NAN;
    uint16_t batMv = 0;
    int batPct = -1;
    const char* fmt = "";
};

bool decodePvvxOrAtc(const uint8_t* d, size_t len, DecodedReading& out) {
    if (len >= 15) {
        int16_t tRaw = (int16_t)(d[6] | (d[7] << 8));
        uint16_t hRaw = (uint16_t)(d[8] | (d[9] << 8));
        uint16_t mv = (uint16_t)(d[10] | (d[11] << 8));
        uint8_t pct = d[12];
        out.tempC = tRaw / 100.0f;
        out.humPct = hRaw / 100.0f;
        out.batMv = mv;
        out.batPct = constrain((int)pct, 0, 100);
        out.hasTemp = out.hasHum = out.hasBatMv = out.hasBatPct = true;
        out.fmt = "pvvx";
        out.ok = true;
        return true;
    }
    if (len == 13) {
        int16_t tRaw = (int16_t)((d[6] << 8) | d[7]);
        out.tempC = tRaw / 10.0f;
        out.humPct = (float)d[8];
        out.batPct = constrain((int)d[9], 0, 100);
        out.batMv = (uint16_t)((d[10] << 8) | d[11]);
        out.hasTemp = out.hasHum = out.hasBatMv = out.hasBatPct = true;
        out.fmt = "atc1441";
        out.ok = true;
        return true;
    }
    return false;
}

bool decodeBTHomeV2(const uint8_t* d, size_t len, DecodedReading& out) {
    if (len < 4 || (d[0] & 0xE1) != 0x40) {
        return false;
    }
    size_t i = 1;
    while (i < len) {
        uint8_t objId = d[i++];
        switch (objId) {
            case 0x00:
                if (i + 1 > len) return false;
                i += 1;
                break;
            case 0x01:
                if (i + 1 > len) return false;
                out.batPct = constrain((int)d[i], 0, 100);
                out.hasBatPct = true;
                i += 1;
                break;
            case 0x02:
                if (i + 2 > len) return false;
                out.tempC = (int16_t)(d[i] | (d[i + 1] << 8)) / 100.0f;
                out.hasTemp = true;
                i += 2;
                break;
            case 0x03:
                if (i + 2 > len) return false;
                out.humPct = (uint16_t)(d[i] | (d[i + 1] << 8)) / 100.0f;
                out.hasHum = true;
                i += 2;
                break;
            case 0x0C:
                if (i + 2 > len) return false;
                out.batMv = (uint16_t)(d[i] | (d[i + 1] << 8));
                out.hasBatMv = true;
                i += 2;
                break;
            case 0x2E:
                if (i + 1 > len) return false;
                out.humPct = (float)d[i];
                out.hasHum = true;
                i += 1;
                break;
            case 0x45:
                if (i + 2 > len) return false;
                out.tempC = (int16_t)(d[i] | (d[i + 1] << 8)) / 10.0f;
                out.hasTemp = true;
                i += 2;
                break;
            default:
                i = len;
                break;
        }
    }
    if (out.hasTemp || out.hasHum) {
        out.fmt = "bthome";
        out.ok = true;
        return true;
    }
    return false;
}

static bool aesCcmDecrypt4(const uint8_t key[16], const uint8_t nonce[12],
                           const uint8_t* aad, size_t aadLen,
                           const uint8_t* cipher, size_t cipherLen,
                           const uint8_t tag[4], uint8_t* plainOut) {
    psa_crypto_init();
    psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attr, PSA_KEY_TYPE_AES);
    psa_set_key_bits(&attr, 128);
    psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_DECRYPT);
    psa_set_key_algorithm(&attr, PSA_ALG_AEAD_WITH_SHORTENED_TAG(PSA_ALG_CCM, 4));

    psa_key_id_t keyId = 0;
    if (psa_import_key(&attr, key, 16, &keyId) != PSA_SUCCESS) {
        return false;
    }

    uint8_t input[40];
    if (cipherLen + 4 > sizeof(input)) {
        psa_destroy_key(keyId);
        return false;
    }
    memcpy(input, cipher, cipherLen);
    memcpy(input + cipherLen, tag, 4);

    size_t outLen = 0;
    psa_status_t st = psa_aead_decrypt(
        keyId,
        PSA_ALG_AEAD_WITH_SHORTENED_TAG(PSA_ALG_CCM, 4),
        nonce, 12,
        aad, aadLen,
        input, cipherLen + 4,
        plainOut, cipherLen,
        &outLen
    );
    psa_destroy_key(keyId);
    return (st == PSA_SUCCESS && outLen == cipherLen);
}

bool decodeMiBeaconV5(const uint8_t* d, size_t len, DecodedReading& out) {
    // Minimum encrypted MiBeacon v5 packet: 2(fc)+2(pid)+1(cnt)+6(mac)+3(obj)+3(ext)+4(mic) = 21 B
    if (len < 15) return false;
    uint16_t fc = (uint16_t)(d[0] | (d[1] << 8));
    bool isEncrypted = (fc & 0x0008) != 0;
    bool hasMac = (fc & 0x0010) != 0;
    bool hasCap = (fc & 0x0020) != 0;
    bool hasObj = (fc & 0x0040) != 0;
    uint8_t ver = (uint8_t)((fc >> 12) & 0x0F);

    if (!hasObj || !hasMac || ver < 4) return false;

    const uint8_t* macRev = d + 5; // 6-byte MAC LSB-first
    size_t offset = 11;
    if (hasCap) {
        if (offset >= len) return false;
        uint8_t cap = d[offset++];
        if ((cap & 0x20) != 0) {
            offset += 2; // optional IO capability
        }
    }
    if (offset >= len) return false;

    uint8_t plainBuf[32];
    const uint8_t* objPtr = nullptr;
    size_t objLenTotal = 0;

    if (isEncrypted) {
        if (len - offset < 10 || (len - offset - 7) > sizeof(plainBuf)) {
            return false;
        }
        size_t cipherLen = (len - offset) - 7;
        const uint8_t* cipher = d + offset;
        const uint8_t* extCnt = d + len - 7;
        const uint8_t* mic = d + len - 4;

        uint8_t nonce[12];
        memcpy(nonce, macRev, 6);
        nonce[6] = d[2]; // product_id L
        nonce[7] = d[3]; // product_id H
        nonce[8] = d[4]; // frame_cnt
        nonce[9] = extCnt[0];
        nonce[10] = extCnt[1];
        nonce[11] = extCnt[2];

        const uint8_t aad[1] = {0x11};
        if (!aesCcmDecrypt4(XIAOMI_BIND_KEY, nonce, aad, sizeof(aad), cipher, cipherLen, mic, plainBuf)) {
            return false;
        }
        objPtr = plainBuf;
        objLenTotal = cipherLen;
    } else {
        objPtr = d + offset;
        objLenTotal = len - offset;
    }

    size_t p = 0;
    bool parsedAny = false;
    while (p + 3 <= objLenTotal) {
        uint16_t objType = (uint16_t)(objPtr[p] | (objPtr[p + 1] << 8));
        uint8_t vLen = objPtr[p + 2];
        p += 3;
        if (p + vLen > objLenTotal) break;

        if (objType == 0x1004 && vLen >= 2) {
            out.tempC = (int16_t)(objPtr[p] | (objPtr[p + 1] << 8)) / 10.0f;
            out.hasTemp = true;
            parsedAny = true;
        } else if (objType == 0x1006 && vLen >= 2) {
            out.humPct = (uint16_t)(objPtr[p] | (objPtr[p + 1] << 8)) / 10.0f;
            out.hasHum = true;
            parsedAny = true;
        } else if (objType == 0x100A && vLen >= 1) {
            out.batPct = constrain((int)objPtr[p], 0, 100);
            out.hasBatPct = true;
            parsedAny = true;
        } else if (objType == 0x100D && vLen >= 4) {
            out.tempC = (int16_t)(objPtr[p] | (objPtr[p + 1] << 8)) / 10.0f;
            out.humPct = (uint16_t)(objPtr[p + 2] | (objPtr[p + 3] << 8)) / 10.0f;
            out.hasTemp = true;
            out.hasHum = true;
            parsedAny = true;
        }
        p += vLen;
    }

    if (parsedAny) {
        out.fmt = "mibeacon";
        out.ok = true;
        return true;
    }
    return false;
}

bool decodeAdvertisedXiaomi(const BLEAdvertisedDevice& dev, DecodedReading& out) {
    String mac = dev.getAddress().toString();
    if (!mac.equalsIgnoreCase(XIAOMI_MAC)) {
        return false;
    }
    for (size_t i = 0; i < dev.getServiceDataCount(); i++) {
        BLEUUID uuid = dev.getServiceDataUUID(i);
        size_t len = 0;
        const uint8_t* data = dev.getServiceData(i, &len);
        if (!data || len == 0) continue;

        if (uuid == MIBEACON_UUID && decodeMiBeaconV5(data, len, out)) {
            return true;
        }
        if (uuid == PVVX_ATC_UUID && decodePvvxOrAtc(data, len, out)) {
            return true;
        }
        if (uuid == BTHOME_UUID && decodeBTHomeV2(data, len, out)) {
            return true;
        }
    }
    return false;
}

// --- One-time quick GATT read (on boot or manual Refresh request) ---
static volatile bool g_notifyReceived = false;
static float g_notifyTemp = NAN;
static uint8_t g_notifyHum = 0;
static uint16_t g_notifyBatMv = 0;

void onXiaomiNotify(BLERemoteCharacteristic chr, const uint8_t* data, size_t len, BLESubscription kind) {
    (void)chr;
    (void)kind;
    if (len >= 5) {
        int16_t rawTemp = (int16_t)(data[0] | (data[1] << 8));
        g_notifyTemp = rawTemp / 100.0f;
        g_notifyHum = data[2];
        g_notifyBatMv = (uint16_t)(data[3] | (data[4] << 8));
        g_notifyReceived = true;
    }
}

bool readXiaomiGattOnce(BLEClient& client) {
    BTAddress targetAddr(XIAOMI_MAC);
    Serial.printf("[BLE-GATT] Quick boot/manual read from %s...\n", XIAOMI_MAC);
    BTStatus st = client.connect(targetAddr, 12000);
    if (!st) {
        client.disconnect();
        vTaskDelay(pdMS_TO_TICKS(400));
        return false;
    }
    if (!client.discoverServices()) {
        client.disconnect();
        vTaskDelay(pdMS_TO_TICKS(400));
        return false;
    }
    BLERemoteService svc = client.getService(XIAOMI_SVC_UUID);
    if (!svc) {
        client.disconnect();
        return false;
    }
    BLERemoteCharacteristic chr = svc.getCharacteristic(XIAOMI_DATA_UUID);
    if (!chr) {
        client.disconnect();
        return false;
    }
    g_notifyReceived = false;
    if (!chr.subscribe(BLESubscription::Notify, onXiaomiNotify)) {
        client.disconnect();
        return false;
    }
    unsigned long waitStart = millis();
    while (!g_notifyReceived && (millis() - waitStart < 10000)) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    chr.unsubscribe();
    client.disconnect();
    vTaskDelay(pdMS_TO_TICKS(500));
    return g_notifyReceived;
}

int batteryPercentFromMv(uint16_t mv);
void pushHistoryToBuf(HistoryPoint* buf, size_t& head, size_t& count, uint8_t hum, float tempC);
void pushHistoryPoint(uint8_t hum, float tempC);
void pushBmeHistoryPoint(uint8_t hum, float tempC);

bool isXiaomiConfigured() {
    String mac = String(XIAOMI_MAC);
    mac.trim();
    mac.toLowerCase();
    return mac.length() == 17 && mac != "00:00:00:00:00:00" && mac != "aa:bb:cc:dd:ee:ff";
}

void blePollTask(void* param) {
    (void)param;
    BLEClient client = BLE.createClient();
    BLEScan scan = BLE.getScan();
    scan.setActiveScan(false);        // passive listening - zero active BLE connections
    scan.setInterval(160);            // 100 ms interval (in 0.625 ms units)
    scan.setWindow(32);               // 20 ms window (20% radio duty -> Wi-Fi stays fast)
    scan.setFilterDuplicates(false);

    unsigned long nextScanMs = 0;
    unsigned long lastHistPushMs = 0;
    bool didInitialGatt = false;

    while (true) {
        if (otaInProgress) {
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        // 1) One-time quick read on boot or on manual request (/api/poll)
        bool manualReq = blePollNow;
        if ((!didInitialGatt || manualReq) && client) {
            blePollNow = false;
            didInitialGatt = true;

            xSemaphoreTake(stateMutex, portMAX_DELAY);
            sensor.bleBusy = true;
            xSemaphoreGive(stateMutex);

            bool ok = readXiaomiGattOnce(client);

            xSemaphoreTake(stateMutex, portMAX_DELAY);
            sensor.bleBusy = false;
            if (ok) {
                sensor.valid = true;
                sensor.tempC = g_notifyTemp;
                sensor.humidity = g_notifyHum;
                sensor.batteryMv = g_notifyBatMv;
                sensor.batteryPct = (uint8_t)batteryPercentFromMv(g_notifyBatMv);
                sensor.lastReadMs = millis();
                sensor.okCount++;
                sensor.lastError = "";
                sensor.format = "gatt+mibeacon";
                pushHistoryPoint(g_notifyHum, g_notifyTemp);
                lastHistPushMs = millis();
                Serial.printf("[BLE-GATT] OK: %.2f C | %u %% | %u mV\n",
                              g_notifyTemp, g_notifyHum, g_notifyBatMv);
            }
            xSemaphoreGive(stateMutex);
            nextScanMs = millis() + 3000;
            continue;
        }

        // 2) Normal operation: 100% passive scan of encrypted MiBeacon (0xFE95) broadcasts
        unsigned long now = millis();
        if ((long)(now - nextScanMs) >= 0) {
            BLEScan::Results results = scan.startBlocking(PASSIVE_SCAN_DURATION_MS);
            DecodedReading reading;
            int8_t rssi = 0;

            for (const BLEAdvertisedDevice& dev : results) {
                if (decodeAdvertisedXiaomi(dev, reading)) {
                    rssi = dev.getRSSI();
                    break;
                }
            }
            scan.clearResults();

            if (reading.ok) {
                xSemaphoreTake(stateMutex, portMAX_DELAY);
                if (reading.hasTemp) sensor.tempC = reading.tempC;
                if (reading.hasHum) sensor.humidity = (uint8_t)constrain((int)lroundf(reading.humPct), 0, 100);
                if (reading.hasBatMv && reading.batMv > 0) sensor.batteryMv = reading.batMv;
                if (reading.hasBatPct && reading.batPct >= 0) sensor.batteryPct = (uint8_t)reading.batPct;

                if (!isnan(sensor.tempC) && sensor.humidity > 0) {
                    sensor.valid = true;
                }
                sensor.bleRssi = rssi;
                sensor.lastReadMs = millis();
                sensor.okCount++;
                sensor.lastError = "";
                sensor.format = reading.fmt;

                if (sensor.valid && (lastHistPushMs == 0 || (millis() - lastHistPushMs >= HISTORY_LOG_INTERVAL_MS))) {
                    pushHistoryPoint(sensor.humidity, sensor.tempC);
                    lastHistPushMs = millis();
                }

                Serial.printf("[BLE-%s] Passive OK: T=%.1f C | H=%u %% | bat=%u%% | RSSI=%d\n",
                              reading.fmt,
                              isnan(sensor.tempC) ? 0.0f : sensor.tempC,
                              sensor.humidity,
                              sensor.batteryPct,
                              rssi);
                xSemaphoreGive(stateMutex);
            }

            nextScanMs = millis() + PASSIVE_SCAN_INTERVAL_MS;
        }

        vTaskDelay(pdMS_TO_TICKS(200));
    }
}

// (RPM sampling is handled by onTachSampleTimer above)

void applyFanPwm(int percent) {
    percent = constrain(percent, 0, 100);
    appliedPwm = percent;
    uint32_t maxDuty = (1UL << FAN_PWM_RES_BITS) - 1;
    uint32_t duty = (percent == 100) ? (1UL << FAN_PWM_RES_BITS) : ((percent * maxDuty) / 100);
    ledcWrite(FAN_PWM_PIN, duty);
}

int batteryPercentFromMv(uint16_t mv) {
    return constrain(((int)mv - 2100) / 10, 0, 100);
}

float calcDewPointC(float tempC, uint8_t hum) {
    if (isnan(tempC) || hum == 0) {
        return NAN;
    }
    constexpr float a = 17.625f;
    constexpr float b = 243.04f;
    float alpha = logf(hum / 100.0f) + (a * tempC) / (b + tempC);
    return (b * alpha) / (a - alpha);
}

void pushHistoryToBuf(HistoryPoint* buf, size_t& head, size_t& count, uint8_t hum, float tempC) {
    uint32_t ts = getCurrentUnixTs();
    if (ts > 0 && count > 0) {
        size_t startIdx = (head + HISTORY_CAPACITY - count) % HISTORY_CAPACITY;
        for (size_t i = 0; i < count; i++) {
            HistoryPoint& pt = buf[(startIdx + i) % HISTORY_CAPACITY];
            if (pt.ts == 0) {
                uint32_t offsetSec = (uint32_t)((count - i) * (HISTORY_LOG_INTERVAL_MS / 1000UL));
                pt.ts = (ts > offsetSec) ? (ts - offsetSec) : ts;
            }
        }
    }
    buf[head] = {hum, tempC, ts};
    head = (head + 1) % HISTORY_CAPACITY;
    if (count < HISTORY_CAPACITY) {
        count++;
    }
}

void pushHistoryPoint(uint8_t hum, float tempC) {
    pushHistoryToBuf(xiaomiHistBuf, xiaomiHistHead, xiaomiHistCount, hum, tempC);
}

void pushBmeHistoryPoint(uint8_t hum, float tempC) {
    pushHistoryToBuf(bmeHistBuf, bmeHistHead, bmeHistCount, hum, tempC);
}

// --- NVS Persistent Storage ---
void loadSettings() {
    prefs.begin("nawilzacz", true);
    cfg.power = prefs.getBool("power", true);
    cfg.autoMode = prefs.getBool("autoMode", true);
    cfg.targetHumidity = constrain(prefs.getInt("targetHum", 50), 30, 80);
    cfg.hysteresis = constrain(prefs.getInt("hyst", 2), 1, 10);
    cfg.autoPwm = constrain(prefs.getInt("autoPwm", 75), 20, 100);
    cfg.manualPwm = constrain(prefs.getInt("manualPwm", 50), 0, 100);
    cfg.nightMode = prefs.getBool("nightMode", false);
    cfg.nightMaxPwm = constrain(prefs.getInt("nightMax", 35), 20, 60);
    cfg.filterHours = max(0.0f, prefs.getFloat("filterH", 0.0f));
    cfg.sensorSource = prefs.getString("src", "auto");
    if (cfg.sensorSource != "auto" && cfg.sensorSource != "xiaomi" && cfg.sensorSource != "bme280") {
        cfg.sensorSource = "auto";
    }
    prefs.end();
}

void saveSettings() {
    prefs.begin("nawilzacz", false);
    prefs.putBool("power", cfg.power);
    prefs.putBool("autoMode", cfg.autoMode);
    prefs.putInt("targetHum", cfg.targetHumidity);
    prefs.putInt("hyst", cfg.hysteresis);
    prefs.putInt("autoPwm", cfg.autoPwm);
    prefs.putInt("manualPwm", cfg.manualPwm);
    prefs.putBool("nightMode", cfg.nightMode);
    prefs.putInt("nightMax", cfg.nightMaxPwm);
    prefs.putFloat("filterH", cfg.filterHours);
    prefs.putString("src", cfg.sensorSource);
    prefs.end();
}

void saveFilterHoursOnly() {
    prefs.begin("nawilzacz", false);
    prefs.putFloat("filterH", cfg.filterHours);
    prefs.end();
}

// --- Safe Local BME280 over I2C (SDA=21, SCL=22) ---
uint8_t probeI2CChipId(uint8_t addr) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() != 0) {
        return 0x00;
    }
    Wire.beginTransmission(addr);
    Wire.write(0xD0);
    if (Wire.endTransmission(false) != 0) {
        return 0x00;
    }
    if (Wire.requestFrom(addr, (uint8_t)1) != 1) {
        return 0x00;
    }
    return Wire.read();
}

bool initBme280Safe() {
    const uint8_t addrs[2] = {0x76, 0x77};
    for (uint8_t addr : addrs) {
        uint8_t id = probeI2CChipId(addr);
        if (id == 0x60) {
            if (bme.begin(addr, &Wire)) {
                bmeState.ok = true;
                bmeState.addr = addr;
                bmeState.chipId = id;
                Serial.printf("[BME280] Detected and initialized at 0x%02X (Chip ID 0x60).\n", addr);
                return true;
            }
        } else if (id == 0x58) {
            bmeState.ok = false;
            bmeState.addr = addr;
            bmeState.chipId = id;
            Serial.printf("[BME280] WARNING: Detected BMP280 at 0x%02X (Chip ID 0x58 - no humidity!).\n", addr);
            return false;
        }
    }
    bmeState.ok = false;
    bmeState.addr = 0;
    bmeState.chipId = 0;
    return false;
}

void updateBme280() {
    static unsigned long lastReadMs = 0;
    static unsigned long lastRetryMs = 0;
    static unsigned long lastBmeHistMs = 0;
    unsigned long now = millis();

    if (!bmeState.ok) {
        if (lastRetryMs == 0 || (now - lastRetryMs >= BME_RETRY_INTERVAL_MS)) {
            lastRetryMs = now;
            if (!initBme280Safe()) {
                return;
            }
        } else {
            return;
        }
    }

    if (lastReadMs != 0 && (now - lastReadMs < BME_READ_INTERVAL_MS)) {
        return;
    }
    lastReadMs = now;

    float t = bme.readTemperature();
    float h = bme.readHumidity();
    float p = bme.readPressure() / 100.0f;

    if (isnan(t) || isnan(h) || isnan(p) || p < 300.0f || p > 1200.0f) {
        Serial.println("[BME280] Read error - will reinitialize.");
        bmeState.ok = false;
        return;
    }

    bmeState.tempC = t;
    bmeState.humidity = constrain(h, 0.0f, 100.0f);
    bmeState.pressureHpa = p;
    bmeState.lastReadMs = now;

    // Always record independent BME280 history every 60 s (available alongside Xiaomi)
    if (lastBmeHistMs == 0 || (now - lastBmeHistMs >= HISTORY_LOG_INTERVAL_MS)) {
        xSemaphoreTake(stateMutex, portMAX_DELAY);
        pushBmeHistoryPoint((uint8_t)constrain((int)lroundf(bmeState.humidity), 0, 100), bmeState.tempC);
        xSemaphoreGive(stateMutex);
        lastBmeHistMs = now;
    }
}

// --- Active Regulation Sensor Selection ---
struct EffectiveSensor {
    bool valid = false;
    bool stale = true;
    float tempC = NAN;
    uint8_t humidity = 0;
    const char* activeName = "none";
};

bool isSensorStale(const SensorState& s) {
    if (!s.valid) return true;
    return (millis() - s.lastReadMs) > SENSOR_STALE_TIMEOUT_MS;
}

EffectiveSensor getEffectiveSensor(const SensorState& x) {
    EffectiveSensor e;
    bool xFresh = x.valid && !isSensorStale(x);
    bool bFresh = bmeState.ok && !isnan(bmeState.tempC) && !isnan(bmeState.humidity);

    bool pickBme = false;
    bool pickXiaomi = false;
    if (cfg.sensorSource == "bme280") {
        pickBme = bFresh;
    } else if (cfg.sensorSource == "xiaomi") {
        pickXiaomi = xFresh;
    } else {
        // auto: prefer remote Xiaomi (room), fallback to local BME280
        if (xFresh) pickXiaomi = true;
        else if (bFresh) pickBme = true;
    }

    if (pickXiaomi) {
        e.valid = true;
        e.stale = false;
        e.tempC = x.tempC;
        e.humidity = x.humidity;
        e.activeName = "xiaomi";
    } else if (pickBme) {
        e.valid = true;
        e.stale = false;
        e.tempC = bmeState.tempC;
        e.humidity = (uint8_t)constrain((int)lroundf(bmeState.humidity), 0, 100);
        e.activeName = "bme280";
    } else if (x.valid && cfg.sensorSource != "bme280") {
        e.valid = true;
        e.stale = true;
        e.tempC = x.tempC;
        e.humidity = x.humidity;
        e.activeName = "xiaomi";
    }
    return e;
}

void updateHumidifierControl() {
    unsigned long now = millis();

    // Shutoff timer handling
    if (timerActive && (long)(now - timerEndMs) >= 0) {
        timerActive = false;
        timerEndMs = 0;
        cfg.power = false;
        saveSettings();
        Serial.println("[TIMER] Timer expired - turning humidifier off.");
    }

    SensorState s;
    xSemaphoreTake(stateMutex, portMAX_DELAY);
    s = sensor;
    xSemaphoreGive(stateMutex);

    EffectiveSensor eff = getEffectiveSensor(s);

    int desiredPwm = 0;
    if (!cfg.power) {
        autoHumidifying = false;
        desiredPwm = 0;
    } else if (cfg.autoMode) {
        if (!eff.valid || eff.stale) {
            autoHumidifying = false;
            desiredPwm = 0;
        } else {
            int lowThresh = max(0, cfg.targetHumidity - cfg.hysteresis);
            int highThresh = min(100, cfg.targetHumidity + cfg.hysteresis);

            if (!autoHumidifying && (int)eff.humidity <= lowThresh) {
                autoHumidifying = true;
                Serial.printf("[AUTO:%s] Humidity %u%% <= %d%% -> START humidifying\n", eff.activeName, eff.humidity, lowThresh);
            } else if (autoHumidifying && (int)eff.humidity >= highThresh) {
                autoHumidifying = false;
                Serial.printf("[AUTO:%s] Humidity %u%% >= %d%% -> STOP humidifying\n", eff.activeName, eff.humidity, highThresh);
            }

            desiredPwm = autoHumidifying ? cfg.autoPwm : 0;
        }
    } else {
        autoHumidifying = false;
        desiredPwm = cfg.manualPwm;
    }

    if (cfg.nightMode && desiredPwm > cfg.nightMaxPwm) {
        desiredPwm = cfg.nightMaxPwm;
    }

    if (desiredPwm != appliedPwm) {
        applyFanPwm(desiredPwm);
    }
}

// --- JSON Status Builder (/api/status) ---
static String serializeHistoryBuf(const HistoryPoint* buf, size_t head, size_t count) {
    String out = "[";
    out.reserve(count * 24 + 4);
    size_t startIdx = (head + HISTORY_CAPACITY - count) % HISTORY_CAPACITY;
    for (size_t i = 0; i < count; i++) {
        const HistoryPoint& pt = buf[(startIdx + i) % HISTORY_CAPACITY];
        if (i > 0) out += ',';
        out += '[';
        out += String(pt.humidity);
        out += ',';
        out += String(pt.tempC, 1);
        out += ',';
        out += String(pt.ts);
        out += ']';
    }
    out += ']';
    return out;
}

String buildStatusJson() {
    SensorState s;
    String xiaomiHistJson;
    String bmeHistJson;

    xSemaphoreTake(stateMutex, portMAX_DELAY);
    s = sensor;
    xiaomiHistJson = serializeHistoryBuf(xiaomiHistBuf, xiaomiHistHead, xiaomiHistCount);
    bmeHistJson = serializeHistoryBuf(bmeHistBuf, bmeHistHead, bmeHistCount);
    xSemaphoreGive(stateMutex);

    EffectiveSensor eff = getEffectiveSensor(s);
    const String& primaryHistJson = (String(eff.activeName) == "bme280") ? bmeHistJson : xiaomiHistJson;
    uint32_t ageSec = (String(eff.activeName) == "bme280")
                          ? (bmeState.ok ? ((millis() - bmeState.lastReadMs) / 1000UL) : 0)
                          : (s.valid ? ((millis() - s.lastReadMs) / 1000UL) : 0);
    float dew = eff.valid ? calcDewPointC(eff.tempC, eff.humidity) : 0.0f;
    uint32_t timerRemSec = 0;
    if (timerActive) {
        long remMs = (long)(timerEndMs - millis());
        timerRemSec = remMs > 0 ? (uint32_t)(remMs / 1000L) : 0;
    }

    char addrBuf[8] = "";
    char idBuf[8] = "";
    if (bmeState.addr != 0) snprintf(addrBuf, sizeof(addrBuf), "0x%02X", bmeState.addr);
    if (bmeState.chipId != 0) snprintf(idBuf, sizeof(idBuf), "0x%02X", bmeState.chipId);

    String json;
    json.reserve(800 + primaryHistJson.length() + xiaomiHistJson.length() + bmeHistJson.length());
    json += '{';
    json += "\"power\":" + String(cfg.power ? "true" : "false") + ',';
    json += "\"mode\":\"" + String(cfg.autoMode ? "auto" : "manual") + "\",";
    json += "\"autoActive\":" + String(autoHumidifying ? "true" : "false") + ',';
    json += "\"targetHumidity\":" + String(cfg.targetHumidity) + ',';
    json += "\"hysteresis\":" + String(cfg.hysteresis) + ',';
    json += "\"autoPwm\":" + String(cfg.autoPwm) + ',';
    json += "\"manualPwm\":" + String(cfg.manualPwm) + ',';
    json += "\"nightMode\":" + String(cfg.nightMode ? "true" : "false") + ',';
    json += "\"nightMaxPwm\":" + String(cfg.nightMaxPwm) + ',';
    json += "\"timerRemainingSec\":" + String(timerRemSec) + ',';
    json += "\"fanPwm\":" + String(appliedPwm) + ',';
    json += "\"fanRpm\":" + String(currentRpm) + ',';
    json += "\"fanStall\":" + String(fanStall ? "true" : "false") + ',';
    json += "\"sensorSource\":\"" + cfg.sensorSource + "\",";
    json += "\"activeSensor\":\"" + String(eff.activeName) + "\",";
    json += "\"sensorOk\":" + String(eff.valid ? "true" : "false") + ',';
    json += "\"sensorStale\":" + String(eff.stale ? "true" : "false") + ',';
    json += "\"bleBusy\":" + String(s.bleBusy ? "true" : "false") + ',';
    json += "\"bleError\":\"" + s.lastError + "\",";
    json += "\"tempC\":" + String(eff.valid ? eff.tempC : 0.0f, 2) + ',';
    json += "\"dewPointC\":" + String(isnan(dew) ? 0.0f : dew, 1) + ',';
    json += "\"humidity\":" + String(eff.humidity) + ',';
    json += "\"batteryMv\":" + String(s.batteryMv) + ',';
    json += "\"batteryPct\":" + String(s.valid ? (s.batteryPct > 0 ? (int)s.batteryPct : batteryPercentFromMv(s.batteryMv)) : 0) + ',';
    json += "\"bleFormat\":\"" + s.format + "\",";
    json += "\"sensorAgeSec\":" + String(ageSec) + ',';
    json += "\"xiaomiOk\":" + String(s.valid ? "true" : "false") + ',';
    json += "\"xiaomiTempC\":" + String(s.valid ? s.tempC : 0.0f, 2) + ',';
    json += "\"xiaomiHumidity\":" + String(s.humidity) + ',';
    json += "\"bmeOk\":" + String(bmeState.ok ? "true" : "false") + ',';
    json += "\"bmeAddr\":\"" + String(addrBuf) + "\",";
    json += "\"bmeChipId\":\"" + String(idBuf) + "\",";
    json += "\"bmeTempC\":" + String(bmeState.ok && !isnan(bmeState.tempC) ? bmeState.tempC : 0.0f, 2) + ',';
    json += "\"bmeHumidity\":" + String(bmeState.ok && !isnan(bmeState.humidity) ? bmeState.humidity : 0.0f, 1) + ',';
    json += "\"bmePressureHpa\":" + String(bmeState.ok && !isnan(bmeState.pressureHpa) ? bmeState.pressureHpa : 0.0f, 1) + ',';
    json += "\"filterHours\":" + String(cfg.filterHours, 2) + ',';
    json += "\"filterMaxHours\":" + String(FILTER_MAX_HOURS, 0) + ',';
    json += "\"uptimeSec\":" + String(millis() / 1000UL) + ',';
    json += "\"nowTs\":" + String(getCurrentUnixTs()) + ',';
    json += "\"wifiRssi\":" + String(WiFi.RSSI()) + ',';
    json += "\"ip\":\"" + WiFi.localIP().toString() + "\",";
    json += "\"history\":" + primaryHistJson + ',';
    json += "\"xiaomiHistory\":" + xiaomiHistJson + ',';
    json += "\"bmeHistory\":" + bmeHistJson;
    json += '}';
    return json;
}

// --- HTTP Endpoints ---
void sendCorsHeaders() {
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

void handleRoot() {
    server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleManifest() {
    server.send_P(200, "application/manifest+json; charset=utf-8", MANIFEST_JSON);
}

void handleApiStatus() {
    sendCorsHeaders();
    server.send(200, "application/json; charset=utf-8", buildStatusJson());
}

void handleApiControl() {
    sendCorsHeaders();
    bool changed = false;

    if (server.hasArg("power")) {
        cfg.power = (server.arg("power").toInt() != 0);
        changed = true;
    }
    if (server.hasArg("mode")) {
        String m = server.arg("mode");
        cfg.autoMode = m.equalsIgnoreCase("auto");
        changed = true;
    }
    if (server.hasArg("targetHumidity")) {
        cfg.targetHumidity = constrain(server.arg("targetHumidity").toInt(), 30, 80);
        changed = true;
    }
    if (server.hasArg("hysteresis")) {
        cfg.hysteresis = constrain(server.arg("hysteresis").toInt(), 1, 10);
        changed = true;
    }
    if (server.hasArg("autoPwm")) {
        cfg.autoPwm = constrain(server.arg("autoPwm").toInt(), 20, 100);
        changed = true;
    }
    if (server.hasArg("manualPwm")) {
        cfg.manualPwm = constrain(server.arg("manualPwm").toInt(), 0, 100);
        changed = true;
    }
    if (server.hasArg("nightMode")) {
        cfg.nightMode = (server.arg("nightMode").toInt() != 0);
        changed = true;
    }
    if (server.hasArg("nightMaxPwm")) {
        cfg.nightMaxPwm = constrain(server.arg("nightMaxPwm").toInt(), 20, 60);
        changed = true;
    }
    if (server.hasArg("timerMin")) {
        int mins = constrain(server.arg("timerMin").toInt(), 0, 1440);
        if (mins == 0) {
            timerActive = false;
            timerEndMs = 0;
        } else {
            timerActive = true;
            timerEndMs = millis() + (unsigned long)mins * 60000UL;
        }
    }
    if (server.hasArg("resetFilter") && server.arg("resetFilter").toInt() != 0) {
        cfg.filterHours = 0.0f;
        changed = true;
    }
    if (server.hasArg("sensorSource")) {
        String src = server.arg("sensorSource");
        src.toLowerCase();
        if (src == "auto" || src == "xiaomi" || src == "bme280") {
            cfg.sensorSource = src;
            changed = true;
        }
    }

    if (changed) {
        saveSettings();
    }

    updateHumidifierControl();
    server.send(200, "application/json; charset=utf-8", buildStatusJson());
}

void handleApiPoll() {
    sendCorsHeaders();
    blePollNow = true;
    server.send(200, "application/json", "{\"ok\":true}");
}

void handleUpdatePage() {
    server.send_P(200, "text/html; charset=utf-8", UPDATE_HTML);
}

void handleUpdateFinish() {
    bool ok = !Update.hasError();
    server.sendHeader("Connection", "close");
    server.send(ok ? 200 : 500, "text/plain", ok ? "OK" : Update.errorString());
    if (ok) {
        delay(400);
        ESP.restart();
    } else {
        otaInProgress = false;
    }
}

void handleUpdateUpload() {
    HTTPUpload& upload = server.upload();
    if (upload.status == UPLOAD_FILE_START) {
        Serial.printf("[WebOTA] Start: %s\n", upload.filename.c_str());
        otaInProgress = true;
        BLE.getScan().stop();
        applyFanPwm(0);
        if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
            Update.printError(Serial);
        }
    } else if (upload.status == UPLOAD_FILE_WRITE) {
        if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
            Update.printError(Serial);
        }
    } else if (upload.status == UPLOAD_FILE_END) {
        if (Update.end(true)) {
            Serial.printf("[WebOTA] Success: %u B\n", upload.totalSize);
        } else {
            Update.printError(Serial);
            otaInProgress = false;
        }
    } else if (upload.status == UPLOAD_FILE_ABORTED) {
        Update.abort();
        otaInProgress = false;
        Serial.println("[WebOTA] Aborted.");
    }
}

void setupOTA() {
    ArduinoOTA.setHostname(MDNS_HOSTNAME);
    ArduinoOTA.onStart([]() {
        otaInProgress = true;
        BLE.getScan().stop();
        applyFanPwm(0);
        Serial.println("[OTA] Starting Wi-Fi firmware update...");
    });
    ArduinoOTA.onEnd([]() {
        Serial.println("\n[OTA] Done! Rebooting ESP32...");
    });
    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
        static unsigned int lastPct = 101;
        unsigned int pct = (progress * 100U) / total;
        if (pct / 10 != lastPct / 10) {
            lastPct = pct;
            Serial.printf("[OTA] Progress: %u%%\n", pct);
        }
    });
    ArduinoOTA.onError([](ota_error_t error) {
        otaInProgress = false;
        Serial.printf("[OTA] Error [%u]\n", (unsigned)error);
    });
    ArduinoOTA.begin();
    Serial.println("[OTA] Ready (PlatformIO + http://<IP>/update).");
}

// --- Wi-Fi STA ---
void connectWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.setTxPower(WIFI_POWER_19_5dBm);
    WiFi.setHostname(MDNS_HOSTNAME);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    Serial.printf("[WiFi] Connecting to \"%s\"", WIFI_SSID);
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
        delay(500);
        Serial.print('.');
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WiFi] Connected! IP: %s | RSSI: %d dBm\n",
                      WiFi.localIP().toString().c_str(), WiFi.RSSI());
        // NTP time sync for chart X-axis Unix timestamps
        configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org", "time.google.com");
        if (MDNS.begin(MDNS_HOSTNAME)) {
            MDNS.addService("http", "tcp", 80);
            Serial.printf("[mDNS] Available at: http://%s.local/\n", MDNS_HOSTNAME);
        }
    } else {
        Serial.println("[WiFi] Connection failed after 20 s (will retry in background).");
    }
}

void setup() {
    Serial.begin(115200);
    delay(400);
    Serial.println("\n=== ESP32 Evaporative Humidifier ===");

    stateMutex = xSemaphoreCreateMutex();
    loadSettings();

    // Fan setup (25 kHz PWM on D25 + crosstalk-immune TACH on D26)
    ledcAttach(FAN_PWM_PIN, FAN_PWM_FREQ_HZ, FAN_PWM_RES_BITS);
    applyFanPwm(0);
    pinMode(FAN_TACH_PIN, INPUT_PULLUP);
    const esp_timer_create_args_t tachTimerArgs = {
        .callback = &onTachSampleTimer,
        .arg = nullptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "fan_tach"
    };
    if (esp_timer_create(&tachTimerArgs, &tachTimer) == ESP_OK) {
        esp_timer_start_periodic(tachTimer, 1500); // sample every 1.5 ms
    }
    Serial.printf("[FAN] PWM=GPIO%d (25kHz), TACH=GPIO%d (debounced 1.5ms timer)\n", FAN_PWM_PIN, FAN_TACH_PIN);

    // Local BME280 setup (I2C SDA=21, SCL=22)
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.setClock(100000);
    Wire.setTimeOut(50);
    if (initBme280Safe()) {
        updateBme280();
        Serial.printf("[BME280] Init: %.2f C | %.1f %% | %.1f hPa\n",
                      bmeState.tempC, bmeState.humidity, bmeState.pressureHpa);
    } else if (bmeState.chipId == 0) {
        Serial.println("[BME280] Not found on I2C (SDA=21, SCL=22) - will retry in background.");
    }

    // Wi-Fi (STA only) + OTA
    connectWiFi();
    setupOTA();

    // Optional Xiaomi LYWSD03MMC BLE task (started only if a valid MAC is configured)
    if (isXiaomiConfigured()) {
        BTStatus bleStatus = BLE.begin("ESP32-Humidifier");
        if (!bleStatus) {
            Serial.printf("[BLE] Init error: %s\n", bleStatus.toString());
        } else {
            xTaskCreatePinnedToCore(blePollTask, "blePollTask", 8192, nullptr, 1, nullptr, 0);
        }
    } else {
        Serial.println("[BLE] No Xiaomi MAC configured - running purely on BME280.");
    }

    // HTTP Server
    server.on("/", HTTP_GET, handleRoot);
    server.on("/manifest.json", HTTP_GET, handleManifest);
    server.on("/api/status", HTTP_GET, handleApiStatus);
    server.on("/api/control", HTTP_POST, handleApiControl);
    server.on("/api/control", HTTP_GET, handleApiControl); // allows simple HTTP GET widgets
    server.on("/api/poll", HTTP_POST, handleApiPoll);
    server.on("/api/poll", HTTP_GET, handleApiPoll);
    server.on("/update", HTTP_GET, handleUpdatePage);
    server.on("/update", HTTP_POST, handleUpdateFinish, handleUpdateUpload);
    server.onNotFound([]() {
        if (server.method() == HTTP_OPTIONS) {
            sendCorsHeaders();
            server.send(204);
        } else {
            server.send(404, "text/plain", "Not found");
        }
    });
    server.begin();
    Serial.println("[HTTP] Web server started on port 80.");
}

void loop() {
    ArduinoOTA.handle();
    server.handleClient();

    if (otaInProgress) {
        return;
    }

    static unsigned long lastTickMs = 0;
    static unsigned long lastWifiCheckMs = 0;
    static unsigned long lastFilterSaveMs = 0;

    unsigned long now = millis();

    // Every 1 second: RPM, fan stall detection, BME280, control logic, filter counter
    if (now - lastTickMs >= 1000) {
        unsigned long elapsedMs = now - lastTickMs;
        lastTickMs = now;

        updateBme280();

        noInterrupts();
        uint32_t pulses = tachPulses;
        uint32_t pSum = tachPeriodSumUs;
        uint32_t pCnt = tachPeriodCount;
        tachPulses = 0;
        tachPeriodSumUs = 0;
        tachPeriodCount = 0;
        interrupts();

        if (pulses == 0) {
            currentRpm = 0;
        } else if (pCnt >= 2 && pSum > 0) {
            uint32_t avgPeriodUs = pSum / pCnt;
            currentRpm = (uint32_t)(60000000ULL / ((uint64_t)FAN_PULSES_PER_REV * avgPeriodUs));
        } else {
            currentRpm = (pulses * 60000UL) / (FAN_PULSES_PER_REV * elapsedMs);
        }

        // Stalled / unpowered fan detection
        if (appliedPwm >= 25 && currentRpm == 0) {
            if (stallStartMs == 0) stallStartMs = now;
            if (now - stallStartMs >= 12000) fanStall = true;
        } else {
            stallStartMs = 0;
            fanStall = false;
        }

        // Filter runtime counter (only while fan is actually spinning)
        if (appliedPwm > 0 && currentRpm > 0) {
            cfg.filterHours += (elapsedMs / 3600000.0f);
            if (now - lastFilterSaveMs >= 600000) { // persist every 10 min of runtime
                lastFilterSaveMs = now;
                saveFilterHoursOnly();
            }
        }

        updateHumidifierControl();
    }

    // Wi-Fi reconnect watchdog
    if (now - lastWifiCheckMs >= 15000) {
        lastWifiCheckMs = now;
        if (WiFi.status() != WL_CONNECTED) {
            Serial.println("[WiFi] Connection lost, reconnecting...");
            WiFi.reconnect();
        }
    }
}
