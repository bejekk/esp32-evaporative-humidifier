#pragma once
#include <stdint.h>

// Copy this file to src/secrets.h and fill in your credentials.
// src/secrets.h is ignored by Git (.gitignore) so your secrets are never committed.

// --- Wi-Fi Network (2.4 GHz) ---
static constexpr const char* WIFI_SSID = "YOUR_WIFI_SSID";
static constexpr const char* WIFI_PASS = "YOUR_WIFI_PASSWORD";

// --- Optional Xiaomi Mi Temperature and Humidity Monitor 2 (LYWSD03MMC) ---
// Sensor MAC address (lowercase, colon-separated). Leave empty "" or default to run BME280-only.
static constexpr const char* XIAOMI_MAC = "aa:bb:cc:dd:ee:ff";

// 16-byte BLE KEY (Mi Bind Key) from Xiaomi-cloud-tokens-extractor.
// If using unencrypted pvvx/ATC firmware or BME280-only, leave all zeros.
static constexpr uint8_t XIAOMI_BIND_KEY[16] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};
