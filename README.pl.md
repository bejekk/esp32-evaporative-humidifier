> **[English](README.md)** | **Polski**

# DIY Nawilżacz Ewaporyzacyjny na ESP32 + Aplikacja Android

Inteligentny, cichy i tani nawilżacz ewaporyzacyjny zbudowany w oparciu o **ESP32-WROOM-32**, wentylator komputerowy 140 mm **STRATUS 140 NGB 1-P B**, wkład ewaporacyjny **Stadler Form**, lokalny czujnik **BME280 (I2C)** oraz opcjonalny zdalny czujnik pokojowy **Xiaomi Mi Temperature & Humidity Monitor 2 (`LYWSD03MMC`)** odczytywany pasywnie po Bluetooth LE.

W zestawie jest również **wbudowana strona WWW**, **bezprzewodowe aktualizacje firmware po Wi-Fi (OTA)** oraz **natywna aplikacja na Androida (PL / EN) z widgetem na ekran główny**.

---

## Możliwości

* **Tryb AUTO z histerezą wilgotności** (docelowa wilgotność `30–80%`, histereza `±1–10%`, moc wentylatora `20–100%`, zabezpieczenie fail-safe przy braku odczytu).
* **Tryb RĘCZNY (PWM 25 kHz)** z płynną regulacją `0–100%` i presetami.
* **Odporny na zakłócenia 25 kHz pomiar RPM** (sprzętowy timer `esp_timer` filtrujący przebicia PWM na przewodzie TACH).
* **Dwa źródła pomiaru (`Auto / Xiaomi / BME280`):**
  * opcjonalny zdalny **Xiaomi `LYWSD03MMC`** (pasywne odszyfrowywanie AES-CCM pakietów MiBeacon `0xFE95` na fabrycznym sofcie — bateria CR2032 działa ok. roku i nadal działa Xiaomi Home; obsługuje też `pvvx / ATC1441 / BTHome v2`),
  * lokalny **BME280** po I2C (temperatura, wilgotność, ciśnienie hPa — działa samodzielnie bez Xiaomi lub jako automatyczny fallback i dodatkowy podgląd).
* **Niezależna historia pomiarów dla obu czujników** z synchronizacją czasu NTP oraz wykresami `Xiaomi`, `BME280` i `Oba` nałożonymi na siebie.
* **Tryb nocny (cichy)** z konfigurowalnym limitem maks. PWM, **timer wyłączenia** (`1h / 2h / 4h / 8h`), **licznik godzin pracy maty/filtra** zapisywany w pamięci NVS oraz **detekcja zablokowanego wentylatora**.
* **Aktualizacje po Wi-Fi (OTA):** przez przeglądarkę (`http://humidifier.local/update`) lub PlatformIO (`esp32dev_ota`), bez podpinania kabla USB.
* **Natywna aplikacja na Androida (`android/`)** w ciemnym, matowym stylu Material 3 z **dwoma wersjami językowymi (Angielski i Polski)**, łukowym wskaźnikiem wilgotności, podglądem **BME280** (temp., wilgotność, ciśnienie hPa), wyborem źródła regulacji, osobnymi wykresami wilgotności i temperatury z osią czasu oraz **widgetem `4×2` na pulpit** (włącz/wyłącz, Auto/PWM, tryb nocny, odśwież).

---

## Lista części (BOM)

| Element | Model / parametry | Uwagi |
|---|---|---|
| **Mikrokontroler** | ESP32-WROOM-32 DevKit (30 lub 38 pin) | Z wbudowanym Wi-Fi i BLE |
| **Wentylator** | **STRATUS 140 NGB 1-P B** (140 mm, 4-pin PWM, 12V) | Cichy, ~1160 RPM przy 12V i 100% PWM |
| **Filtr / mata ewaporacyjna** | **Stadler Form** (filtr ewaporacyjny, np. seria Oskar / Karl) | Zasuwa/kaseta wkładana do zbiornika z wodą |
| **Czujnik lokalny** | **BME280** (moduł I2C, 3.3V) | Sprawdź czy to BME280 (Chip ID `0x60`), a nie BMP280 (`0x58`, bez wilgotności) |
| **Czujnik pokojowy** *(opcjonalny)* | **Xiaomi Mi Temperature & Humidity Monitor 2** (`LYWSD03MMC`) | Postawiony w pokoju z dala od mokrego filtra mierzy realną wilgotność w pomieszczeniu |
| **Zasilacz główny** | **DC co najmniej 12V** (min. 1A, np. 12V 1–2A) | Jeśli używasz zasilacza o wyższym napięciu (np. 15V, 19V od laptopa, 24V), **dodaj przetwornicę step-down do 12V** dla wentylatora |
| **Przetwornica dla ESP32** | **Step-down (buck) do 5.0V** (np. LM2596, MP1584, Mini360) | **Obowiązkowa** do zasilenia ESP32 z zasilacza ≥ 12V |
| **Obudowa / uchwyt** | Wydruk 3D obudowy na filtr i wentylator ([`housing.stl`](housing.stl)) + zbiornik na wodę | Model do druku 3D trzymający filtr Stadler Form i wentylator STRATUS 140 |

