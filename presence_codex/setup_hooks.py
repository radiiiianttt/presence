"""Configure this checkout's Codex hooks and the shared macOS serial port."""

import argparse
import json
from pathlib import Path
import re
import shlex


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Your ESP32's /dev/cu.* port from Arduino IDE")
    args = parser.parse_args()
    if not re.fullmatch(r"/dev/cu\.[\w.-]+", args.port):
        parser.error("Expected a macOS serial port such as /dev/cu.usbmodem1234")

    here = Path(__file__).resolve().parent
    config = json.loads((here / "hooks.example.json").read_text())
    for groups in config["hooks"].values():
        for group in groups:
            for handler in group["hooks"]:
                # Hooks can run in a subdirectory. Resolve the script once at setup.
                cmd = shlex.split(handler["command"])
                cmd[-1] = str(here.parent / cmd[-1])
                handler["command"] = shlex.join(cmd)

    target = here.parent / ".codex" / "hooks.json"
    target.parent.mkdir(exist_ok=True)
    if target.exists():
        if json.loads(target.read_text()) != config:
            parser.error(f"Existing hooks differ. Review {target} before merging.")
    else:
        with target.open("x") as output:
            output.write(json.dumps(config, indent=2) + "\n")

    (here / "port.local").write_text(args.port + "\n")
    print(f"Presence configured in {target}. Review the five hooks in Codex.")
    if not Path(args.port).exists():
        print("Port saved. The board is currently offline.")


if __name__ == "__main__":
    main()
