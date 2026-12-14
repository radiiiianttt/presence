# Presence

An experimental physical interface for agent-state awareness, developed within Invisible Lab.

**Can you tell when an agent is listening, processing or using a tool from light alone?**

Presence uses 16 blue LEDs. Holding the color constant lets us explore how much people can infer from motion, position and rhythm alone.

![Idle lights one LED. Listening lights all 16 LEDs in steady blue. Thinking moves a four-LED arc around the ring once every 1.5 seconds. Acting pulses once a second.](docs/ring.svg)

*Listening is shown in its steady state. With voice input, the ring responds to pitch and volume in real time.*

## How it works

Codex hooks on a Mac report prompt, tool and turn events. A Python helper tracks the active turn and sends state names over USB to an ESP32-S3, which drives the LEDs. An optional Swift watcher detects microphone activity. The Mac measures pitch and volume locally and sends both values to the ring.

The rotating arc means a turn is open with no tracked tool running. A pulse signals tool use. Neither cue tells you how far along a task is or whether it succeeded.

## Try it

Start with the [parts, wiring and first power-on check](firmware/README.md). The reference build uses an ESP32-S3, a 16-pixel RGB NeoPixel ring and a separate 5 V supply. Check for one blue pixel, then [test all four states](firmware/README.md#test-all-four-states) before connecting Codex.

- **With Codex** · Use the [voice ring](firmware/voice_ring/voice_ring.ino) for tool activity and optional voice feedback, or the [serial ring](firmware/serial_ring/serial_ring.ino) for states alone.
- **Without Codex** · Send state names from Arduino Serial Monitor, or run the [button demo](firmware/button_demo/button_demo.ino) for a simulated ten-second cycle.
- **Without hardware** · Run `python3 -B -m unittest discover -s tests` on macOS to check the event logic.

[Mac and Codex setup](firmware/README.md#connect-codex-on-macos) · [State machine](STATE_MACHINE.md) · [MIT license](LICENSE)

## Verification

- **Compilation** · All 20 builds passed across five sketches, two flash sizes (8 MB and 16 MB) and two serial connections (native USB and UART).
- **Software simulation** · LED, button and voice checks passed. One virtual serial test missed the return to Thinking after a tool call. All 24 follow-up turns showed the expected sequence.
- **Bench testing** · The original prototype responded to live Codex turns, tool calls and changes in voice pitch and volume.
- **Independent physical reproduction** · Pending. No independent build of the documented reference circuit has been verified.

## Research status

**Untested hypothesis.** People can identify the states without learning a legend.

**Next question.** Completion and interruption both return to one idle pixel. Do people interpret that cue as “finished successfully” even after cancellation?
