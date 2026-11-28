#!/usr/bin/python3
"""Keep the built-in Z01R touchscreen mapped to the X11 panel."""

import os
import signal
import subprocess


def exit_on_signal(_signum, _frame):
    raise SystemExit(0)


def main():
    if os.environ.get('XDG_SESSION_TYPE') != 'x11' or not os.environ.get('DISPLAY'):
        return

    mapping = ['xinput', 'map-to-output', 'generic ft5x06 (03)', 'DSI-1']
    signal.signal(signal.SIGTERM, exit_on_signal)
    with subprocess.Popen(['xev', '-root', '-event', 'randr'],
                          stdout=subprocess.PIPE, text=True) as events:
        try:
            subprocess.run(mapping, stdout=subprocess.DEVNULL, check=False)
            for line in events.stdout:
                if line.startswith('RRScreenChangeNotify event,'):
                    # RandR may temporarily disable the panel during a mode change.
                    subprocess.run(mapping, stdout=subprocess.DEVNULL, check=False)
        finally:
            if events.poll() is None:
                events.terminate()

if __name__ == '__main__':
    main()
