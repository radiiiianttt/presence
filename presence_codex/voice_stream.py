"""Send the level meter's numeric output to Presence while the watcher pipe is open."""

import fcntl
import os
from pathlib import Path
import select
import selectors
import subprocess
import sys
import termios

from presence_hook import RUNTIME_DIR
from usb_serial import PORT, configure, read_reply


def write_line(port, data):
    if os.write(port, data) != len(data):
        raise OSError("Short Presence serial write")


def stream(meter_path, device=PORT, watcher=sys.stdin, runtime_dir=RUNTIME_DIR):
    with (runtime_dir / "lock").open("a") as lock:
        port = os.open(device, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            fcntl.flock(lock, fcntl.LOCK_EX)
            try:
                configure(port)
                termios.tcflush(port, termios.TCIFLUSH)
                write_line(port, b"CAPS\n")
                if read_reply(port, timeout=0.25) != "OK VOICE 1":
                    return
            finally:
                fcntl.flock(lock, fcntl.LOCK_UN)

            # A recording can end while we're waiting for the board to reply.
            if select.select([watcher], [], [], 0)[0]:
                return
            # The firmware handshake must pass before the meter can open the microphone.
            with subprocess.Popen([str(meter_path)], stdout=subprocess.PIPE) as meter:
                try:
                    forward_samples(port, lock, watcher, meter.stdout)
                finally:
                    if meter.poll() is None:
                        meter.terminate()
                        try:
                            meter.wait(timeout=1)
                        except subprocess.TimeoutExpired:
                            meter.kill()
        finally:
            os.close(port)


def forward_samples(port, lock, watcher, samples):
    pending = b""
    reported_pitch = False
    with selectors.DefaultSelector() as ready:
        ready.register(watcher, selectors.EVENT_READ)
        ready.register(samples, selectors.EVENT_READ)
        while True:
            readable = [key.fileobj for key, _ in ready.select()]
            if watcher in readable:
                return
            chunk = os.read(samples.fileno(), 4096)
            if not chunk:
                return
            lines = (pending + chunk).split(b"\n")
            pending = lines.pop()
            if not lines:
                continue
            values = lines[-1].split()
            if len(values) != 2 or not all(value.isdigit() and len(value) <= 3 for value in values):
                continue
            level, pitch = map(int, values)
            if level > 100 or pitch > 100:
                continue
            fcntl.flock(lock, fcntl.LOCK_EX)
            try:
                write_line(port, f"VOICE {level} {pitch}\n".encode("ascii"))
            finally:
                fcntl.flock(lock, fcntl.LOCK_UN)
            if pitch and not reported_pitch:
                print("Sent live pitch and level to Presence.", file=sys.stderr, flush=True)
                reported_pitch = True


if __name__ == "__main__" and len(sys.argv) == 2:
    try:
        stream(Path(sys.argv[1]))
    except (OSError, termios.error):
        # A disconnected or incompatible board leaves the steady listening light.
        pass
