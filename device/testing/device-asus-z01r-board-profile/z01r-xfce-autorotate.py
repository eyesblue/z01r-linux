#!/usr/bin/python3
"""Rotate the Z01R X11 panel using the system sensor proxy.

Off by default. `z01r-autorotate on` enables it for the current user by
creating ~/.config/z01r/autorotate; without that file this exits at once.
"""

import os
import re
import signal
import subprocess

ROTATIONS = {
    "normal": "normal",
    "left-up": "left",
    "right-up": "right",
    "bottom-up": "inverted",
}
ORIENTATION = re.compile(r"(?:orientation changed: |orientation: )([a-z-]+)")


def exit_on_signal(_signum, _frame):
    raise SystemExit(0)


def enabled():
    config = os.environ.get("XDG_CONFIG_HOME") or os.path.expanduser("~/.config")
    return os.path.exists(os.path.join(config, "z01r", "autorotate"))


def main():
    if os.environ.get("XDG_SESSION_TYPE") != "x11" or not os.environ.get("DISPLAY"):
        return
    if not enabled():
        return

    signal.signal(signal.SIGTERM, exit_on_signal)
    signal.signal(signal.SIGHUP, exit_on_signal)
    with subprocess.Popen(
        ["monitor-sensor", "--accel"],
        env={**os.environ, "LC_ALL": "C"},
        stdout=subprocess.PIPE,
        text=True,
    ) as monitor:
        try:
            for line in monitor.stdout:
                match = ORIENTATION.search(line)
                rotation = ROTATIONS.get(match[1]) if match else None
                if rotation:
                    subprocess.run(
                        ["xrandr", "--output", "DSI-1", "--rotate", rotation],
                        check=False,
                    )
        finally:
            if monitor.poll() is None:
                monitor.terminate()


if __name__ == "__main__":
    main()
