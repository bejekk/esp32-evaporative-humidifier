> **English** | **[Polski](README.pl.md)**

# DIY Evaporative Humidifier on ESP32 + Android App

A quiet, smart, and affordable DIY evaporative humidifier powered by an **ESP32-WROOM-32**, a 140 mm **STRATUS 140 NGB 1-P B** 4-pin PWM PC fan, a **Stadler Form** evaporative filter wick, a local **BME280 (I2C)** sensor, and an optional remote room sensor **Xiaomi Mi Temperature & Humidity Monitor 2 (`LYWSD03MMC`)** read passively over Bluetooth LE.

The project also includes a **built-in Web UI**, **Wi-Fi OTA firmware updates**, and a **native Android app (English & Polish) with a Home Screen widget**.

---

## Features

* **AUTO mode with humidity hysteresis** (target humidity `30–80%`, hysteresis `±1–10%`, auto fan speed `20–100%`, fail-safe shutoff if sensor data is stale).
* **MANUAL mode (25 kHz PWM)** with smooth `0–100%` fan speed control and quick presets.
* **Crosstalk-immune RPM tachometer** (hardware `esp_timer` debouncing that filters out 25 kHz PWM crosstalk spikes on the TACH line).
* **Dual sensor support (`Auto / Xiaomi / BME280`):**
  * **Optional remote Xiaomi `LYWSD03MMC`** (passive hardware AES-CCM decryption of stock MiBeacon `0xFE95` packets — CR2032 battery lasts ~1 year and Xiaomi Home keeps working; also supports unencrypted `pvvx / ATC1441 / BTHome v2` firmware),
  * **Local BME280 over I2C** (temperature, humidity, barometric pressure hPa — works standalone without Xiaomi or as an automatic fallback and secondary display).
* **Independent history buffers for both sensors** synced via NTP, with charts available for `Xiaomi`, `BME280`, or `Both` overlaid.
* **Night (quiet) mode** with configurable max PWM limit, **shutoff timer** (`1h / 2h / 4h / 8h`), **filter/wick runtime counter** persisted in NVS flash, and **fan stall detection**.
* **Wireless OTA updates:** via browser (`http://humidifier.local/update`) or PlatformIO (`esp32dev_ota`), no USB cable needed after initial flash.
* **Native Android app (`android/`)** in a clean matte-graphite Material 3 dark UI with **English & Polish localization** (automatic or selectable in settings), humidity arc gauge, BME280 telemetry, separate humidity & temperature charts with timestamps, and an interactive **`4×2` Home Screen widget** (Power, Auto/PWM, Night mode, Refresh).

---

## Bill of Materials (BOM)

| Component | Model / Specs | Notes |
|---|---|---|
| **Microcontroller** | ESP32-WROOM-32 DevKit (30 or 38 pin) | Built-in Wi-Fi and BLE |
| **Fan** | **STRATUS 140 NGB 1-P B** (140 mm, 4-pin PWM, 12V) | Quiet, ~1160 RPM at 12V & 100% PWM |
| **Evaporative filter / wick** | **Stadler Form** evaporative filter (e.g. Oskar / Karl series) | Stands vertically in the water reservoir |
| **Local sensor** | **BME280** (I2C breakout, 3.3V) | Make sure it is a genuine BME280 (Chip ID `0x60`), not a BMP280 (`0x58`, no humidity) |
| **Room sensor** *(optional)* | **Xiaomi Mi Temperature & Humidity Monitor 2** (`LYWSD03MMC`) | Placed across the room away from the wet wick for accurate room humidity |
| **Main power supply** | **DC ≥ 12V** (min. 1A, e.g. 12V 1–2A) | If your PSU is higher than 12V (e.g. 15V, 19V laptop brick, 24V), **add a step-down buck converter to 12V** for the fan |
| **ESP32 buck converter** | **Step-down (buck) to 5.0V** (e.g. LM2596, MP1584, Mini360) | **Required** to safely power the ESP32 from a ≥ 12V supply |
| **Enclosure & holder** | 3D-printed filter & fan housing ([`housing.stl`](housing.stl)) + water container | Printable mount holding the Stadler Form filter and STRATUS 140 fan |

---

## Important: Power Supply (12V & Step-Down Converters)

