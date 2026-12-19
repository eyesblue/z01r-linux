#!/usr/bin/python3
"""Z01R display: power toggle, USB/BT input wake, four-second poweroff."""
import atexit
import fcntl
import glob
import os
import pwd
import re
import select
import signal
import struct
import subprocess
import sys
import time
import threading
from pathlib import Path

EVENT = struct.Struct('@llHHi')
KEY_POWER = 116
EV_KEY = 1
EV_SYN = 0
SYN_DROPPED = 3
SYN_REPORT = 0
EVIOCGRAB = 0x40044590
EVIOCSCLOCKID = 0x400445a0
BACKLIGHT = '/sys/class/backlight/backlight/brightness'
BACKLIGHT_POWER = Path('/sys/class/backlight/backlight/bl_power')
FB_BLANK = Path('/sys/class/graphics/fb0/blank')
FB_BLANK_NORMAL = 1
FB_BLANK_POWERDOWN = 4
REBLANK_SECONDS = 2
HOLD_SECONDS = 4


def find_device():
    for path in glob.glob('/sys/class/input/event*/device/name'):
        try:
            with open(path) as f:
                if f.read().strip() == 'pm8941_pwrkey':
                    return '/dev/input/' + path.split('/')[-3]
        except OSError:
            continue
    return None


