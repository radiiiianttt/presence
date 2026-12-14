# Build and run Presence

Start with one blue pixel, then test all 16 LEDs before connecting Codex. For a standalone demo, you can [download the project source](https://github.com/radiiiianttt/presence/archive/refs/heads/main.zip) and unzip it. For Codex, clone the project and run all Terminal commands from its root.

```sh
git clone https://github.com/radiiiianttt/presence.git
cd presence
```

## Parts for a reference build

This circuit matches the firmware's GPIO assignments. The prototype's exact power wiring was not recorded. Check the labels and ratings on your parts.

| Part | Specification |
| --- | --- |
| Board and cable | [ESP32-S3-DevKitC-1-N16R8](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html) and a USB **data** cable. Other ESP32-S3 boards need free GPIO 5 and, for the button, GPIO 4. |
| Ring | [16 RGB NeoPixels](https://www.adafruit.com/product/1463), 5 V, GRB, 800 kHz. RGBW rings use a different data format. |
| Ring power | Regulated 5 V, 2 A supply with accessible +5 V and GND terminals. The [full-white estimate](https://learn.adafruit.com/adafruit-neopixel-uberguide/powering-neopixels) is 16 × 60 mA = 0.96 A. |
| Data and power conditioning | SN74AHCT125N (14-pin DIP), one 330 Ω resistor, one 10 kΩ resistor, one 0.1 µF ceramic capacitor and one 1000 µF electrolytic capacitor rated at least 6.3 V. |
| Connections | Breadboard or equivalent, short jumper wires and soldered leads on the ring. Use a normally open momentary switch for the button demo only. |

## Wiring and first power-on

**Disconnect both supplies before wiring.** Power the ESP32-S3 by USB. Keep external +5 V separate from USB power. Never connect it to the ESP32 board or a GPIO. Share ground. Use the board's GPIO labels and the [TI buffer pinout, top view](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf). With the notch at the top, pin 1 is at the upper left.

| From | To |
| --- | --- |
| External GND | Ring GND, ESP32-S3 GND and buffer pins **1, 5, 7, 9, 12**. Pin 1 enables the first channel. |
| External +5 V | Ring +5 V and buffer pins **4, 10, 13, 14**. Pins 4, 10 and 13 disable unused channels. |
| ESP32-S3 GPIO 5 | Buffer input **2**. Also connect a 10 kΩ resistor from pin 2 to GND to hold the input low during reset. |
| Buffer output **3** | Through 330 Ω to ring **DIN**. Place the resistor close to DIN. Leave ring **DOUT** and buffer outputs **6, 8, 11** open. |
| 0.1 µF capacitor | Across buffer pins **14** and **7**, close to the chip. |
| 1000 µF capacitor | Across the ring supply near the ring. Connect **+** to +5 V and the striped **−** lead to GND. |
| Optional switch | GPIO 4 to GND through the switch. Use contacts that connect only when pressed. The sketch enables the [internal pull-up](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/gpio.html). |

Check capacitor polarity, the common ground and the data direction. Follow [Adafruit's power sequence](https://learn.adafruit.com/adafruit-neopixel-uberguide/best-practices). Turn on the ring and buffer supply first, then plug in USB. Disconnect USB first when powering down. Power down before changing any connections.

## Set up Arduino IDE

1. In [Arduino IDE 2](https://www.arduino.cc/en/software/), use Boards Manager to install **esp32 by Espressif Systems 3.3.11**. If it is missing, add `https://espressif.github.io/arduino-esp32/package_esp32_index.json` under **Settings → Additional Boards Manager URLs** ([installation guide](https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html)). Install **Adafruit NeoPixel 1.15.5** in Library Manager.
2. Select **ESP32S3 Dev Module** (`esp32:esp32:esp32s3`). For the [N16R8 module](https://www.espressif.com/sites/default/files/documentation/esp32-s3-wroom-1_wroom-1u_datasheet_en.pdf), use **Flash Size → 16MB**, **Flash Mode → QIO 80MHz**, **PSRAM → OPI PSRAM** and **Partition Scheme → 16M Flash (3MB APP/9.9MB FATFS)**. Match these settings to your module if it differs.
3. Match these **Tools** settings to the USB connector on your board.

| Connector | USB Mode | USB CDC On Boot | Upload Mode |
| --- | --- | --- | --- |
| Native **USB** (recommended) | Hardware CDC and JTAG | Enabled | UART0 / Hardware CDC |
| **UART** via USB-to-serial bridge | Hardware CDC and JTAG | Disabled | UART0 / Hardware CDC |

## Check the first pixel

1. Open [blue_led.ino](diagnostics/blue_led/blue_led.ino) in its original folder. Click **Verify**.
2. For the [first native USB upload](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/cdc_dfu_flash.html), hold **BOOT**, press and release **RESET**, then release **BOOT**. Choose the port that appears under **Tools → Port**. With the UART connector, select its port directly.
3. Click **Upload**. Each upload replaces the current sketch. After the first native USB upload, tap **RESET** and reselect the running board's port if it changed.
4. Look for **one dim blue LED on the external ring**. If it stays dark, power down and check DIN, common ground, buffer pins 1–3 and ring power. If the color differs, check the ring's RGB channel order.

## Test all four states

Upload [serial_ring.ino](serial_ring/serial_ring.ino) for the patterns in the README or [voice_ring.ino](voice_ring/voice_ring.ino) for voice feedback. Open Arduino Serial Monitor at **115200 baud** with **Newline**. Send each line separately, waiting a few seconds between commands. You may miss the initial `READY IDLE` if the monitor opens after boot.

| Send | Expected reply | What to look for |
| --- | --- | --- |
| `CAPS` | `ERR INVALID_STATE` on serial, `OK VOICE 1` on voice | Identifies the sketch. The display stays unchanged. |
| `LISTENING` | `OK LISTENING` | All 16 LEDs steady blue. Voice firmware is dimmer until it receives samples. |
| `THINKING` | `OK THINKING` | Four LEDs travel around the ring in 1.5 seconds. |
| `ACTING` | `OK ACTING` | All 16 LEDs pulse once a second. |
| `IDLE` | `OK IDLE` | One steady blue LED. |

If replies are missing, check the port, connector settings and line ending. A reply confirms the serial link. Verify the LEDs by eye too. On voice firmware, a single `VOICE 80 50` line during Listening changes the light for only 250 ms and gets no reply. The Mac preview below sends a continuous sweep.

### Button demo

Upload [button_check.ino](diagnostics/button_check/button_check.ino) to check for `BUTTON PRESSED` at 115200 baud. Then upload [button_demo.ino](button_demo/button_demo.ino). Press for about 100 ms and release. Expect roughly 3 seconds of Listening, 4 of Thinking, 3 of Acting, then Idle. Holding the switch shortens the visible Listening phase. This demo needs only power after upload. Reinstall a serial sketch before connecting Codex.

## Connect Codex on macOS

Upload either serial sketch and close Serial Monitor and other serial clients. You'll need a current [Codex CLI](https://developers.openai.com/codex/cli/) with hooks and Python 3.9 or later. The hooks use Apple's system Python. Install the Command Line Tools with `xcode-select --install` if needed. The Python helper uses only the standard library.

In Arduino IDE, find the running board under **Tools → Port**. Replace `YOUR_SERIAL_PORT` below with the full port path, including the leading slash. Omit the board name. This preview uses synthetic samples and never opens the microphone.

```sh
port='YOUR_SERIAL_PORT'
PRESENCE_PORT="$port" python3 -B presence_codex/check_ring.py
```

Look for Idle → Listening → Thinking → Acting → Idle. Voice firmware adds a moving band during Listening. The serial sketch reports that it skipped voice samples. If the board [resets whenever the port opens](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/advanced-topics/boot-mode-selection.html), try native USB with the matching settings above.

After the preview passes, run the installer in the **same Terminal session** to reuse `$port`.

```sh
python3 -B presence_codex/setup_hooks.py "$port"
```

The [installer](../presence_codex/setup_hooks.py) writes two ignored files, `.codex/hooks.json` and `presence_codex/port.local`. It stops if existing hooks differ. Rerun it with the new port if it changes. An explicit `PRESENCE_PORT` overrides the saved port.

Run `codex` from the repository root. Review the project and the five commands in [`/hooks`](https://learn.chatgpt.com/docs/hooks) before trusting them. Each should point to this checkout's `presence_codex/presence_hook.py`. Start a new session here and ask Codex to list the files using a shell command. Look for rotation during the turn, a pulse during tool use and one LED at the end. Disable the hooks in `/hooks` to stop mirroring events.

## Optional voice feedback

Use the voice sketch, macOS with Core Audio process APIs, Swift 6 via Xcode, and the desktop app with bundle ID `com.openai.codex`. The development setup used macOS 15.8.1 and Swift 6.2.4.

From the repository root, verify synthetic tones without using the microphone.

```sh
./presence_codex/run_voice_reactive.sh --self-test
```

Expect successful checks at 24 kHz and 48 kHz. Open the desktop app **before** starting the watcher. The watcher exits if the app is closed.

```sh
./presence_codex/run_voice_reactive.sh
```

Wait for `Watching Codex microphone activity`. Start dictation with the app in front, grant microphone permission if prompted and vary your pitch and volume. Pitch moves a brighter band and volume changes brightness. End dictation and check that the previous activity resumes or the ring returns to Idle. Stop the watcher with **Control-C**.

**Scope and data.** Turn hooks are limited to this checkout. The watcher can activate during dictation in **any conversation** in the desktop app. The meter opens a separate microphone input only after the board confirms voice support. It computes pitch and level locally and sends two numbers per sample over USB. Presence saves no audio or prompt text. The helper keeps turn and tool IDs and a short event log in a temporary directory.

If Listening appears but the band stays still, check `CAPS`, microphone permission and the watcher's Terminal output. Listening can appear even when pitch measurement fails. See the [state machine](../STATE_MACHINE.md) for timeouts and recovery.