---

## Ważne: Zasilanie (12V i przetwornice Step-Down)

> [!IMPORTANT]
> **Zasilacz musi mieć co najmniej 12V DC** (wentylator STRATUS 140 jest na 12V — przy niższym napięciu kręci się znacznie wolniej).
>
> * **Jeśli Twój zasilacz ma dokładnie 12V:** podłączasz go bezpośrednio do zasilania wentylatora (`+12V` i `GND`), a **do zasilenia ESP32 musisz użyć przetwornicy step-down obniżającej napięcie z 12V do 5.0V** (podpiętej do pinu `VIN / 5V` i `GND` w ESP32).
> * **Jeśli Twój zasilacz ma napięcie wyższe niż 12V** (np. 15V, 19V, 24V): musisz użyć **dwóch przetwornic step-down**:
>   1. **Step-down #1 → ustawiona na `12.0V`** (do zasilania wentylatora `STRATUS 140 NGB 1-P B`),
>   2. **Step-down #2 → ustawiona na `5.0V`** (do zasilania `ESP32` przez `VIN / 5V`).
> * **Zawsze najpierw ustaw napięcie wyjściowe przetwornic multimetrem** (odpowiednio `12.0V` i `5.0V`), zanim podłączysz ESP32 i wentylator!
> * **Wspólna masa (`GND`):** minus zasilacza, masa przetwornic step-down, masa wentylatora (`GND`), masa ESP32 (`GND`) oraz masa BME280 (`GND`) **muszą być ze sobą połączone**. Bez wspólnej masy sterowanie PWM i odczyt RPM nie będą działać.

---

## Schemat podłączenia

![Schemat podłączenia nawilżacza](docs/wiring.svg)

### Tabela połączeń pinów

| Komponent | Pin komponentu | Połączenie | Uwagi |
|---|---|---|---|
| **Zasilacz ≥ 12V** | `+V` | Wejście `IN+` przetwornicy 5V (oraz `12V` wentylatora bezpośrednio lub przez step-down 12V) | Nigdy nie podawaj ≥ 12V bezpośrednio na ESP32! |
| **Step-down 5V** | `OUT+ (5.0V)` | ESP32 **`VIN` (5V)** | Ustaw dokładnie 5.0V przed podłączeniem |
| **Step-down 5V** | `GND` | Wspólna szyna **`GND`** | Połączona z `GND` zasilacza, wentylatora i ESP32 |
| **STRATUS 140 NGB 1-P B** | `+12V` | Linia **`+12V`** | Z zasilacza 12V lub ze step-down 12V |
| **STRATUS 140 NGB 1-P B** | `GND` | Wspólna szyna **`GND`** | |
| **STRATUS 140 NGB 1-P B** | `PWM` (pin 4, zwykle niebieski) | ESP32 **`D25` (`GPIO 25`)** | Sygnał PWM 25 kHz |
| **STRATUS 140 NGB 1-P B** | `TACH / RPM` (pin 3, zwykle żółty/zielony) | ESP32 **`D26` (`GPIO 26`)** | Odczyt obrotów (wewnętrzny `INPUT_PULLUP` + filtr 25 kHz) |
| **BME280 (I2C)** | `VCC` | ESP32 **`3V3`** | **Tylko 3.3V** (nie 5V!) |
| **BME280 (I2C)** | `GND` | Wspólna szyna **`GND`** | |
| **BME280 (I2C)** | `SDA` | ESP32 **`D21` (`GPIO 21`)** | Domyślna magistrala I2C |
| **BME280 (I2C)** | `SCL` | ESP32 **`D22` (`GPIO 22`)** | Domyślna magistrala I2C |

