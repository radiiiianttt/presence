"""Mirror this project's Codex lifecycle events on one Presence ring."""

from contextlib import contextmanager
import fcntl
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import time

from usb_serial import send_state

PROJECT_DIR = Path(__file__).resolve().parent.parent
# Hooks and the voice watcher must agree on one state file per checkout.
CHECKOUT_ID = hashlib.sha256(str(PROJECT_DIR).encode()).hexdigest()[:16]
RUNTIME_DIR = Path(tempfile.gettempdir()) / f"presence-codex-{CHECKOUT_ID}"
TOOL_EVENTS = {"PreToolUse", "PostToolUse"}
END_EVENTS = {"Stop", "Interrupt"}
EVENTS = TOOL_EVENTS | END_EVENTS | {"UserPromptSubmit"}
ACTING_MIN_SECONDS = 0.5


def retire_turn(snapshot, turn_id):
    snapshot["retired"] = (snapshot["retired"] + [turn_id])[-64:]


def conversation_state(snapshot):
    if snapshot["turn"] is None:
        return "IDLE"
    return "ACTING" if any(snapshot["tools"].values()) else "THINKING"


def update_state(snapshot, event, turn_id, tool_id):
    if turn_id in snapshot["retired"]:
        return None

    active_turn = snapshot["turn"]
    if event in END_EVENTS:
        retire_turn(snapshot, turn_id)
        if active_turn == turn_id:
            snapshot["turn"] = None
            snapshot["tools"] = {}
        return "IDLE" if snapshot["turn"] is None else None

    # A single ring follows the latest submitted turn in this project.
    if active_turn is None or (event == "UserPromptSubmit" and active_turn != turn_id):
        if active_turn is not None:
            retire_turn(snapshot, active_turn)
        snapshot["turn"] = turn_id
        snapshot["tools"] = {}
    if snapshot["turn"] != turn_id:
        return None

    if event == "PreToolUse":
        # Post can reach the lock first when the tool finishes quickly.
        snapshot["tools"].setdefault(tool_id, True)
    elif event == "PostToolUse":
        snapshot["tools"][tool_id] = False

    return conversation_state(snapshot)


@contextmanager
def locked_snapshot(runtime_dir):
    runtime_dir.mkdir(mode=0o700, parents=True, exist_ok=True)
    state_file = runtime_dir / "state.json"
    with (runtime_dir / "lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        try:
            snapshot = json.loads(state_file.read_text())
        except (FileNotFoundError, json.JSONDecodeError):
            snapshot = {"turn": None, "tools": {}, "retired": [], "recent": []}

        yield snapshot
        replacement = state_file.with_suffix(".tmp")
        replacement.write_text(json.dumps(snapshot, indent=2) + "\n")
        replacement.replace(state_file)


def record(snapshot, event, state, outcome):
    entry = {"time": time.time(), "event": event, "state": state, "result": outcome}
    snapshot["recent"] = (snapshot["recent"] + [entry])[-64:]


def display(snapshot, event, state, send):
    outcome = "ignored"
    if state is not None:
        try:
            outcome = send(state)
            if state == "ACTING" and snapshot.get("displayed") != "ACTING":
                snapshot["acting_until"] = time.monotonic() + ACTING_MIN_SECONDS
            if state != "ACTING":
                snapshot["acting_until"] = 0
            snapshot["displayed"] = state
        except OSError as error:
            outcome = type(error).__name__
            if error.errno is not None:
                outcome += f" (errno {error.errno})"
            snapshot["displayed"] = None
            snapshot["acting_until"] = 0
    record(snapshot, event, state, outcome)


def handle(payload, runtime_dir=RUNTIME_DIR, send=send_state):
    if not isinstance(payload, dict):
        return
    event = payload.get("hook_event_name")
    turn_id = payload.get("turn_id")
    tool_id = payload.get("tool_use_id")
    cwd = payload.get("cwd")
    if not isinstance(event, str) or event not in EVENTS:
        return
    if not isinstance(turn_id, str) or not isinstance(cwd, str):
        return
    if event in TOOL_EVENTS and not isinstance(tool_id, str):
        return
    if not Path(cwd).resolve().is_relative_to(PROJECT_DIR):
        return

    with locked_snapshot(runtime_dir) as snapshot:
        state = update_state(snapshot, event, turn_id, tool_id)
        if state is not None and snapshot.get("recording"):
            state = "LISTENING"
        hold = snapshot.get("acting_until", 0) - time.monotonic()
        if event != "PostToolUse" or state != "THINKING" or hold <= 0:
            display(snapshot, event, state, send)
            return
        record(snapshot, event, state, "waiting for visible tool pulse")

    # The background hook can wait without holding the lock or delaying Codex.
    time.sleep(min(hold, ACTING_MIN_SECONDS))
    with locked_snapshot(runtime_dir) as snapshot:
        if (snapshot["turn"] == turn_id and not snapshot.get("recording")
                and conversation_state(snapshot) == "THINKING"
                and snapshot.get("displayed") == "ACTING"
                and snapshot.get("acting_until", 0) <= time.monotonic()):
            display(snapshot, event, "THINKING", send)


def update_recording(recording, runtime_dir=RUNTIME_DIR, send=send_state):
    with locked_snapshot(runtime_dir) as snapshot:
        if snapshot.get("recording", False) == recording:
            return
        snapshot["recording"] = recording
        if recording:
            display(snapshot, "RecordingStart", "LISTENING", send)
        else:
            display(snapshot, "RecordingStop", conversation_state(snapshot), send)


if __name__ == "__main__":
    try:
        if sys.argv[1:] == ["--recording", "start"]:
            update_recording(True)
        elif sys.argv[1:] == ["--recording", "stop"]:
            update_recording(False)
        elif len(sys.argv) == 1:
            handle(json.load(sys.stdin))
    except (OSError, ValueError):
        # Presence is an indicator. Its availability must never affect Codex.
        pass
