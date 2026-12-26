# Wokwi examples

Each folder is a PlatformIO project containing an ESP32 sketch, a circuit diagram, `wokwi.toml`, a Wokwi.com `libraries.txt`, and copies of the required driver files. These are local project files, not published Wokwi links. If a driver in the repository root changes, update its copies in the example folders too.

## Run an example in VS Code

1. Install the **PlatformIO IDE** and **Wokwi for VS Code** extensions. Run **Wokwi: Request a new License** from the command palette if needed.
2. Open the desired example folder in VS Code, such as `examples/wokwi/ldr`.
3. Run **PlatformIO: Build** from the command palette (or click the PlatformIO build checkmark). Alternatively, from a terminal in that folder, run `pio run`. PlatformIO uses `platformio.ini` to resolve dependencies; the DHT and RFID examples may need an internet connection on their first build. `libraries.txt` is for Wokwi.com, not local builds.
4. Once the build succeeds, run **Wokwi: Start Simulator**. Wokwi loads `.pio/build/esp32dev/firmware.bin` as configured in `wokwi.toml`. Rebuild after changing code.

If you open the repository root instead of an example folder, run **Wokwi: Select Config File** and select that example's `wokwi.toml`. Build the corresponding PlatformIO project, for example with `pio run -d examples/wokwi/ldr`. The `.pio/` directory is generated locally and is not included. If `pio` is not on your terminal's PATH, use the PlatformIO build command in VS Code.

## Run an example on Wokwi.com

1. Open the [Arduino ESP32 template](https://wokwi.com/projects/new/esp32).
2. Replace the contents of Wokwi's `sketch.ino` with the `.ino` file from the desired example folder. Replace `diagram.json` with the corresponding example file.
3. In the Wokwi code editor, create files for `DriverCommon.h` and the driver `.h` and `.cpp` from the chosen example folder, and paste in their contents. Keep the names exactly as shown.
4. Create or update `libraries.txt` using the file in the example folder. The library manager can also add the listed libraries. SPI is already included with the ESP32 core.
5. Start the simulation and watch the Serial Monitor at 115200 baud. Click the simulated component to interact with it where applicable.

| Folder | Driver files included alongside `DriverCommon.h` | What to try |
| --- | --- | --- |
| `dht11` | `Dht11Driver.h`, `Dht11Driver.cpp` | Click the DHT sensor and change temperature and humidity. |
| `soil-moisture` | `SoilMoistureDriver.h`, `SoilMoistureDriver.cpp` | Turn the potentiometer and watch the moisture percentage and dry status. |
| `ldr` | `LdrDriver.h`, `LdrDriver.cpp` | Click the light sensor and move the light-level slider between dark and bright. |
| `rfid` | `RfidDriver.h`, `RfidDriver.cpp` | Click the reader, choose a card and press Tap; its UID appears in Serial. |
| `relay` | `RelayDriver.h`, `RelayDriver.cpp` | Watch the relay and Serial output alternate every two seconds. |
| `lcd16x2` | `LcdDriver.h`, `LcdDriver.cpp` | Watch the uptime counter grow on the display and the heart glyph appear at startup. |

The examples enable driver debug output as well as printing their own readings. Set `config.debug = false` if you prefer less output.

## Simulation limitations and hardware notes

- **DHT11:** Wokwi provides a DHT22 model, not a DHT11 model. The example sets `useDht22Protocol = true` so the same driver interface can read the simulated sensor; this does **not** validate DHT11 timing or data decoding. For a real DHT11, leave this setting `false`, its default. Wokwi notes that some DHT libraries may not work reliably with its ESP32 simulation; this example uses the project's Adafruit DHT dependency.
- **YL-69:** The potentiometer substitutes for the analog voltage, not the sensor's physical behavior. High raw readings are configured as dry, and low readings as wet. Calibrate `dryRaw` and `wetRaw` on the actual probe before using it.
- **LDR:** Wokwi's module produces lower analog values in brighter light, so `brighterWhenHigher` is `false`. The threshold is an example ADC value, not a calibrated lux measurement.
- **RFID:** This example uses the MFRC522 model. Use Tap or toggle Hold off before presenting the same card again. UIDs are identifiers, not secure authentication.
- **Relay:** The diagram uses the default simulated relay module, and the sketch treats LOW as on. No external load is attached. The output struct reports the command, not measured contact state. Wokwi's relay documentation has conflicting polarity descriptions; if your simulator version shows the opposite physical state, change `activeHigh` and verify the module's NO/NC behavior. For a real relay module, verify its input polarity and electrical requirements independently; see the root README for safety notes.
- **LCD:** The diagram uses Wokwi's LCD1602 model in parallel mode, wired like a real 16-pin module with a potentiometer on the contrast pin (V0) and RW tied to ground. The driver wraps the standard LiquidCrystal library, which the build resolves through `lib_deps` (PlatformIO) or `libraries.txt` (Wokwi.com). If the display stays blank while setup reports OK, turn the potentiometer.

Simulation does not replace testing on actual hardware, including verifying voltages, wiring, pin availability, sensor calibration and relay behavior.
