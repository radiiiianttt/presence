"""USB serial transport for the Presence ring."""

import os
from pathlib import Path
import select
import termios
import time
import tty


def configured_port():
    """Use the same board for hook events and the optional voice watcher."""
    if os.environ.get("PRESENCE_PORT"):
        return os.environ["PRESENCE_PORT"]
    try:
        return Path(__file__).with_name("port.local").read_text().strip()
    except OSError:
        # An unconfigured hook should stay quiet and never guess a USB device.
        return ""


PORT = configured_port()
BAUD_RATE = termios.B115200
STATES = ("IDLE", "LISTENING", "THINKING", "ACTING")


def read_reply(port, timeout):
    deadline = time.monotonic() + timeout
    reply = bytearray()
    while time.monotonic() < deadline:
        ready, _, _ = select.select([port], [], [], max(0, deadline - time.monotonic()))
        if not ready:
            break
        chunk = os.read(port, 1)
        if not chunk:
            raise ConnectionError("USB serial disconnected")
        if chunk == b"\n":
            return bytes(reply).strip().decode("ascii", errors="replace")
        reply.extend(chunk)
    raise TimeoutError(f"No complete serial reply. Bytes received: {bytes(reply)!r}")


def configure(port):
    tty.setraw(port)
    settings = termios.tcgetattr(port)
    settings[2] |= termios.CLOCAL | termios.CREAD
    settings[2] &= ~getattr(termios, "CRTSCTS", 0)
    settings[4] = settings[5] = BAUD_RATE
    termios.tcsetattr(port, termios.TCSANOW, settings)


def send_state(state, device=PORT):
    if state not in STATES:
        raise ValueError(f"Unknown Presence state: {state}")

    port = os.open(device, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    try:
        configure(port)
        termios.tcflush(port, termios.TCIFLUSH)
        message = (state + "\n").encode("ascii")
        if os.write(port, message) != len(message):
            raise OSError("Short Presence serial write")

        reply = read_reply(port, timeout=0.25)
        if reply != f"OK {state}":
            raise OSError(f"Unexpected Presence serial reply: {reply!r}")
        return reply
    except termios.error as error:
        raise OSError(*error.args) from error
    finally:
        os.close(port)