def is_pressed(fd):
    keys = bytearray(96)
    fcntl.ioctl(fd, 0x80000000 | (len(keys) << 16) | (ord('E') << 8) | 0x18, keys, True)
    return bool(keys[KEY_POWER // 8] & (1 << (KEY_POWER % 8)))


def read_brightness():
    with open(BACKLIGHT) as f:
        return int(f.read().strip())


def set_brightness(value):
    with open(BACKLIGHT, 'w') as f:
        f.write(str(value))


def shutting_down():
    try:
        state = subprocess.run(['/usr/bin/systemctl', 'is-system-running'],
                               capture_output=True, text=True, timeout=5).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        return False
    return state == 'stopping'


def keyboard(action):
    # Display handoff already ran at boot. Only operate on the keyboard service.
    if Path('/run/systemd/system').is_dir():
        command = ['/usr/bin/systemctl', action, 'buffyboard.service']
    else:
        command = ['/sbin/rc-service', '--nodeps', 'buffyboard', action]
    subprocess.run(command, check=True, timeout=15)


def open_vt(path, flags):
    # Getty may hang up the VT as it starts. Keep it outside our session.
    return os.open(path, flags | os.O_NOCTTY)


def foreground_vt():
    active = Path('/sys/class/tty/tty0/active')
    tty = active.read_text().strip()
    if not re.fullmatch(r'tty[0-9]+', tty):
        raise OSError('unsupported foreground VT')
    mode = bytearray(4)
    with open('/dev/' + tty, 'rb', buffering=0, opener=open_vt) as dev:
        fcntl.ioctl(dev.fileno(), 0x4b3b, mode, True)  # KDGETMODE
    if active.read_text().strip() != tty:
        raise OSError('foreground VT changed during mode query')
    return tty, struct.unpack('@i', mode)[0]


def x11_context(vt=None):
    """Find the Xorg server which owns the foreground graphics VT.

    The server's authority filename is used without reading or logging its cookie.
    A graphics VT without a supported X server must not fall back to console I/O.
    """
    tty, mode = foreground_vt() if vt is None else vt
    if mode == 0:  # KD_TEXT
        return None
    for name in glob.glob('/proc/[0-9]*/cmdline'):
        try:
            if Path(os.readlink(str(Path(name).parent / 'exe'))).name != 'Xorg':
                continue
            args = Path(name).read_bytes().rstrip(b'\0').decode().split('\0')
            if 'vt' + tty[3:] not in args or '-auth' not in args:
                continue
            display = next(a for a in args if re.fullmatch(r':[0-9]+(?:\.[0-9]+)?', a))
            authority = args[args.index('-auth') + 1]
            if not os.path.isabs(authority) or not Path(authority).is_file():
                continue
            env = dict(os.environ, DISPLAY=display, XAUTHORITY=authority, LC_ALL='C')
            return (str(Path(name).parent), env)
        except (OSError, ValueError, IndexError, StopIteration):
            continue
    return None


def xset(context, *args):
    return subprocess.run(['/usr/bin/xset', *args], env=context[1],
                          check=True, capture_output=True, text=True, timeout=5).stdout


def x11_state(context):
    output = xset(context, 'q')
    # xset omits 'Monitor is ...' when DPMS is disabled. Manual off
    # temporarily enables DPMS; native wake or the next press restores it.
    if 'DPMS is Disabled' in output:
        return True, False
    match = re.search(r'Monitor is (On|Off|Standby|Suspend)', output)
    if not match:
        raise OSError('Xorg DPMS state unavailable')
    return match[1] == 'On', 'DPMS is Enabled' in output


def wake_xfce_locker(context):
    """Request the authentication prompt in the active, matching Xfce session."""
    command = '/usr/bin/xfce4-screensaver-command'
    if not os.path.isfile(command):
        return
    session = subprocess.check_output(
        ['/usr/bin/loginctl', 'show-seat', 'seat0', '-p', 'ActiveSession', '--value'],
        text=True, timeout=2).strip()
    if not session:
        return
    properties = subprocess.check_output(
        ['/usr/bin/loginctl', 'show-session', session, '-p', 'User', '-p', 'Display',
         '-p', 'Class', '-p', 'Active'], text=True, timeout=2)
    fields = dict(line.split('=', 1) for line in properties.splitlines() if '=' in line)
    display = context[1]['DISPLAY']
    if (fields.get('Active'), fields.get('Class'), fields.get('Display')) != ('yes', 'user', display):
        return
    user = pwd.getpwuid(int(fields['User']))
    for process in Path('/proc').glob('[0-9]*'):
        try:
            if process.stat().st_uid != user.pw_uid:
                continue
            if (process / 'comm').read_text().strip() != 'xfce4-session':
                continue
            entries = os.fsdecode((process / 'environ').read_bytes()).split('\0')
        except OSError:
            continue
        env = dict(entry.split('=', 1) for entry in entries if '=' in entry)
        bus = env.get('DBUS_SESSION_BUS_ADDRESS')
        if env.get('XDG_SESSION_ID') == session and env.get('DISPLAY') == display and bus:
            subprocess.run([command, '--poke'], check=True, timeout=2,
                           user=user.pw_uid, group=user.pw_gid, extra_groups=[],
                           env=dict(DISPLAY=display, DBUS_SESSION_BUS_ADDRESS=bus))
            return


def panel_on():
    """Whether the display pipeline is active, even behind a blanked VT."""
    for path in glob.glob('/sys/class/drm/card*-DSI-*/dpms'):
        try:
            return Path(path).read_text().strip() == 'On'
        except OSError:
            continue
    return False


class Display:
    """Serialize VT, backlight and keyboard transitions from all input devices."""
    def __init__(self):
        self.lock = threading.RLock()
        self.saved = read_brightness() or 1024
        self.was_off = False
        self.context_cached_until = 0
        self.context_cached = None
        self.restore_dpms = None
        self.current_vt = None
        self.keyboard_running = None
        self.idle_backlight_off = False
        self.next_reblank = 0

    def set_keyboard(self, running, redraw=False):
        if running and redraw:
            keyboard('restart')
        elif running != self.keyboard_running:
            keyboard('start' if running else 'stop')
        self.keyboard_running = running

    def update_vt(self):
        vt = foreground_vt()
        if vt != self.current_vt:
            self.restore_idle_backlight()
            self.current_vt = vt
            self.context_cached_until = 0
            self.was_off = False
        return vt[1] == 0  # KD_TEXT

    def context(self):
        if time.monotonic() >= self.context_cached_until:
            self.context_cached = x11_context(self.current_vt)
            self.context_cached_until = time.monotonic() + 1
        return self.context_cached

    def restore_x11_policy(self, context):
        if self.restore_dpms is not None:
            if self.restore_dpms[0] == context[0]:
                xset(context, '-dpms')
            self.restore_dpms = None

    def wake_x11(self, context):
        xset(context, 'dpms', 'force', 'on')
        self.restore_x11_policy(context)
        if read_brightness() == 0:
            set_brightness(self.saved)
        self.was_off = False
        try:
            wake_xfce_locker(context)
        except (OSError, ValueError, KeyError, subprocess.SubprocessError) as exc:
            print('Xfce wake prompt: ' + str(exc), file=sys.stderr, flush=True)
        print('display: X11 awake', flush=True)

    def cleanup(self):
        with self.lock:
            try:
                self.restore_idle_backlight()
            except OSError as exc:
                print('console backlight cleanup: ' + str(exc), file=sys.stderr, flush=True)
            if self.restore_dpms is not None:
                try:
                    self.restore_x11_policy(self.restore_dpms)
                except (OSError, subprocess.SubprocessError) as exc:
                    print('display policy cleanup: ' + str(exc), file=sys.stderr, flush=True)
            # systemd-backlight saves the brightness after this service stops.
            # A power-key off (brightness 0) would be saved and come back as
            # 1 % on the next boot, so restore the user's brightness first.
            try:
                if shutting_down() and read_brightness() == 0:
                    set_brightness(self.saved or 1024)
            except OSError as exc:
                print('shutdown brightness restore: ' + str(exc), file=sys.stderr, flush=True)

    def vt(self, operation):
        with open('/dev/tty0', 'rb', buffering=0, opener=open_vt) as tty:
            return fcntl.ioctl(tty.fileno(), 0x541c, bytearray([operation]), True)

    def off(self):
        # VT blanking can leave brightness nonzero. Power-key EVIOCGRAB means
        # the VT will not automatically see that key to unblank itself.
        return (read_brightness() == 0 or self.vt(15) != 0 or
                int(Path('/sys/class/graphics/fb0/blank').read_text()) != 0 or
                int(BACKLIGHT_POWER.read_text()) != 0)

    def restore_idle_backlight(self):
        if self.idle_backlight_off:
            if int(BACKLIGHT_POWER.read_text()) == FB_BLANK_POWERDOWN:
                BACKLIGHT_POWER.write_text('0')
            self.idle_backlight_off = False

    def observe(self):
        with self.lock:
            if not self.update_vt():
                self.set_keyboard(False)
                # Xorg handles input wake itself. Restore a temporarily enabled
                # DPMS policy once that native wake has happened.
                if self.restore_dpms is not None:
                    context = self.context()
                    if (context is not None and context[0] == self.restore_dpms[0]
                            and x11_state(context)[0]):
                        self.restore_x11_policy(context)
                return
            blanked = self.vt(15)
            if not blanked:
                self.restore_idle_backlight()
            off = bool(blanked) or self.off()
            if off and not self.was_off:
                self.saved = read_brightness() or self.saved
            self.set_keyboard(not off)
            # Stopping BuffyBoard and resuming from suspend both redraw the
            # console, which turns the panel and its WLED on again behind the
            # blanked VT. Blank the framebuffer once more.
            if (blanked == int(self.current_vt[0][3:]) and time.monotonic() >= self.next_reblank
                    and (panel_on() or int(BACKLIGHT_POWER.read_text()) == 0)
                    and foreground_vt() == self.current_vt and self.vt(15) == blanked):
                self.next_reblank = time.monotonic() + REBLANK_SECONDS
                FB_BLANK.write_text(str(FB_BLANK_NORMAL))
                if int(BACKLIGHT_POWER.read_text()) == 0:
                    BACKLIGHT_POWER.write_text(str(FB_BLANK_POWERDOWN))
                    self.idle_backlight_off = True
            self.was_off = off

    def wake(self, activity=False):
        with self.lock:
            if not self.update_vt():
                self.set_keyboard(False)
                if not activity and (context := self.context()) is not None:
                    self.wake_x11(context)
                return
            if not self.was_off and not self.off():
                return
            self.vt(4)
            self.restore_idle_backlight()
            for path in [Path('/sys/class/graphics/fb0/blank'), BACKLIGHT_POWER]:
                if int(path.read_text()) != 0:
                    path.write_text('0')
            set_brightness(self.saved)
            # Finish console redraw before buffyboard draws its full surface.
            time.sleep(0.15)
            self.set_keyboard(self.update_vt(), redraw=True)
            self.was_off = False
            print('display: awake; keyboard redrawn', flush=True)

    def toggle(self):
        with self.lock:
            # Re-read the foreground owner on an explicit key press.
            self.context_cached_until = 0
            if not self.update_vt():
                self.set_keyboard(False)
                context = self.context()
                if context is None:
                    return
                on, enabled = x11_state(context)
                if on and read_brightness() > 0:
                    self.saved = read_brightness()
                    if not enabled:
                        xset(context, '+dpms')
                        self.restore_dpms = context
                    try:
                        xset(context, 'dpms', 'force', 'off')
                    except (OSError, subprocess.SubprocessError):
                        self.restore_x11_policy(context)
                        raise
                    print('display: X11 off', flush=True)
                else:
                    self.wake_x11(context)
                return
            if self.was_off or self.off():
                self.wake()
            else:
                self.saved = read_brightness() or self.saved
                self.set_keyboard(False)
                try:
                    set_brightness(0)
                    self.was_off = True
                except OSError:
                    self.set_keyboard(self.update_vt())
                    raise
                # Brightness 0 alone leaves the DSI panel powered. Blank the
                # VT too, so observe() powers the panel down as on idle blank.
                try:
                    self.vt(14)  # TIOCL_BLANKSCREEN
                except OSError as exc:
                    print('power-key VT blank: ' + str(exc), file=sys.stderr, flush=True)
                print('display: off', flush=True)


def watch_activity(display):
    """Observe USB/Bluetooth keyboard and mouse evdev events without grabbing.

    Device IDs/inodes are rechecked after hotplug. Input values are never logged.
    Virtual buffyboard input is excluded to avoid feedback loops.
    """
    devices = {}
    next_scan = 0
    next_observe = 0
    while True:
        try:
            now = time.monotonic()
            if now >= next_scan:
                wanted = {}
                for name in glob.glob('/sys/class/input/event*/device/id/bustype'):
                    try:
                        if int(Path(name).read_text(), 16) not in (3, 5):
                            continue
                        event = Path(name).parents[2].name
                        node = '/dev/input/' + event
                        identity = (os.path.realpath('/sys/class/input/' + event),
                                    os.stat(node).st_ino)
                        wanted[node] = identity
                    except (OSError, ValueError):
                        continue
                for node, (fd, identity) in list(devices.items()):
                    if wanted.get(node) != identity:
                        os.close(fd)
                        del devices[node]
                for node, identity in wanted.items():
                    if node not in devices:
                        try:
                            devices[node] = (os.open(node, os.O_RDONLY | os.O_NONBLOCK), identity)
                        except OSError:
                            pass
                next_scan = now + 1
            if now >= next_observe:
                display.observe()
                next_observe = now + 0.25
            ready, _, _ = select.select([v[0] for v in devices.values()], [], [], 0.25)
            for fd in ready:
                try:
                    data = os.read(fd, EVENT.size * 64)
                    if not data:
                        raise OSError('input disconnected')
                except OSError:
                    for node, (opened, _) in list(devices.items()):
                        if opened == fd:
                            os.close(fd)
                            del devices[node]
                    next_scan = 0
                    continue
                for offset in range(0, len(data) - EVENT.size + 1, EVENT.size):
                    _, _, kind, _, value = EVENT.unpack_from(data, offset)
                    if ((kind == EV_KEY and value in (1, 2)) or
                            (kind == 2 and value != 0)):
                        display.wake(activity=True)
                        break
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            print('display activity: ' + str(exc), file=sys.stderr, flush=True)
            time.sleep(1)


def main():
    display = Display()
    atexit.register(display.cleanup)
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    threading.Thread(target=watch_activity, args=(display,), daemon=True).start()
    while True:
        path = find_device()
        if path is None:
            time.sleep(2)
            continue
        try:
            with open(path, 'rb', buffering=0) as dev:
                fd = dev.fileno()
                fcntl.ioctl(fd, EVIOCSCLOCKID, struct.pack('@i', time.CLOCK_MONOTONIC))
                fcntl.ioctl(fd, EVIOCGRAB, 1)
                pressed_at = None
                ignore_until_release = is_pressed(fd)
                fired = False
                dropped = False
                while True:
                    timeout = (None if pressed_at is None or fired else
                               max(0, pressed_at + HOLD_SECONDS - time.monotonic()))
                    ready, _, _ = select.select([fd], [], [], timeout)
                    if not ready:
                        if is_pressed(fd):
                            fired = True
                            subprocess.Popen(['/sbin/poweroff'], close_fds=True)
                        else:
                            pressed_at = None
                        continue
                    data = dev.read(EVENT.size)
                    if len(data) != EVENT.size:
                        raise OSError('input device disconnected')
                    sec, usec, kind, code, value = EVENT.unpack(data)
                    event_time = sec + usec / 1_000_000
                    if kind == EV_SYN and code == SYN_DROPPED:
                        pressed_at = None
                        dropped = True
                        continue
                    if dropped:
                        if kind == EV_SYN and code == SYN_REPORT:
                            ignore_until_release = is_pressed(fd)
                            dropped = False
                        continue
                    if kind != EV_KEY or code != KEY_POWER:
                        continue
                    if value == 1 and not ignore_until_release and pressed_at is None:
                        pressed_at = event_time
                        fired = False
                    elif value == 0:
                        if not ignore_until_release and pressed_at is not None and not fired:
                            if event_time - pressed_at >= HOLD_SECONDS:
                                subprocess.Popen(['/sbin/poweroff'], close_fds=True)
                            else:
                                try:
                                    display.toggle()
                                except (OSError, ValueError, subprocess.SubprocessError) as exc:
                                    print('power-key display: ' + str(exc), file=sys.stderr, flush=True)
                        pressed_at = None
                        ignore_until_release = False
                        fired = False
        except (OSError, ValueError) as exc:
            print('power-key: ' + str(exc), file=sys.stderr, flush=True)
            time.sleep(2)


if __name__ == '__main__':
    main()
