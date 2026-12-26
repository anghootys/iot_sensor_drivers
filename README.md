# ESP32 Arduino sensor, actuator and network drivers

Eight independent drivers share the same pattern: configure with `begin(config)` in `setup()`, then work with the driver from `loop()`. Sensor and display drivers expose `read()`; the relay additionally has `on()`, `off()`, and `set(bool)`; the platform driver is pumped with `loop()`. Every `begin()` and every operation returns a `DriverStatus`, and every driver accepts a `debug` flag for labeled Serial diagnostics. See [`examples/BasicUsage/BasicUsage.ino`](examples/BasicUsage/BasicUsage.ino) for all sensor, relay and display drivers in one sketch, and [`examples/PlatformUsage/PlatformUsage.ino`](examples/PlatformUsage/PlatformUsage.ino) for the network flow with MQTT subscriptions.

## Installation

1. Install the ESP32 board package in Arduino IDE and select your ESP32 board.
2. Install **DHT sensor library by Adafruit** (and its **Adafruit Unified Sensor** dependency), **MFRC522 by GithubCommunity**, **PubSubClient by Nick O'Leary**, and **LiquidCrystal by Arduino** using Library Manager. The platform driver uses the ESP32 WiFi core and PubSubClient.
3. Copy `DriverCommon.h` plus the `.h`/`.cpp` pairs of the drivers you use into your sketch folder, alongside the `.ino` file. Platform sketches also need `JsonPayload.h` and `JsonPayload.cpp` for automatic JSON generation. For an example, copy those files into the example's folder, then open its `.ino`. Alternatively, add the source files to your existing build system.
4. Adjust the pins, calibration values, and polarity settings for your hardware. Start the Serial Monitor at 115200 baud if using an example.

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
| `LcdDriver` | `LcdConfig` | `LcdOutput` | 16x2 (or 20x4) character LCD via the standard LiquidCrystal library |
| `WiFiDriver` | `WiFiConfig` | `WiFiOutput` | Station-mode WiFi: connect, inspect, disconnect |
| `PlatformDriver` | `PlatformConfig` | `DriverStatus` | ThingsBoard MQTT token authentication, telemetry, attributes and RPC |

All `begin()` methods return `DriverStatus`. Output structs have a `status` field: check for `DriverStatus::Ok` before using other fields. `NotInitialized` means setup did not succeed or the feature is not configured, `InvalidConfig` means a basic configuration check failed, `NoData` means the device has nothing new (RFID without a card), `ReadError` means a device or network read/connection failed, and `WriteError` means a write to a device was rejected. `driverStatusToString()` provides readable status text. GPIO validity and hardware wiring are not fully checked by the drivers.

Set a config's `debug` to `true` for labeled Serial diagnostics (each driver prints under its own tag, such as `[LCD]` or `[MQTT]`); initialize `Serial` first. Debugging is off by default. Analog sensors, the relay, and platform operations print on each operation when debugging is enabled, so frequent polling can produce a lot of output. No sensor data is valid until its output status is `Ok`.

## WiFi and platform drivers

`WiFiDriver` puts the radio in station mode and blocks in `begin()` until the network is joined or `connectionTimeoutMs` expires; a timeout returns `ReadError` and the sketch can call `begin()` again. `read()` is a non-blocking snapshot of the connection (state, RSSI, local IP). `disconnect()` leaves the driver initialized, so `begin()` reconnects.

### Automatic JSON payloads

`JsonPayload` builds JSON for the MQTT API, so a sketch does not need to write JSON strings or escape quotes itself:

```cpp
JsonPayload telemetry;
telemetry.add("temperature", climate.temperatureC);
telemetry.add("humidity", climate.humidityPercent);
telemetry.addBoolean("online", true);

platform.sendMqttTelemetry(telemetry);  // v1/devices/me/telemetry
```

Use `addString()` for text, `addBoolean()` for booleans, `addNull()` for JSON null, and `addJson()` for an already valid nested object/array. `withTimestamp(milliseconds)` produces ThingsBoard's `ts`/`values` form. Invalid input (an empty key, NaN, or infinity) makes the builder invalid and the send method returns `InvalidConfig`. The existing `String` overloads remain available for advanced raw payloads.

### ThingsBoard MQTT connection and credentials

`PlatformDriver` is a small MQTT-only layer. Configure one device access token;
it is sent as the MQTT username with a null MQTT password.

```cpp
PlatformConfig config;
config.serverAddress = "thingsboard.cloud";
config.accessToken = "YOUR_DEVICE_ACCESS_TOKEN";
config.clientID = "esp32-device";
config.mqttPort = 1883;
platform.begin(config);
```

The token is never printed by the driver's debug messages.

### Sending and receiving

