"""Preview the saved board's states without running Codex or opening a microphone."""

import os
import sys
import termios
import time

from usb_serial import PORT, configure, read_reply, send_state


def preview_voice():
    port = os.open(PORT, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        configure(port)
        termios.tcflush(port, termios.TCIFLUSH)
        os.write(port, b"CAPS\n")
        reply = read_reply(port, timeout=0.5)
        if reply == "ERR INVALID_STATE":
            print("State-only firmware. Skipping voice samples.")
            return
        if reply != "OK VOICE 1":
            raise OSError(f"Unexpected capability response: {reply!r}")
        print("Voice supported. Sending synthetic samples.", flush=True)
        for pitch in range(1, 101, 4):
            os.write(port, f"VOICE 80 {pitch}\n".encode("ascii"))
            time.sleep(0.05)
    finally:
        os.close(port)


def check():
    if not PORT:
        sys.exit("Choose the board's serial port with setup_hooks.py first.")
    print(f"Checking {PORT}", flush=True)
    print(send_state("IDLE"), flush=True)
    try:
        for state in ("LISTENING", "THINKING", "ACTING"):
            print(send_state(state), flush=True)
            time.sleep(1.5)
            if state == "LISTENING":
                preview_voice()
    finally:
        print(send_state("IDLE"), flush=True)


if __name__ == "__main__":
    try:
        check()
    except (OSError, termios.error) as error:
        sys.exit(f"Ring check failed: {error}. Check the port, Serial Monitor and firmware.")
