#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""ASUS Z01R battery temperature protection.

The kernel soft/hard JEITA already limits charging by battery temperature,
but the qcom-battery thermal zone has no trip points, so nothing throttles
the SoC or shuts the phone down when the battery itself gets hot (for
example while discharging under load).  This daemon adds that:

  charge level 1  >= 41 C : battery charge current <= 1500 mA
  charge level 2  >= 43 C : battery charge current <= 1000 mA
  charge level 3  >= 45 C : battery charge current <=  500 mA
  charge inhibit  >= 48 C : battery not charged; USB still powers the phone
  CPU level 1     >= 43 C : big cores <= 1.9968 GHz, GPU <= 596 MHz
  CPU level 2     >= 45 C : big <= 1.4592 GHz, little <= 1.3248 GHz, GPU <= 414 MHz
  CPU level 3     >= 47 C : big <= 1.056 GHz, little <= 0.9792 GHz, GPU <= 257 MHz
  shutdown        >= 60 C on three consecutive readings (the JEITA hot limit)

The charge current steps are the stock ASUS thermal-mitigation table
(1500/1000/500 mA), set through the charger's charge_control_limit.  The
temperatures follow other SDM845 phones: Pixel 3 steps charging down from
about 39-42 C and stops at 48 C, OnePlus 6 drops to 750 mA at 45 C.
Charging is inhibited through charge_behaviour, which keeps USB input
powering the phone, so the battery neither charges nor carries the load.
Suspending USB input instead would make the battery power everything and
heat up further.  Inhibit is not used at or below 25 % and always ends at
20 %, because this aged battery can brown out when it carries the load
while low.  Each step is left 2 C below where it was entered.

Unreadable or implausible readings three times in a row apply CPU level 2
as a fail-safe; they never trigger a shutdown or a charge limit.  Limits
and charging are restored on start and on exit, so a crashed instance
cannot leave charging limited for good.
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
CHARGER = "/sys/class/power_supply/pmi8998-charger"
CHARGE_LIMIT = os.path.join(CHARGER, "charge_control_limit")
CHARGE_BEHAVIOUR = os.path.join(CHARGER, "charge_behaviour")
# Older kernels: USB input suspend through status, cleared on start.
CHARGER_STATUS = os.path.join(CHARGER, "status")
CAPACITY = "/sys/class/power_supply/qcom-battery/capacity"
STATE_DIR = "/run/z01r-battery-thermal"
LEGACY_PAUSE_FLAG = os.path.join(STATE_DIR, "charge-paused")

HYSTERESIS = 20  # 0.1 C
SHUTDOWN_TEMP = 600
SHUTDOWN_COUNT = 3
FAILSAFE_LEVEL = 2
FAILSAFE_COUNT = 3
# enter temperature in 0.1 C for charge_control_limit 1, 2, 3
CHARGE_LEVELS = [410, 430, 450]
CHARGE_INHIBIT_TEMP = 480
CHARGE_INHIBIT_MIN_CAPACITY = 20  # percent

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
        self.charge_level = 0
        self.inhibit = False
        self.charge_ok = (os.path.exists(CHARGE_LIMIT)
                          and os.path.exists(CHARGE_BEHAVIOUR))
        self.reset_charging()

    def reset_charging(self):
        # Undo whatever a previous instance or an older version left behind.
        if self.charge_ok:
            write(CHARGE_LIMIT, 0)
            write(CHARGE_BEHAVIOUR, "auto")
        if os.path.exists(LEGACY_PAUSE_FLAG):
            write(CHARGER_STATUS, "Charging")
            try:
                os.remove(LEGACY_PAUSE_FLAG)
            except OSError:
                pass
        self.charge_level = 0
        self.inhibit = False

    def target_charge_level(self, temp):
        level = self.charge_level
        while (level < len(CHARGE_LEVELS)
               and temp >= CHARGE_LEVELS[level]):
            level += 1
        while level > 0 and temp < CHARGE_LEVELS[level - 1] - HYSTERESIS:
            level -= 1
        return level

    def update_charging(self, temp):
        if not self.charge_ok:
            return
        level = self.target_charge_level(temp)
        if level != self.charge_level and write(CHARGE_LIMIT, level):
            log(f"battery {temp / 10:.1f} C: charge level "
                f"{self.charge_level} -> {level}")
            self.charge_level = level
        try:
            capacity = read_int(CAPACITY)
        except (OSError, ValueError):
            capacity = 0  # unknown: treat as low, never inhibit
        if (not self.inhibit and temp >= CHARGE_INHIBIT_TEMP
                and capacity > CHARGE_INHIBIT_MIN_CAPACITY + 5):
            if write(CHARGE_BEHAVIOUR, "inhibit-charge"):
                log(f"battery {temp / 10:.1f} C, {capacity} %: "
                    "charging inhibited")
                self.inhibit = True
        elif self.inhibit and (temp < CHARGE_INHIBIT_TEMP - HYSTERESIS
                               or capacity <= CHARGE_INHIBIT_MIN_CAPACITY):
            if write(CHARGE_BEHAVIOUR, "auto"):
                log(f"battery {temp / 10:.1f} C, {capacity} %: "
                    "charging allowed")
                self.inhibit = False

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
                        f"charge_level={self.charge_level}\n"
                        f"charge_inhibit={int(self.inhibit)}\n"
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
        self.reset_charging()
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
        f"{ {k: v[1] for k, v in p.policies.items()} } gpu={p.gpu_full}"
        f" charge_control={'yes' if p.charge_ok else 'missing'}")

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
