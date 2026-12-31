#pragma once
#include <Arduino.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Missing src/secrets.h! Copy src/secrets.example.h to src/secrets.h and fill in your Wi-Fi and optional Xiaomi sensor credentials."
#endif

// --- mDNS Hostname (http://humidifier.local/) ---
static constexpr const char* MDNS_HOSTNAME = "humidifier";

// --- BLE Sensor Timing ---
static constexpr uint32_t BLE_POLL_INTERVAL_MS = 60000;
static constexpr uint32_t BLE_RETRY_INTERVAL_MS = 15000;
static constexpr uint32_t SENSOR_STALE_TIMEOUT_MS = 1200000; // 20 min without packets -> AUTO fail-safe

// --- 4-Pin PWM + TACH Fan (12V, e.g. STRATUS 140 NGB 1-P B) ---
static constexpr int FAN_PWM_PIN = 25;   // D25
static constexpr int FAN_TACH_PIN = 26;  // D26
static constexpr uint32_t FAN_PWM_FREQ_HZ = 25000;
static constexpr uint8_t FAN_PWM_RES_BITS = 8;
static constexpr uint8_t FAN_PULSES_PER_REV = 2;
static constexpr uint32_t FAN_MIN_QUIET_GAP_US = 2000;

// --- Local BME280 Sensor (I2C) ---
static constexpr int I2C_SDA_PIN = 21;   // D21
static constexpr int I2C_SCL_PIN = 22;   // D22
static constexpr uint32_t BME_READ_INTERVAL_MS = 2000;
static constexpr uint32_t BME_RETRY_INTERVAL_MS = 15000;

// --- Evaporative Filter (Stadler Form) & History ---
static constexpr float FILTER_MAX_HOURS = 100.0f;            // filter cleaning reminder threshold
static constexpr size_t HISTORY_CAPACITY = 180;              // ~3 hours at 60 s intervals