> [!TIP]
> Jeśli Twój moduł BME280 ma 6 pinów (dodatkowe `CSB` i `SDO`), w trybie I2C pin `CSB` musi być w stanie wysokim (`3V3`, zazwyczaj ma pull-up na płytce), a `SDO` wybiera adres (`GND` → `0x76`, `3V3` → `0x77`). Program automatycznie wykrywa oba adresy.

---

## Jak to złożyć krok po kroku

1. **Mechanika (obudowa i przepływ powietrza):**
   * Wydrukuj w 3D model [`housing.stl`](housing.stl) — to obudowa/uchwyt trzymający razem filtr ewaporacyjny **Stadler Form** oraz wentylator 140 mm **STRATUS 140 NGB 1-P B**.
   * Włóż filtr ewaporacyjny **Stadler Form** pionowo do uchwytu i ustaw w zbiorniku na wodę, tak aby jego dolna część stała w wodzie i podciągała wilgoć kapilarnie w górę maty.
   * Zamontuj wentylator **STRATUS 140 NGB 1-P B** na obudowie (najlepiej jako **wyciągowy** — zasysający powietrze z zewnątrz przez mokry filtr i wyrzucający nawilżone powietrze do góry).
   * Elektronikę (ESP32 + przetwornice step-down) umieść w suchej części obudowy lub na zewnątrz, z dala od wody i bezpośredniego strumienia wilgotnego powietrza.
   * Czujnik **BME280** zamontuj najlepiej po stronie **wlotu** powietrza (przed mokrym filtrem), żeby nie mierzył sztucznie zawyżonej wilgotności na wylocie.
2. **Elektronika (test na stole przed zamknięciem obudowy):**
   * Podłącz zasilacz do przetwornic step-down i **ustaw miernikiem `5.0V`** (oraz `12.0V`, jeśli zasilacz ma > 12V).
   * Odłącz zasilanie, połącz masy (`GND`), podłącz wentylator (`+12V`, `GND`, `PWM -> D25`, `RPM -> D26`), `BME280` (`3V3`, `GND`, `SDA -> D21`, `SCL -> D22`) oraz wyjście `5.0V` do `VIN` ESP32.
   * Pamiętaj: gdy podłączasz ESP32 kablem USB do komputera w celu pierwszego wgrania kodu, najlepiej na chwilę odłączyć przewód `5V` z przetwornicy (albo używać po pierwszym wgraniu wyłącznie OTA po Wi-Fi).

---

## Konfiguracja i wgranie oprogramowania na ESP32

Projekt korzysta z **PlatformIO**.

### 1. Utwórz plik z własnymi danymi (`src/secrets.h`)
Skopiuj szablon `src/secrets.example.h` jako `src/secrets.h` i wpisz swoje dane sieci Wi-Fi (2.4 GHz) oraz opcjonalnie adres MAC i `BLE KEY` czujnika Xiaomi:

```bash
cp src/secrets.example.h src/secrets.h
```

*(Plik `src/secrets.h` jest w `.gitignore`, więc Twoje hasła nie trafią do repozytorium).*

### 2. Pierwsze wgranie (przez USB)
```bash
pip install platformio
python -m platformio run -e esp32dev -t upload
```

Podczas pierwszego wgrania zapisywana jest tablica partycji z dwoma slotami OTA (`partitions_ota.csv`). Po restarcie ESP32 połączy się z Twoim Wi-Fi (wyłącznie tryb STA, bez własnego AP) i uruchomi serwer pod:
* `http://humidifier.local/` (lub adres IP wypisany na porcie szeregowym / w routerze).

### 3. Kolejne aktualizacje bez kabla USB (Wi-Fi OTA)
* **Z przeglądarki:** wejdź na `http://humidifier.local/update` (lub `http://<IP>/update`) i wgraj plik `.pio/build/esp32dev/firmware.bin`.
* **Z terminala (PlatformIO):**
  ```bash
  python -m platformio run -e esp32dev_ota -t upload
  ```
  *(Jeśli mDNS nie działa w Twojej sieci, wpisz w `platformio.ini` adres IP ESP32 zamiast `humidifier.local`).*

