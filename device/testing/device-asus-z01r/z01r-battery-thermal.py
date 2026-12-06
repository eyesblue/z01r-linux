#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""ASUS Z01R battery temperature protection.

The kernel soft/hard JEITA already limits charging by battery temperature,
but the qcom-battery thermal zone has no trip points, so nothing throttles
the SoC or shuts the phone down when the battery itself gets hot (for
example while discharging under load).  This daemon adds that:

  charge pause >= 41 C : USB input suspended (only above 25 %; resumes at 20 %)
  level 1      >= 43 C : big cores <= 1.9968 GHz, GPU <= 596 MHz
  level 2      >= 45 C : big <= 1.4592 GHz, little <= 1.3248 GHz, GPU <= 414 MHz
  level 3      >= 47 C : big <= 1.056 GHz, little <= 0.9792 GHz, GPU <= 257 MHz
  shutdown     >= 60 C on three consecutive readings (the JEITA hot limit)

Pausing the charge comes first because it costs no performance.  The CPU
and GPU caps stay: when the phone runs on battery under load, nothing else
limits the battery temperature.  Each step is left 2 C below where it was
entered.  Charging is not paused at or below 25 % and always resumes at
20 %, because this aged battery can brown out when it carries the whole
load while low.

Unreadable or implausible readings three times in a row apply level 2 as a
fail-safe; they never trigger a shutdown or a charge pause.  Limits and
charging are restored on exit.  A pause survives a daemon restart through
a flag file in /run, so a crash cannot leave charging off for good.
"""

import argparse
import os
import signal
import subprocess
import sys
import time

SENSOR = "/sys/class/power_supply/qcom-battery/temp"  # 0.1 C
CPUFREQ = "/sys/devices/system/cpu/cpufreq"
GPU_MAX = "/sys/class/devfreq/5000000.gpu/max_freq"
CHARGER_STATUS = "/sys/class/power_supply/pmi8998-charger/status"
CAPACITY = "/sys/class/power_supply/qcom-battery/capacity"
STATE_DIR = "/run/z01r-battery-thermal"
PAUSE_FLAG = os.path.join(STATE_DIR, "charge-paused")

HYSTERESIS = 20  # 0.1 C
SHUTDOWN_TEMP = 600
SHUTDOWN_COUNT = 3
FAILSAFE_LEVEL = 2
FAILSAFE_COUNT = 3
CHARGE_PAUSE_TEMP = 410
CHARGE_PAUSE_MIN_CAPACITY = 20  # percent

# (enter temperature in 0.1 C, little kHz, big kHz, GPU Hz); None = no cap
LEVELS = [
    (None, None, None, None),
    (430, None, 1996800, 596000000),
    (450, 1324800, 1459200, 414000000),
    (470, 979200, 1056000, 257000000),
]


def log(msg):
    print(msg, flush=True)


def read_int(path):
    with open(path) as f:
        return int(f.read().strip())


def write(path, value):
    try:
        with open(path, "w") as f:
            f.write(str(value))
        return True
    except OSError as e:
        log(f"write {path}={value} failed: {e}")
        return False


def policies():
    found = {}
    for name in sorted(os.listdir(CPUFREQ)):
        if not name.startswith("policy"):
            continue
        path = os.path.join(CPUFREQ, name)
        cpu = int(name[len("policy"):])
        try:
            found["little" if cpu < 4 else "big"] = (
                path, read_int(os.path.join(path, "cpuinfo_max_freq")))
        except (OSError, ValueError):
            pass
    return found


def gpu_full():
    try:
        with open(os.path.join(os.path.dirname(GPU_MAX),
                               "available_frequencies")) as f:
            return max(int(x) for x in f.read().split())
    except (OSError, ValueError):
        return None


class Protector:
    def __init__(self, sensor, dry_run_shutdown):
        self.sensor = sensor
        self.dry_run_shutdown = dry_run_shutdown
        self.policies = policies()
        self.gpu_full = gpu_full()
        self.level = 0
        self.bad = 0
        self.hot = 0
        self.temp = None
        # A previous instance may have paused charging before it died.
        self.paused = os.path.exists(PAUSE_FLAG)

    def set_charge_paused(self, paused):
        # The charger driver suspends USB input for status=Unknown (0) and
        # resumes it for any other value.
        if not write(CHARGER_STATUS, "Unknown" if paused else "Charging"):
            return
        self.paused = paused
        try:
            if paused:
                os.makedirs(STATE_DIR, exist_ok=True)
                open(PAUSE_FLAG, "w").close()
            elif os.path.exists(PAUSE_FLAG):
                os.remove(PAUSE_FLAG)
        except OSError:
            pass

    def update_charging(self, temp):
        try:
            capacity = read_int(CAPACITY)
        except (OSError, ValueError):
            capacity = 0  # unknown: treat as low, never pause
        if (not self.paused and temp >= CHARGE_PAUSE_TEMP
                and capacity > CHARGE_PAUSE_MIN_CAPACITY + 5):
            log(f"battery {temp / 10:.1f} C, {capacity} %: pausing charge")
            self.set_charge_paused(True)
        elif self.paused and (temp < CHARGE_PAUSE_TEMP - HYSTERESIS
                              or capacity <= CHARGE_PAUSE_MIN_CAPACITY):
            log(f"battery {temp / 10:.1f} C, {capacity} %: resuming charge")
            self.set_charge_paused(False)

    def apply(self, level):
        _, little, big, gpu = LEVELS[level]
        for name, cap in (("little", little), ("big", big)):
            if name not in self.policies:
                continue
            path, full = self.policies[name]
            write(os.path.join(path, "scaling_max_freq"),
                  full if cap is None else min(cap, full))
        if self.gpu_full is not None and os.path.exists(GPU_MAX):
            write(GPU_MAX, self.gpu_full if gpu is None
                  else min(gpu, self.gpu_full))

    def target_level(self, temp):
        level = self.level
        while level + 1 < len(LEVELS) and temp >= LEVELS[level + 1][0]:
            level += 1
        while level > 0 and temp < LEVELS[level][0] - HYSTERESIS:
            level -= 1
        return level

    def save_state(self):
        try:
            os.makedirs(STATE_DIR, exist_ok=True)
            tmp = os.path.join(STATE_DIR, ".state")
            with open(tmp, "w") as f:
                f.write(f"temp_decic={self.temp}\nlevel={self.level}\n"
                        f"charge_paused={int(self.paused)}\n"
                        f"bad_reads={self.bad}\nhot_reads={self.hot}\n")
            os.replace(tmp, os.path.join(STATE_DIR, "state"))
        except OSError:
            pass

    def shutdown(self, temp):
        msg = (f"battery {temp / 10:.1f} C >= {SHUTDOWN_TEMP / 10:.0f} C; "
               "powering off to protect the battery")
        log(msg)
        if self.dry_run_shutdown:
            log("dry run: poweroff skipped")
            return
        subprocess.run(["wall", msg], check=False)
        subprocess.run(["systemctl", "poweroff"], check=False)

    def step(self):
        try:
            temp = read_int(self.sensor)
            if not -300 <= temp <= 1000:
                raise ValueError(f"implausible {temp}")
        except (OSError, ValueError) as e:
            self.bad += 1
            self.temp = None
            self.hot = 0
            if self.bad == FAILSAFE_COUNT:
                log(f"battery temperature unreadable ({e}); "
                    f"fail-safe level {FAILSAFE_LEVEL}")
            if self.bad >= FAILSAFE_COUNT and self.level < FAILSAFE_LEVEL:
                self.level = FAILSAFE_LEVEL
                self.apply(self.level)
            self.save_state()
            return
        if self.bad >= FAILSAFE_COUNT:
            log("battery temperature readable again")
        self.bad = 0
        self.temp = temp

        self.hot = self.hot + 1 if temp >= SHUTDOWN_TEMP else 0
        level = self.target_level(temp)
        if level != self.level:
            log(f"battery {temp / 10:.1f} C: level {self.level} -> {level}")
            self.level = level
        # Re-apply every cycle: cpufreq limits reset when CPUs go offline.
        self.apply(self.level)
        self.update_charging(temp)
        self.save_state()
        if self.hot >= SHUTDOWN_COUNT:
            self.shutdown(temp)

    def restore(self):
        self.apply(0)
        if self.paused:
            self.set_charge_paused(False)
        self.save_state()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--sensor", default=SENSOR,
                        help="temperature file in 0.1 C (for testing)")
    parser.add_argument("--interval", type=float, default=5.0)
    parser.add_argument("--dry-run-shutdown", action="store_true")
    args = parser.parse_args()

    p = Protector(args.sensor, args.dry_run_shutdown)
    log(f"started: sensor={args.sensor} policies="
        f"{ {k: v[1] for k, v in p.policies.items()} } gpu={p.gpu_full}")

    def stop(signum, frame):
        p.restore()
        log("stopped; limits restored")
        sys.exit(0)

    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    while True:
        p.step()
        time.sleep(1.0 if p.level >= 2 or p.hot else args.interval)


if __name__ == "__main__":
    main()
