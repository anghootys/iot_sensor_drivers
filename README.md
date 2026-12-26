# ESP32 Arduino sensor and relay drivers

Five independent drivers share the same pattern: configure with `begin(config)` in `setup()`, then call `read()` in `loop()`. Each driver has its own configuration and output structs. The relay additionally has `on()`, `off()`, and `set(bool)`, each returning a `RelayOutput`. See [`examples/BasicUsage/BasicUsage.ino`](examples/BasicUsage/BasicUsage.ino) for a complete sketch.

## Installation

1. Install the ESP32 board package in Arduino IDE and select your ESP32 board.
2. Install **DHT sensor library by Adafruit** (and its **Adafruit Unified Sensor** dependency) and **MFRC522 by GithubCommunity** using Library Manager. SPI is provided by the ESP32 Arduino core.
3. Copy the five driver `.h`/`.cpp` pairs and `DriverCommon.h` into your sketch folder, alongside the `.ino` file. For the example, copy those files into `examples/BasicUsage/`, then open `BasicUsage.ino`. Alternatively, add the source files to your existing build system.
4. Adjust the pins, calibration values, and relay polarity for your hardware. Start the Serial Monitor at 115200 baud if using the example.

The example pin assignments target a **classic ESP32**, not every ESP32 variant. Check your board's pinout before wiring.

Individual Wokwi examples are in [`examples/wokwi/`](examples/wokwi/README.md).

## Interface

| Driver | Configuration | Output | Purpose |
| --- | --- | --- | --- |
| `Dht11Driver` | `Dht11Config` | `Dht11Output` | Temperature in Celsius and relative humidity |
| `SoilMoistureDriver` | `SoilMoistureConfig` | `SoilMoistureOutput` | YL-69 analog reading and calibrated moisture estimate |
| `LdrDriver` | `LdrConfig` | `LdrOutput` | Analog light reading and day/night classification |
| `RfidDriver` | `RfidConfig` | `RfidOutput` | MFRC522 card UID |
| `RelayDriver` | `RelayConfig` | `RelayOutput` | Command and inspect a relay's commanded state |

All `begin()` methods return `DriverStatus`. Output structs have a `status` field: check for `DriverStatus::Ok` before using other fields. `NotInitialized` means setup did not succeed, `InvalidConfig` means a basic configuration check failed, and `ReadError` means a device read or initialization failed. RFID returns `NoData` when there is no new card. `driverStatusToString()` provides readable status text. GPIO validity and hardware wiring are not fully checked by the drivers.

Set a config's `debug` to `true` for labeled Serial diagnostics; initialize `Serial` first. Debugging is off by default. Analog sensors and relay output print on each operation when debugging is enabled, so frequent polling can produce a lot of output. No sensor data is valid until its output status is `Ok`.

## Wiring and calibration

- **Voltage:** ESP32 GPIOs are not 5 V tolerant. Ensure every signal connected to the ESP32 stays within its permitted range. Use 3.3 V for the MFRC522 and compatible sensor modules, and common ground. Check module specifications before connecting power or signals.
- **DHT11:** Connect data to a suitable GPIO and use a pull-up resistor to 3.3 V if your module does not already have one. `read()` caches both successes and failures for two seconds, as the sensor cannot be sampled rapidly. Values after a failed read are not valid.
- **YL-69:** Connect the module's analog output (AO), not its digital output (DO), to an ADC pin. Record `dryRaw` in dry conditions and `wetRaw` in wet conditions; either direction is supported. These correspond to 0% and 100% respectively; values are clamped between them. `isDry` is true at or below `dryThresholdPercent`. This is a relative estimate, not a measurement of absolute soil water content. Resistive probes can corrode, particularly when continuously powered.
- **LDR:** Use an LDR in a voltage divider, or an analog light module. Read `rawValue` in representative day and night conditions, then choose `brightnessThreshold` between them. Set `brighterWhenHigher` according to the observed direction. Equality counts as day. Thresholds are raw ADC counts, not lux.
- **ADC:** The defaults assume the usual 12-bit ESP32 Arduino ADC range of 0–4095. The drivers do not change ADC resolution or attenuation, which are global/board-dependent settings. Configure these in your sketch if necessary and calibrate using the resulting readings. On classic ESP32, ADC1 pins (such as GPIO 34 and 35) are preferable when Wi-Fi is used because ADC2 can conflict with Wi-Fi.
- **RFID:** This driver assumes an **MFRC522** reader and reads UIDs only. Wire SS/SDA, SCK, MISO, MOSI and RST according to `RfidConfig`. By default the driver initializes the global SPI bus; set `initializeSpi = false` if your application already initialized it. A successful scan halts the card, so remove and present it again for another scan. UID-based identification alone is not secure authentication.
- **Relay:** Set `activeHigh` to match the relay module; many modules are active-low. `initialOn` defaults to false. The driver sets the GPIO latch before making the pin an output to reduce glitches, but cannot guarantee the relay remains off during reset or boot; use suitable hardware safeguards. The returned `isOn` is the last commanded state, not contact feedback. Use a properly rated driver/module, suitable power supply and isolation; never connect a bare relay coil directly to an ESP32 pin. Mains wiring requires appropriate electrical expertise and safety precautions.
