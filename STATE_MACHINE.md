# What the ring shows

The [Mac controller](presence_codex/presence_hook.py) tracks a turn, its tool calls and a separate recording flag. The [ESP32](firmware/voice_ring/voice_ring.ino) displays the most recent valid command. The [button demo](firmware/button_demo/button_demo.ino) uses its own timers.

## Codex events

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Thinking: Prompt submitted
    Idle --> Acting: Tool starts before prompt event
    Thinking --> Acting: First tool starts
    Acting --> Thinking: Last tool finishes or new turn replaces it
    Thinking --> Idle: Stop or interrupt
    Acting --> Idle: Stop or interrupt
```

The diagram shows the underlying turn. Listening can temporarily cover any of these states.

| Priority | Condition | Command | Light |
| --- | --- | --- | --- |
| 1 | Voice watcher reports recording | `LISTENING` | Whole ring, optionally responsive to voice |
| 2 | No active turn | `IDLE` | One steady pixel |
| 3 | At least one active tool in the turn | `ACTING` | Whole ring pulses once per second |
| 4 | Active turn, no active tools | `THINKING` | Four pixels rotate once every 1.5 seconds |

- **Turn ownership.** A new `UserPromptSubmit` replaces the previous turn and clears its tool set. A tool event can establish a turn if none is active. The controller ignores events for the last 64 retired turns.
- **Overlapping tools.** `PreToolUse` opens a tool ID and `PostToolUse` closes it. A close that arrives first prevents a delayed start for that ID from reviving it. Finishing one of two active tools leaves the ring pulsing.
- **Short calls.** The controller tries to show Acting for 500 ms before returning to Thinking. It checks the current turn, tools and recording flag again after waiting. A stop or interrupt can cut the pulse short.
- **End of turn.** `Stop` and `Interrupt` retire the matching turn and clear its tools. Idle makes no distinction between success, failure and cancellation.

## Voice override

The optional [watcher](presence_codex/watch_voice.swift) polls the desktop app every 200 ms. It starts tracking microphone input while the app is in front and tolerates gaps of about 600 ms. Recording triggers Listening even if the pitch meter cannot start. Turn events continue to update the underlying state. When recording ends, the controller recomputes the display from the current turn and tools.

On the voice firmware, a louder signal brightens the ring and pitch moves a brighter band along three quarters of its circumference. With no fresh sample for 250 ms, the ring returns to its listening baseline. This timeout leaves the state unchanged.

## Serial behavior and recovery

Both serial sketches boot into Idle and print `READY IDLE`. Send one uppercase command per line at 115200 baud.

| Input | Behavior |
| --- | --- |
| `IDLE`, `LISTENING`, `THINKING`, `ACTING` | Any state can switch directly to any other. The board acknowledges repeat commands without restarting the pattern. Reply is `OK` followed by the state. |
| `CAPS` | Voice firmware replies `OK VOICE 1`. State-only firmware replies `ERR INVALID_STATE`. |
| `VOICE 80 50` | Level and pitch are integers from 0 to 100. Pitch 0 means unvoiced. Only the voice sketch uses samples, and only during Listening. Valid samples receive no reply. |

Rejected commands leave the state unchanged. A USB failure does not stop Codex. The ring can retain its last state if the host disappears or a hook is missed. Reconnect and send `IDLE` or reset the board to clear the display.

## Standalone button demo

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Listening: Button low for 30 ms
    Listening --> Thinking: 3 s
    Thinking --> Acting: 4 s
    Acting --> Idle: 3 s
```

The demo samples the button only in Idle. It starts the Listening timer after debounce and waits for release before rendering, so holding the button can shorten or skip the visible listening phase. Presses during the cycle cannot cancel it. A button still held when Idle returns can start another cycle. Listening here is simulated. Neither serial sketch reads the button.