> [!IMPORTANT]
> **Your power supply must provide at least 12V DC** (the STRATUS 140 fan is rated for 12V — running it at lower voltages significantly reduces airflow and RPM).
>
> * **If your power supply is exactly 12V:** connect it directly to the fan power rails (`+12V` and `GND`), and **use a step-down (buck) converter from 12V down to 5.0V** to power the ESP32 via `VIN / 5V` and `GND`.
> * **If your power supply is higher than 12V** (e.g. 15V, 19V, 24V): you must use **two step-down converters**:
>   1. **Step-down #1 → adjusted to `12.0V`** (powers the `STRATUS 140 NGB 1-P B` fan),
>   2. **Step-down #2 → adjusted to `5.0V`** (powers the `ESP32` via `VIN / 5V`).
> * **Always dial in the output voltages with a multimeter first** (`12.0V` and `5.0V`) before connecting the ESP32 or fan!
> * **Common Ground (`GND`):** power supply negative, step-down converter grounds, fan `GND`, ESP32 `GND`, and BME280 `GND` **must all be tied together**. Without a shared ground, PWM control and RPM reading will not work.

---

## Wiring Diagram

![Evaporative Humidifier Wiring Diagram](docs/wiring.svg)

### Pinout Table

| Component | Component Pin | Connection | Notes |
|---|---|---|---|
| **PSU ≥ 12V** | `+V` | `IN+` of 5V step-down (and fan `+12V` directly or via 12V step-down) | Never feed ≥ 12V directly into the ESP32! |
| **Step-down 5V** | `OUT+ (5.0V)` | ESP32 **`VIN` (5V)** | Set to 5.0V with a multimeter before wiring |
| **Step-down 5V** | `GND` | Common **`GND`** bus | Tied to PSU, fan, ESP32, and BME280 ground |
| **STRATUS 140 NGB 1-P B** | `+12V` | **`+12V`** rail | From 12V PSU or 12V step-down |
| **STRATUS 140 NGB 1-P B** | `GND` | Common **`GND`** bus | |
| **STRATUS 140 NGB 1-P B** | `PWM` (pin 4, usually blue) | ESP32 **`D25` (`GPIO 25`)** | 25 kHz PWM control signal |
| **STRATUS 140 NGB 1-P B** | `TACH / RPM` (pin 3, usually yellow/green) | ESP32 **`D26` (`GPIO 26`)** | Open-collector RPM input (`INPUT_PULLUP` + 25 kHz filter) |
| **BME280 (I2C)** | `VCC` | ESP32 **`3V3`** | **3.3V only** (do not use 5V!) |
| **BME280 (I2C)** | `GND` | Common **`GND`** bus | |
| **BME280 (I2C)** | `SDA` | ESP32 **`D21` (`GPIO 21`)** | Default I2C data line |
| **BME280 (I2C)** | `SCL` | ESP32 **`D22` (`GPIO 22`)** | Default I2C clock line |

> [!TIP]
> If your BME280 breakout has 6 pins (`CSB` and `SDO`), `CSB` must be pulled high (`3V3`, usually has an onboard pull-up) for I2C mode, and `SDO` selects the address (`GND` → `0x76`, `3V3` → `0x77`). The firmware auto-detects both addresses.

---

## Step-by-Step Assembly

1. **Mechanics (enclosure & airflow):**
   * 3D-print [`housing.stl`](housing.stl) — it serves as the mounting frame that holds both the **Stadler Form** evaporative filter and the 140 mm **STRATUS 140 NGB 1-P B** fan together.
   * Place the **Stadler Form** evaporative filter upright in the housing/water reservoir so its bottom edge sits in water and wicks moisture upward.
   * Mount the **STRATUS 140 NGB 1-P B** fan on top of the housing (ideally as an **exhaust fan**, pulling dry air through the wet wick and blowing humidified air upward).
   * Keep all electronics (ESP32 + buck converters) in a dry compartment or outside the tank, away from water and direct humid exhaust.
   * Mount the **BME280** near the **air intake** (before the wet filter) so it reads ambient room air instead of saturated exhaust air.
2. **Electronics (bench test before closing):**
   * Power the buck converters and **calibrate `5.0V`** (and `12.0V` if using a >12V PSU) using a multimeter.
   * Disconnect power, tie all `GND` lines together, connect the fan (`+12V`, `GND`, `PWM -> D25`, `RPM -> D26`), `BME280` (`3V3`, `GND`, `SDA -> D21`, `SCL -> D22`), and the regulated `5.0V` output to ESP32 `VIN`.
   * Tip: when plugging the ESP32 into your PC via USB for the initial flash, disconnect the external `5V` wire from `VIN` first (after the initial flash you can update exclusively over Wi-Fi OTA).

---

## Firmware Configuration & Flashing (ESP32)

This project uses **PlatformIO**.

