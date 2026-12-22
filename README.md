# Dongley

**Dongley** is a smart bedside alarm clock and environmental monitor for ESP32 (ESP-IDF, modern C++20/C++26) — and a **real-world showcase project** demonstrating how [`espbase`](https://github.com/tapted/espbase), [`halpp`](https://github.com/tapted/halpp), and [`happy`](https://github.com/tapted/happy) compose into a clean, multi-board smart home firmware.

Rather than hiding the RTOS behind YAML or an opinionated framework, Dongley owns `app_main()`, avoids heap churn in hot paths, compiles from a single codebase for both an **ESP32-S3 DevKitC** breadboard prototype and a **Seeed Studio XIAO ESP32-C3** bedside enclosure, and exposes its full state over **Home Assistant MQTT Auto-Discovery** and an **embedded local web dashboard** simultaneously.

---

## Why This Repo Exists: The Dependency Showcase

Dongley is built as a living reference integration for three companion C++ ESP-IDF libraries (included as git submodules under `deps/`):

```mermaid
flowchart TB
    APP["<b>dongley</b> (Application)<br/>AlarmClock&lt;5&gt; · LVGL OLED UI · Touch &amp; Nightlight · Sensors"]

    subgraph DEPS["Companion C++ Libraries (deps/)"]
        HAPPY["<b>happy</b> — Smart Home Entities &amp; Transports<br/>MQTT Auto-Discovery · Embedded HTTP/SSE Dashboard · LAN OTA"]
        HALPP["<b>halpp</b> — Hardware Abstraction Layer<br/>Compile-Time Board Presets · Zero-Alloc Drivers · Wi-Fi / NTP"]
        ESPBASE["<b>espbase</b> — C++ &amp; RTOS Foundation<br/>MainLoop · EspResult/EspError · Boot &amp; OTA Safety · HTTP Logs"]
    end

    IDF["<b>ESP-IDF &amp; FreeRTOS</b> (ESP32-S3 / ESP32-C3)"]

    APP --> HAPPY
    APP --> HALPP
    APP --> ESPBASE
    HAPPY --> ESPBASE
    HALPP --> ESPBASE
    ESPBASE --> IDF
```

### What Each Library Demonstrates in Dongley

| Library | Role | Concrete Examples in This Repo |
| :--- | :--- | :--- |
| **[`espbase`](https://github.com/tapted/espbase)** | **RTOS, Error Handling & Boot Safety** | • Exception-free `EspResult<T>` / `EspError` error propagation throughout.<br/>• Cooperative single-loop scheduling via `MainLoop` & `MainLoopTask` ([`main/dongley.cpp`](main/dongley.cpp), [`main/dongley_clock.cpp`](main/dongley_clock.cpp), [`main/dongley_sensors.cpp`](main/dongley_sensors.cpp)) and parallel display init via `EspTask` ([`main/dongley_display.cpp`](main/dongley_display.cpp)).<br/>• Crash-loop detection (`check_crash_loop`), delayed power management (`delayed_pm_enable`), RAII `NvsStore`, HTTP ring-buffer log streaming at `/logs/` (`network_logger`), and a **3-gate OTA rollback watchdog** (`start_ota_rollback_watchdog`) that only confirms a fresh OTA once Display, MQTT, and NTP all come up cleanly. |
| **[`halpp`](https://github.com/tapted/halpp)** | **Compile-Time Board Config & Drivers** | • Multi-board hardware abstraction in [`src/hal/board.hpp`](src/hal/board.hpp): a shared `DongleyBase<Base>` template extends upstream presets (`Esp32S3DevKitC` and `SeeedXiaoEsp32C3`) with compile-time `static_assert` pin verification — zero runtime branching.<br/>• Zero-allocation hardware drivers: `Ssd1306` + LVGL v9 `Display` with scoped mutex `Guard`, `I2C7Seg` (HT16K33) + `ClockTask`, tickless LEDC `Passive` buzzer with built-in beeps/melodies, RMT `LedStrip` (WS2812 RGB & SK6812 RGBW), ISR + timer `DebouncedInput` (touch buttons & digital LDR), and `DefaultNetwork` (Wi-Fi, DPP provisioning, SNTP). |
| **[`happy`](https://github.com/tapted/happy)** | **Protocol-Agnostic Smart Home & OTA** | • Hardware-first entities (`AlarmController`, `Light`, `Select`, `Text`, `Button`, `Sensor`, `StatefulSensor`, `SystemDiagnostics`, `LastWillStatus`, `OtaController`) persisted to NVS and registered once via `HAPPY_DEFINE_DEVICE` ([`main/dongley_device.cpp`](main/dongley_device.cpp)).<br/>• **Dual transports running side-by-side** with zero duplicated entity logic: **Home Assistant MQTT Auto-Discovery** (`MqttDevice`) + **Embedded HTTP Dashboard SPA** (`HttpDashboard` with live Server-Sent Events in [`main/dongley_network.cpp`](main/dongley_network.cpp)).<br/>• Integrated LAN OTA workflow (`idf.py ota` & `idf.py ota_manager`) wired in the root [`CMakeLists.txt`](CMakeLists.txt), backed by zero-allocation JSON from [`stack_json`](https://github.com/tapted/stack_json). |

---

## Features

* **Dual Displays**
  * **4-Digit 7-Segment Clock (HT16K33 over I2C):** Runs a live auto-scaling boot stopwatch while connecting, then switches seamlessly to wall-clock time via `halpp`'s `ClockTask` once NTP syncs.
  * **128×64 SSD1306 OLED (LVGL v9):** Displays a circular-scrolling **Message of the Day (MOTD)**, live temperature & humidity, and the formatted current date in the footer — with brightness, hardware horizontal scroll speed, and full-screen "torch" controls.
* **5 Configurable Alarms (`AlarmClock<5>`)**
  * Each alarm exposes a time picker, weekday bitmask, tone selector (**14 built-in tones & melodies** including *Korobeiniki*, *Shanty*, *Jasmine Flower*, *Radioactive*, *Ambient*, and UI beeps), and a one-click test button, all persisted in NVS ([`src/alarm_clock.cpp`](src/alarm_clock.cpp)).
* **Nightlight / Indicator LED & Touch Controls**
  * RGB / RGBW addressable LED strip control (`Light` entity). On the XIAO ESP32-C3 build with an **SK6812 RGBW** strip, neutral white is automatically offloaded to the dedicated white emitter (`w = min(r, g, b)`).
  * On the XIAO ESP32-C3 (v2) hardware, two TTP223 capacitive touch pads provide physical **Snooze** (stops an active alarm buzzer) and **Nightlight Toggle**.
* **Environmental & System Telemetry**
  * Temperature and humidity via DHT22 (plus a secondary DHT11 on the S3 prototype) and ambient light sensing (analog ADC percentage on XIAO C3; digital light/dark threshold on S3).
  * Built-in `HAPPY::Entities::SystemDiagnostics` reporting boot time, reboot reason, compile date, free IRAM/SPIRAM, firmware size, IP address, and internal SoC temperature.
* **Production-Grade Resilience**
  * **3-Gate OTA Rollback Watchdog:** New OTA firmware must initialize the SSD1306 display, start MQTT, and complete NTP sync within 120 seconds or the ESP-IDF bootloader automatically rolls back to the previous slot.
  * **Crash-Loop Guard:** Detects repeated early crashes and lights the LED strip dim red as a visual fault indicator.
  * **Tickless Idle Power Management:** FreeRTOS tickless idle (`500 Hz`) with delayed PM enable so boot remains fast.
  * **Live Local Web UI & Logs:** Embedded SPA at `http://<device-ip>/` (live SSE entity controls) and streaming logs at `http://<device-ip>/logs/`.

---

## Supported Hardware Variants

Dongley uses [`CMakePresets.json`](CMakePresets.json), [`main/Kconfig.projbuild`](main/Kconfig.projbuild), and [`src/hal/board.hpp`](src/hal/board.hpp) to target two boards from one codebase:

| Aspect | `default` — ESP32-S3 DevKitC Prototype | `xiao_c3` — Seeed Studio XIAO ESP32-C3 (v2) |
| :--- | :--- | :--- |
| **Board Preset** | [`Esp32S3DevKitC`](https://github.com/tapted/halpp/blob/main/src/halpp/boards/esp32s3_devkitc.hpp) ([Hardware Notes](https://github.com/tapted/halpp/blob/main/src/halpp/boards/esp32s3_devkitc.md)) | [`SeeedXiaoEsp32C3`](https://github.com/tapted/halpp/blob/main/src/halpp/boards/seeed_xiao_esp32c3.hpp) |
| **SoC / Memory** | ESP32-S3 (dual-core, 16 MB Flash, 8 MB Octal PSRAM) | ESP32-C3 (single-core RISC-V, 4 MB Flash) |
| **Partitions** | [`partitions.csv`](partitions.csv) (dual 4 MB OTA + 7 MB SPIFFS) | [`partitions_4mb.csv`](partitions_4mb.csv) (dual 1920 KB OTA) |
| **Console** | Hardware UART0 (`GPIO 43`/`44`) | Native USB Serial/JTAG (`GPIO 18`/`19`) |
| **I2C Bus (`0x3C` OLED, `0x70` 7-Seg)** | `GPIO 8` (SDA) / `GPIO 9` (SCL) | `D4` (`GPIO 6` SDA) / `D5` (`GPIO 7` SCL) |
| **Passive Buzzer (PWM)** | `GPIO 13` | `D10` (`GPIO 10`) |
| **Addressable LED** | `GPIO 48` — 1× onboard WS2812 RGB (`status_led`) | `D7` (`GPIO 20`) — 8× SK6812 RGBW strip (`nightlight`, configurable via `CONFIG_DONGLEY_LED_STRIP_COUNT`) |
| **Temp / Humidity** | `GPIO 4` (DHT22) + `GPIO 16` (DHT11) | `D0` (`GPIO 2`, DHT22) |
| **Ambient Light** | `GPIO 5` (digital `light` / `dark`) | `D1` (`GPIO 3`, analog LDR on `ADC1_CH3`, `0–100%`) |
| **Touch Buttons** | — | `D2` (`GPIO 4` Snooze), `D3` (`GPIO 5` Nightlight toggle) |

---

## Home Assistant Entities & Local Web UI

Every entity below is automatically published to Home Assistant via **MQTT Auto-Discovery** (grouped under `Dongley <MAC4>`) and simultaneously mirrored on the **embedded HTTP dashboard**:

| Category | Entities |
| :--- | :--- |
| **Alarms (`1`–`5`)** | Time, Day Mask, Tone (`Select`, 14 melodies/beeps), Test (`Button`) |
| **Lighting & Display** | `Nightlight` (XIAO C3) / `Onboard LED` (S3), `OLED Brightness`, `Torch` (all-pixels-on), `Scroll Speed` (`Off`, `1`–`8`), `Message of the Day` (`Text`) |
| **Sensors** | `DHT22 Temperature`, `DHT22 Humidity`, `DHT11 Temperature` & `Humidity` (S3 only), `Ambient Light Level` |
| **System & OTA** | `Reboot` (`Button`), `LastWillStatus` availability, `OtaController` (version, server URL, project, trigger), `SystemDiagnostics` (boot time, reboot reason, compile date, free IRAM/SPIRAM, firmware size, IP, core temp) |

### Embedded HTTP Endpoints

Once connected to Wi-Fi, point a browser at the device's IP address:

* **`http://<device-ip>/`** — Embedded `HAPPY::Transports::HttpDashboard` single-page app (real-time entity controls & live SSE updates over `/api/happy/*`).
* **`http://<device-ip>/logs/`** — Live `espbase` network log viewer (also linked directly from the dashboard header).

---

## Getting Started

### 1. Prerequisites

* **ESP-IDF** (v5.x / v6.x) with `idf.py` and CMake 3.22+
* **Python `paho-mqtt`** inside your ESP-IDF Python environment (optional, required for the local `ota` and `ota_manager` targets):
  ```bash
  pip install paho-mqtt
  ```

### 2. Clone with Submodules

```bash
git clone --recursive https://github.com/tapted/dongley.git
cd dongley
```

If you already cloned without `--recursive`:

```bash
git submodule update --init --recursive
```

### 3. Configure Wi-Fi, Timezone & MQTT

1. **Wi-Fi credentials (gitignored):** Create `src/network/ssid.h` (see [`src/network/README.md`](src/network/README.md)):
   ```c
   #define WIFI_SSID "your_wifi_ssid"
   #define WIFI_PASS "your_wifi_password"
   // Optional POSIX TZ string (defaults to AEST/AEDT in halpp::DefaultNetwork):
   // #define TIMEZONE "UTC0"
   ```
   *(Wi-Fi DPP provisioning is also enabled in `sdkconfig.defaults` if credentials are omitted.)*
2. **MQTT broker (firmware):** Update the broker URI and credentials in `dongley_device_begin()` inside [`main/dongley_device.cpp`](main/dongley_device.cpp).
3. **MQTT broker (local OTA scripts, gitignored):** Create `.ota_config.json` in the project root (see [`happy` OTA docs](https://github.com/tapted/happy/blob/main/scripts/README.md)):
   ```json
   {
     "broker": "192.168.1.10",
     "port": 1883,
     "user": "mqtt_user",
     "password": "mqtt_password"
   }
   ```

### 4. Build & Flash

Build and flash using the CMake preset for your hardware:

```bash
# ESP32-S3 DevKitC prototype
idf.py --preset default build flash monitor

# Seeed Studio XIAO ESP32-C3 (Alarm Clock v2)
idf.py --preset xiao_c3 build flash monitor
```

### 5. Local LAN OTA Updates

After the initial USB flash, iterate over Wi-Fi using the `happy` OTA toolchain wired into [`CMakeLists.txt`](CMakeLists.txt):

```bash
# One-shot build, auto-versioned manifest, HTTP serve & MQTT trigger
idf.py --preset xiao_c3 ota

# Or launch the persistent multi-preset web dashboard on http://localhost:8032/
idf.py --preset xiao_c3 ota_manager
```

---

## Repository Layout

```text
dongley/
├── CMakeLists.txt             # Top-level ESP-IDF project + local OTA / OTA Manager targets
├── CMakePresets.json          # Multi-board presets (default: ESP32-S3, xiao_c3: XIAO ESP32-C3)
├── sdkconfig.defaults*        # Shared & per-target ESP-IDF configuration defaults
├── partitions*.csv            # Dual-OTA partition tables (16 MB for S3, 4 MB for XIAO C3)
├── main/
│   ├── dongley.cpp            # app_main(): boot guards, LED strip, touch buttons, MainLoop
│   ├── dongley_clock.{hpp,cpp}# HT16K33 boot stopwatch & buzzer init
│   ├── dongley_device.{hpp,cpp}# HAPPY MqttDevice & display/system entities
│   ├── dongley_display.{hpp,cpp}# Parallel SSD1306 + LVGL v9 UI & MOTD entity
│   ├── dongley_network.{hpp,cpp}# HTTP server, /logs/ network logger & HAPPY HttpDashboard
│   ├── dongley_sensors.{hpp,cpp}# DHT22/DHT11, ambient light, SystemDiagnostics & date footer
│   └── Kconfig.projbuild      # Board selection & LED strip count options
├── src/
│   ├── alarm_clock.{hpp,cpp}  # AlarmClock<N> tying HAPPY AlarmController to halpp ClockTask/buzzer
│   ├── hal/board.hpp          # Compile-time halpp board config extending upstream presets
│   └── network/README.md      # Instructions for gitignored src/network/ssid.h
└── deps/                      # Git submodules showcased by this project
    ├── espbase/               # C++ / FreeRTOS foundation & boot reliability
    ├── halpp/                 # Hardware Abstraction Layer & board presets
    └── happy/                 # Protocol-agnostic Home Assistant entities, transports & OTA tools
```

---

## License

Licensed under the [Apache License 2.0](LICENSE).
