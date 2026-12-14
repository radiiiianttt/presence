# Build and run Presence

Use a USB data cable to connect the board. You can test all four patterns in Arduino Serial Monitor before setting up Codex.

## Parts and wiring

The firmware expects an **ESP32-S3** with GPIO 5 available and a **16-pixel RGB NeoPixel-compatible ring** (GRB, 800 kHz). The button demo also needs GPIO 4 and a normally open momentary switch. Pin numbers refer to GPIO labels.

This **reference circuit for a 5 V ring** uses the signal pins defined in the firmware. The prototype's exact power wiring was not recorded. Check the labels and ratings on your parts.

Use USB for the ESP32-S3 and a regulated 5 V supply for the ring and level shifter. A 2 A supply gives headroom over the 0.96 A estimate for 16 pixels at full white. Keep the two positive supplies separate and share ground. Disconnect both power sources before wiring.

| From | To |
| --- | --- |
| ESP32-S3 GPIO 5 | 3.3 V input of a 5 V logic buffer, e.g. SN74AHCT125 pin 2 |
| Buffer output, pin 3 | 330 Ω resistor near the ring, then ring **DIN**. Leave **DOUT** open. |
| External +5 V | Ring +5 V and buffer VCC (pin 14) |
| External ground | Ring GND, ESP32-S3 GND, buffer GND (pin 7) and active-low enable (pin 1) |
| ESP32-S3 GPIO 4 | Optional switch to GND. The sketch enables the [internal pull-up](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/gpio.html). |

For the **14-pin SN74AHCT125**, connect unused enables (4, 10, 13) to +5 V and unused inputs (5, 9, 12) to ground. Leave unused outputs open. Place a 0.1 µF ceramic capacitor across pins 14 and 7. Add a 1000 µF capacitor rated at least 6.3 V across the ring supply, with its negative lead at GND. Never feed 5 V into a GPIO.

See [Adafruit's wiring guidance](https://learn.adafruit.com/adafruit-neopixel-uberguide/best-practices), [power estimates](https://learn.adafruit.com/adafruit-neopixel-uberguide/powering-neopixels) and the [TI buffer pinout, table 4-1](https://www.ti.com/lit/ds/symlink/sn74ahct125.pdf).

## Upload one sketch

1. In Arduino IDE, install **esp32 by Espressif Systems 3.3.11** in Boards Manager and **Adafruit NeoPixel 1.15.5** in Library Manager. These are the versions used for the build checks.
2. Select the board and port. The build target here is **ESP32S3 Dev Module** (`esp32:esp32:esp32s3`). Choose flash and PSRAM settings for your module.
3. For native USB serial, choose **USB Mode → Hardware CDC and JTAG** and **USB CDC On Boot → Enabled**. For a separate USB-to-UART bridge on UART0, disable CDC on boot. See [Espressif's USB guide](https://docs.espressif.com/projects/arduino-esp32/en/latest/tutorials/cdc_dfu_flash.html).
4. Open one sketch below in its matching folder, verify, then upload. Each upload replaces the current sketch.

| Sketch | First check |
| --- | --- |
| [Voice ring](voice_ring/voice_ring.ino) | Open Serial Monitor at **115200 baud** with **Newline**. Send `CAPS` and expect `OK VOICE 1`. |
| [Serial ring](serial_ring/serial_ring.ino) | Send `THINKING` at the same settings. Expect `OK THINKING` and a rotating arc. Send `IDLE` to reset the pattern. Both serial sketches accept these commands. |
| [Button demo](button_demo/button_demo.ino) | Tap and release. Look for a steady ring, rotating arc, pulse and return to one lit pixel. No Mac software is required after upload. |

If needed, isolate the hardware with [the single-pixel check](diagnostics/blue_led/blue_led.ino) or [the button check](diagnostics/button_check/button_check.ino). The latter prints `BUTTON PRESSED` at 115200 baud. Upload your chosen sketch again afterward.

## Connect Codex on macOS

Use either serial sketch. Close Serial Monitor so only one process controls the port. Run commands from the repository root. The helper uses the Python 3.9+ standard library and expects `/usr/bin/python3` on macOS.

1. Find the ESP32 port in Arduino IDE or with `ls /dev/cu.*`. Substitute it for the example below.
2. Preview the ring. This check uses synthetic samples on voice firmware and never opens the microphone.
3. Install the hooks for this checkout if the test succeeds.

```sh
PRESENCE_PORT=/dev/cu.REPLACE_ME /usr/bin/python3 -B presence_codex/check_ring.py
/usr/bin/python3 -B presence_codex/setup_hooks.py /dev/cu.REPLACE_ME
```

The [installer](../presence_codex/setup_hooks.py) writes two ignored files, `.codex/hooks.json` and `presence_codex/port.local`. It stops if existing hooks differ. Rerun it to change ports. An explicit `PRESENCE_PORT` overrides the saved port.

Open the repository root in the Codex CLI. Use [`/hooks`](https://learn.chatgpt.com/docs/hooks) to review the five commands pointing to this checkout's `presence_codex/presence_hook.py`. Trust them only after reviewing the code. Start a new session here and ask Codex to list the files. The ring should rotate, pulse briefly and return to idle. Disable the hooks in `/hooks` to stop mirroring events.

## Optional voice feedback

Use the voice sketch, macOS with Core Audio process APIs, Swift 6 via Xcode, and the Codex desktop app with bundle ID `com.openai.codex`. The development setup used macOS 15.8.1 and Swift 6.2.4.

```sh
./presence_codex/run_voice_reactive.sh --self-test
./presence_codex/run_voice_reactive.sh
```

Run the first command to check synthetic tones without using the microphone. Run the second only when you want to start the watcher. Start dictation in the desktop app, grant microphone permission if prompted, and vary your pitch. Stop the watcher with **Control-C**.

**Scope and data.** Turn hooks are limited to this checkout. The watcher can activate during dictation in **any conversation** in the desktop app. The meter opens a separate microphone input only after the board confirms voice support. It computes pitch and level locally and sends two numbers per sample over USB. Presence saves no audio or prompt text. The helper keeps turn and tool IDs and a short event log in a temporary directory.

If Listening appears but the band stays still, check `CAPS`, microphone permission and the watcher's Terminal output. Listening can appear even when pitch measurement fails. See the [state machine](../STATE_MACHINE.md) for timeouts and recovery.