### 1. Create your local secrets file (`src/secrets.h`)
Copy the template `src/secrets.example.h` to `src/secrets.h` and fill in your 2.4 GHz Wi-Fi credentials and (optionally) your Xiaomi sensor MAC address and `BLE KEY`:

```bash
cp src/secrets.example.h src/secrets.h
```

*(Note: `src/secrets.h` is listed in `.gitignore` so your credentials will never be committed).*

### 2. Initial Flash (USB)
```bash
pip install platformio
python -m platformio run -e esp32dev -t upload
```

The first flash writes the dual-slot OTA partition table (`partitions_ota.csv`). On boot, the ESP32 connects to your Wi-Fi network (STA mode only, no open AP) and starts the web server at:
* `http://humidifier.local/` (or the DHCP IP printed on Serial / shown in your router).

### 3. Wireless Updates (Wi-Fi OTA)
* **Via browser:** open `http://humidifier.local/update` (or `http://<IP>/update`) and upload `.pio/build/esp32dev/firmware.bin`.
* **Via CLI (PlatformIO):**
  ```bash
  python -m platformio run -e esp32dev_ota -t upload
  ```
  *(If mDNS is unavailable on your network, replace `humidifier.local` with the ESP32's IP address in `platformio.ini`).*

---

## Optional Xiaomi `LYWSD03MMC` Sensor Setup

All three operating modes are supported automatically:
1. **Stock Xiaomi firmware (passive MiBeacon decryption — no sensor flashing required):**
   * Pair the sensor in **Xiaomi Home**, then extract its 32-hex-character **`BLE KEY`** (Mi Bind Key) using [Xiaomi-cloud-tokens-extractor](https://github.com/PiotrMachowski/Xiaomi-cloud-tokens-extractor).
   * Put the MAC and `XIAOMI_BIND_KEY` into `src/secrets.h`. The ESP32 decrypts broadcasts passively using hardware AES-CCM — the CR2032 battery lasts ~1 year and Xiaomi Home keeps working normally.
2. **Custom `pvvx / ATC` firmware:**
   * If you flash `pvvx`, the sensor broadcasts unencrypted `PVVX (0x181A)`, `ATC1441`, or `BTHome v2 (0xFCD2)` packets, which the ESP32 decodes automatically without needing a bind key.
3. **Without a Xiaomi sensor (BME280 only):**
   * Leave `XIAOMI_MAC` empty (`""`) or keep the placeholder in `src/secrets.h` — the ESP32 skips BLE initialization completely and runs AUTO regulation and charts purely on the local **BME280**.

---

## Android App + Home Screen Widget (`android/`)

The native Kotlin Android app lives in [`android/`](android/). It supports **English** (default) and **Polish** (`values-pl`), following the device language automatically or switchable manually in the app's Settings dialog.

### Download Prebuilt APK
Grab the ready-to-install APK directly from **[Releases → Latest](https://github.com/bejekk/esp32-evaporative-humidifier/releases/latest)** (`EvaporativeHumidifier-v1.5.apk`).

### Building from Source
Requires **JDK 17**, **Android SDK (API 34)**, and **Gradle 8.7** (or Android Studio):
```bash
cd android
gradle assembleDebug
```
The compiled APK is generated at `android/app/build/outputs/apk/debug/app-debug.apk`. After installing on your phone, tap the Settings gear icon in the top right to enter `humidifier.local` or your ESP32's static IP address (and optionally switch the app language). Add the Home Screen widget via **"Add widget to home screen"** in the *Charts & Options* tab.

---

## REST API (JSON)

The ESP32 exposes a local HTTP JSON API (with CORS) used by the Android app, widget, and built-in Web UI:

* `GET /api/status` — full device telemetry in JSON (humidity, temperature, dew point, BME280 readings & pressure hPa, fan RPM/PWM, mode, hysteresis, timer, filter hours, plus separate `xiaomiHistory` and `bmeHistory` arrays with NTP Unix timestamps).
* `POST /api/control` *(also accepts `GET`)* — form/query parameters:
  * `power=0|1`
  * `mode=auto|manual`
  * `targetHumidity=30..80`, `hysteresis=1..10`, `autoPwm=20..100`
  * `manualPwm=0..100`
  * `nightMode=0|1`, `nightMaxPwm=20..60`
  * `timerMin=0|60|120|240|480`
  * `sensorSource=auto|xiaomi|bme280`
  * `resetFilter=1`
* `POST /api/poll` — triggers an immediate BLE reading from the Xiaomi sensor.
* `GET/POST /update` — Web OTA update page and firmware upload endpoint.

---

## License

[MIT](LICENSE)