---

## Konfiguracja czujnika Xiaomi `LYWSD03MMC` (opcjonalnie)

Masz trzy możliwości (wszystkie wspierane automatycznie przez kod ESP32):
1. **Fabryczny soft Xiaomi (pasywne odszyfrowywanie MiBeacon — zero flashowania czujnika):**
   * Dodaj czujnik w aplikacji **Xiaomi Home**, a następnie wyciągnij jego 32-znakowy **`BLE KEY`** (Mi Bind Key) narzędziem [Xiaomi-cloud-tokens-extractor](https://github.com/PiotrMachowski/Xiaomi-cloud-tokens-extractor).
   * Wpisz MAC i `XIAOMI_BIND_KEY` do `src/secrets.h`. ESP32 będzie pasywnie odszyfrowywać pakiety (sprzętowy AES-CCM) — bateria trzyma ~rok, a aplikacja Xiaomi Home dalej normalnie działa.
2. **Alternatywny firmware `pvvx / ATC`:**
   * Po wgraniu `pvvx` czujnik rozgłasza nieszyfrowane pakiety (`PVVX 0x181A`, `ATC1441` lub `BTHome v2 0xFCD2`), które ESP32 dekoduje automatycznie bez żadnego klucza.
3. **Bez czujnika Xiaomi:**
   * Zostaw `XIAOMI_MAC` puste (`""`) lub domyślne w `src/secrets.h` — ESP32 nie uruchamia wtedy skanowania BLE, a regulacja AUTO i wykresy działają całkowicie samodzielnie w oparciu o lokalny czujnik **BME280**.

---

## Aplikacja Android + Widget (`android/`)

Kod natywnej aplikacji w Kotlinie znajduje się w folderze [`android/`](android/). Aplikacja wspiera **język angielski** (domyślny) oraz **polski** (`values-pl`) — dopasowuje się automatycznie do języka systemu, a ponadto pozwala ręcznie przełączyć język w oknie ustawień.

### Pobranie gotowego pliku APK
Gotową aplikację do bezpośredniej instalacji na telefonie pobierzesz z zakładki **[Releases → Latest](https://github.com/bejekk/esp32-evaporative-humidifier/releases/latest)** (`EvaporativeHumidifier-v1.5.apk`).

### Budowanie ze źródeł
Wymagane: **JDK 17**, **Android SDK (API 34)** i **Gradle 8.7** (lub Android Studio):
```bash
cd android
gradle assembleDebug
```
Gotowy plik pojawi się w `android/app/build/outputs/apk/debug/app-debug.apk`. Po instalacji na telefonie wejdź w ustawienia (ikona zębatki w prawym górnym rogu) i wpisz adres `humidifier.local` lub stałe IP ESP32 z routera (możesz tam też zmienić język aplikacji). Widget na ekran główny dodasz przyciskiem **„Dodaj widget na ekran główny”** w zakładce *Wykres i opcje*.

---

## REST API (JSON)

ESP32 udostępnia lokalne HTTP API (z CORS), z którego korzysta aplikacja Android, widget i strona WWW:

* `GET /api/status` — pełny stan w JSON (wilgotność, temperatura, punkt rosy, BME280, ciśnienie hPa, RPM, PWM, tryb, histereza, timer, godziny filtra, osobne historie `xiaomiHistory` i `bmeHistory` z timestampami NTP).
* `POST /api/control` *(działa też przez `GET`)* — parametry formularza/query:
  * `power=0|1`
  * `mode=auto|manual`
  * `targetHumidity=30..80`, `hysteresis=1..10`, `autoPwm=20..100`
  * `manualPwm=0..100`
  * `nightMode=0|1`, `nightMaxPwm=20..60`
  * `timerMin=0|60|120|240|480`
  * `sensorSource=auto|xiaomi|bme280`
  * `resetFilter=1`
* `POST /api/poll` — wymuszenie natychmiastowego odczytu czujnika Xiaomi BLE.
* `GET/POST /update` — panel i endpoint bezprzewodowej aktualizacji OTA.

---

## Licencja

[MIT](LICENSE)
