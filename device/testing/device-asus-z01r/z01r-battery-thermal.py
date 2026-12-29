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

Nothing else on the phone reacts to an empty battery, so the daemon also
powers off cleanly when the battery is nearly empty and still draining.

The daemon also lowers the charge voltage as the battery ages, as the ASUS
kernel is written to do: 4.3575 V, 4.30 V after 12 months of use and 4.25 V
after 18 months.  ASUS keeps the time of use in the batinfo partition, which
is only read here.  Time spent in Linux is added in STATE_FILE.  Without a
valid record the kernel stays at its own default, 4.30 V.
"""

import argparse
import os
import signal
import struct
import subprocess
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

CHARGE_VOLTAGE = os.path.join(CHARGER, "constant_charge_voltage")  # uV
BATINFO = "/dev/disk/by-partlabel/batinfo"
STATE_FILE = "/var/lib/z01r-battery-age/seconds"

# struct CYCLE_COUNT_DATA in the ASUS asus_fg.h: magic, three accumulated
# charge values, three last charge values, four times in seconds (total, full,
# hot, hot and full) and the ageing level ASUS stored.
BATINFO_FORMAT = "<7i4x4QI"
BATINFO_MAGIC = 0x620E
MONTH = 30 * 24 * 3600
AGE_LEVELS = [12 * MONTH, 18 * MONTH]
AGE_VOLTAGES = [4357500, 4300000, 4250000]
AGE_MAX = 50 * 12 * MONTH  # more than this is a damaged record
AGE_CHECK_INTERVAL = 60
AGE_SAVE_INTERVAL = 3600

# Power off when the gauge says empty and the voltage agrees, or when the
# voltage alone is too low: the gauge can be wrong in either direction.  Stay
# below the ASUS cutoff of 3.4 V, which a heavy load reaches at about 10 %.  30 s at the normal interval rides out a short load peak.
VOLTAGE = "/sys/class/power_supply/qcom-battery/voltage_now"  # uV
CURRENT = "/sys/class/power_supply/qcom-battery/current_now"  # uA, + charging
EMPTY_CAPACITY = 1  # %
EMPTY_CAPACITY_VOLTAGE = 3600000
EMPTY_VOLTAGE = 3300000
EMPTY_COUNT = 6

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


def unblock_signals():
    signal.pthread_sigmask(signal.SIG_SETMASK, [])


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


class EmptyGuard:
    """Tell when the battery is empty and nothing is charging it."""

    def __init__(self, capacity=CAPACITY, voltage=VOLTAGE, current=CURRENT):
        self.paths = capacity, voltage, current
        self.count = 0

    def step(self):
        try:
            capacity, voltage, current = map(read_int, self.paths)
        except (OSError, ValueError):
            self.count = 0
            return None
        # Look at the current, not at the plug: a weak charger can be
        # connected while the battery still drains.
        empty = current < 0 and voltage > 0 and (
            voltage < EMPTY_VOLTAGE
            or (capacity <= EMPTY_CAPACITY
                and voltage < EMPTY_CAPACITY_VOLTAGE))
        self.count = self.count + 1 if empty else 0
        if self.count == 1:
            log(f"battery nearly empty: {capacity} %, {voltage / 1e6:.2f} V")
        if self.count < EMPTY_COUNT:
            return None
        return (f"battery empty ({capacity} %, {voltage / 1e6:.2f} V); "
                "powering off")


class BatteryAge:
    """Select the charge voltage from the time the battery was in use."""

    def __init__(self, batinfo=BATINFO, state_file=STATE_FILE,
                 voltage=CHARGE_VOLTAGE, clock=None):
        self.batinfo = batinfo
        self.state_file = state_file
        self.voltage = voltage
        # Like the ASUS counter, include suspend but not the time switched off.
        self.clock = clock or (lambda: time.clock_gettime(time.CLOCK_BOOTTIME))
        self.record = None
        self.reported = None
        self.linux_time = self.load()
        self.last = self.checked = self.saved = self.clock()
        self.update()

    def load(self):
        try:
            return max(0, read_int(self.state_file))
        except FileNotFoundError:
            return 0
        except (OSError, ValueError) as e:
            log(f"battery age: {self.state_file} unreadable ({e})")
            return 0

    def save(self):
        self.saved = self.clock()
        tmp = self.state_file + ".new"
        try:
            os.makedirs(os.path.dirname(self.state_file), exist_ok=True)
            with open(tmp, "w") as f:
                f.write(f"{int(self.linux_time)}\n")
                f.flush()
                os.fsync(f.fileno())
            os.replace(tmp, self.state_file)
        except OSError as e:
            log(f"battery age: cannot save: {e}")

    def read_record(self):
        size = struct.calcsize(BATINFO_FORMAT)
        with open(self.batinfo, "rb") as f:
            data = f.read(size)
        if len(data) != size:
            raise ValueError("short record")
        fields = struct.unpack(BATINFO_FORMAT, data)
        magic, total, level = fields[0], fields[7], fields[11]
        if magic != BATINFO_MAGIC or total > AGE_MAX \
                or level >= len(AGE_VOLTAGES):
            raise ValueError("no valid ASUS record")
        return total, level

    def update(self):
        if not os.path.exists(self.voltage):
            return  # kernel without the voltage steps
        if self.record is None:
            try:
                self.record = self.read_record()
            except (OSError, ValueError) as e:
                if self.reported != "error":
                    log(f"battery age unknown ({e}); "
                        "keeping the kernel charge voltage")
                    self.reported = "error"
                return
        total, stored = self.record
        used = total + self.linux_time
        # The level only goes up, as in the ASUS kernel.
        level = max(stored, sum(used >= limit for limit in AGE_LEVELS))
        # Compare with the kernel: it starts at its default after a reload.
        try:
            current = read_int(self.voltage)
        except (OSError, ValueError):
            current = None
        if current != AGE_VOLTAGES[level]:
            write(self.voltage, AGE_VOLTAGES[level])
        if self.reported != level:
            log(f"battery used for {used / 86400:.0f} days: "
                f"charge voltage {AGE_VOLTAGES[level] / 1e6:.4f} V")
            self.reported = level

    def step(self):
        now = self.clock()
        self.linux_time += now - self.last
        self.last = now
        if now - self.checked >= AGE_CHECK_INTERVAL:
            self.checked = now
            self.update()
        if now - self.saved >= AGE_SAVE_INTERVAL:
            self.save()

    def stop(self):
        self.step()
        self.save()


class Protector:
    def __init__(self, sensor, dry_run_shutdown):
        self.sensor = sensor
        self.dry_run_shutdown = dry_run_shutdown
        self.policies = {}
        self.gpu_full = None
        self.find_limits()
        self.level = 0
        self.bad = 0
        self.hot = 0
        self.temp = None
        self.charge_level = 0
        self.inhibit = False
        self.charge_ok = False
        self.find_charger()
        self.reset_charging()

    # The drivers can appear after this has started: the charger waits for a
    # module.  So look again for what is missing on every cycle.
    def find_limits(self):
        if len(self.policies) < 2:
            self.policies = policies()
        if self.gpu_full is None:
            self.gpu_full = gpu_full()

    def find_charger(self):
        self.charge_ok = (os.path.exists(CHARGE_LIMIT)
                          and os.path.exists(CHARGE_BEHAVIOUR))
        return self.charge_ok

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
            if not self.find_charger():
                return
            log("charge control available")
            self.reset_charging()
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
        self.find_limits()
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
        self.poweroff(msg)

    def poweroff(self, msg):
        log(msg)
        if self.dry_run_shutdown:
            log("dry run: poweroff skipped")
            return
        for cmd in ["wall", msg], ["systemctl", "poweroff"]:
            subprocess.run(cmd, check=False, preexec_fn=unblock_signals)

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

        # Before anything that writes to a driver, which might be stuck.
        self.hot = self.hot + 1 if temp >= SHUTDOWN_TEMP else 0
        if self.hot >= SHUTDOWN_COUNT:
            self.shutdown(temp)
        level = self.target_level(temp)
        if level != self.level:
            log(f"battery {temp / 10:.1f} C: level {self.level} -> {level}")
            self.level = level
        # Re-apply every cycle: cpufreq limits reset when CPUs go offline.
        self.apply(self.level)
        self.update_charging(temp)
        self.save_state()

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

    age = BatteryAge()
    empty = EmptyGuard()
    checked = 0.0

    # Do not restore the limits in a handler: it can run while a limit is being
    # written, which is then written after all.  Block the signals and take them
    # while sleeping.  Child processes need them, so unblock them there.
    signals = {signal.SIGTERM, signal.SIGINT}
    signal.pthread_sigmask(signal.SIG_BLOCK, signals)
    while True:
        p.step()
        age.step()
        # The loop runs faster when the battery is hot; keep the 30 s here.
        if time.monotonic() - checked >= args.interval * 0.9:
            checked = time.monotonic()
            msg = empty.step()
            if msg:
                p.poweroff(msg)
                empty.count = 0
        if signal.sigtimedwait(signals, 1.0 if p.level >= 2 or p.hot
                               else args.interval):
            break

    p.restore()
    # The charge voltage stays: raising it on exit would not be safe.
    age.stop()
    log("stopped; limits restored")


if __name__ == "__main__":
    main()