- **Telemetry and attributes:** `sendMqttTelemetry()` and `sendMqttAttributes()` accept either `JsonPayload` or a raw JSON `String`.
- **Subscriptions:** call `setMqttCallback()`, connect, then `subscribeMqttAttributes()` and `subscribeMqttRpc()`. Accepted subscriptions are restored automatically; repeated calls are safe.
- **MQTT RPC:** each request arrives on `v1/devices/me/rpc/request/<id>`. Get the id with `PlatformDriver::rpcRequestIdFromTopic(topic)` and answer with `sendMqttRpcResponse(id, payload)`.
- **Loop:** call `platform.loop()` from the sketch's `loop()` so incoming MQTT messages reach the callback. Call `connectMqtt()` whenever `isMqttConnected()` is false.

## Wiring and calibration

- **Voltage:** ESP32 GPIOs are not 5 V tolerant. Ensure every signal connected to the ESP32 stays within its permitted range. Use 3.3 V for the MFRC522 and compatible sensor modules, and common ground. Check module specifications before connecting power or signals.
- **DHT11:** Connect data to a suitable GPIO and use a pull-up resistor to 3.3 V if your module does not already have one. `read()` caches both successes and failures for two seconds, as the sensor cannot be sampled rapidly. Values after a failed read are not valid.
- **YL-69:** Connect the module's analog output (AO), not its digital output (DO), to an ADC pin. Record `dryRaw` in dry conditions and `wetRaw` in wet conditions; either direction is supported. These correspond to 0% and 100% respectively; values are clamped between them. `isDry` is true at or below `dryThresholdPercent`. This is a relative estimate, not a measurement of absolute soil water content. Resistive probes can corrode, particularly when continuously powered.
- **LDR:** Use an LDR in a voltage divider, or an analog light module. Read `rawValue` in representative day and night conditions, then choose `brightnessThreshold` between them. Set `brighterWhenHigher` according to the observed direction. Equality counts as day. Thresholds are raw ADC counts, not lux.
- **ADC:** The defaults assume the usual 12-bit ESP32 Arduino ADC range of 0–4095. The drivers do not change ADC resolution or attenuation, which are global/board-dependent settings. Configure these in your sketch if necessary and calibrate using the resulting readings. On classic ESP32, ADC1 pins (such as GPIO 34 and 35) are preferable when Wi-Fi is used because ADC2 can conflict with Wi-Fi.
- **RFID:** This driver assumes an **MFRC522** reader and reads UIDs only. Wire SS/SDA, SCK, MISO, MOSI and RST according to `RfidConfig`. By default the driver initializes the global SPI bus; set `initializeSpi = false` if your application already initialized it. A successful scan halts the card, so remove and present it again for another scan. UID-based identification alone is not secure authentication.
- **Relay:** Set `activeHigh` to match the relay module; many modules are active-low. `initialOn` defaults to false. The driver sets the GPIO latch before making the pin an output to reduce glitches, but cannot guarantee the relay remains off during reset or boot; use suitable hardware safeguards. The returned `isOn` is the last commanded state, not contact feedback. Use a properly rated driver/module, suitable power supply and isolation; never connect a bare relay coil directly to an ESP32 pin. Mains wiring requires appropriate electrical expertise and safety precautions.
- **LCD:** The driver targets the standard **16-pin HD44780 character module** (16x2 by default; set `columns`/`rows` for 20x4) and wraps Arduino's **LiquidCrystal** library, so the HD44780 protocol comes from the same code the official Arduino examples use. Wire it in 4-bit mode - RS, E and D4-D7 to GPIOs, RW to ground (or set `rwPin`), D0-D3 unconnected - and give V0 the usual 10k potentiometer or divider for contrast. The backlight LED (A/K) can be wired to 3.3 V directly, or switched by setting `backlightPin` (with `backlightActiveHigh = false` for inverted circuits). A parallel bus cannot probe the display, so `begin()` returning Ok means the configuration and pin setup succeeded rather than that a device answered. `print()` soft-wraps onto the next row, newlines move down a row, and writing stops at the last cell of the display - content that does not fit is reported as `WriteError` (the library alone would keep writing into hidden DDRAM). `createChar()` redefines the eight CGRAM glyphs and puts the cursor back afterwards, which the library does not do by itself.
- **WiFi:** `begin()` blocks for up to `connectionTimeoutMs`; long timeouts stall `setup()`. Auto-reconnect is enabled, so brief router drops recover without sketch action, and `read()` shows the current state at any time.
- **Platform/MQTT:** `serverAddress` is the ThingsBoard MQTT host. `accessToken` is the MQTT username and the password argument is null. The PubSubClient buffer is 1024 bytes and the MQTT port is 1883. The driver restores accepted subscriptions after reconnecting.
