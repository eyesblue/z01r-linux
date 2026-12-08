#!/bin/sh
# mkinitfs cleanup hooks run with /sysroot mounted, before PID 1 starts on the mounted root.
root=/sysroot
# systemd images restore time with swclock-offset (RTC + saved offset);
# the old saved-time file is no longer updated there.
[ -x "$root/usr/bin/swclock-offset-boot" ] && exit 0
clock="$root/var/lib/z01r-persistent-time/last-time"
[ -r "$clock" ] || exit 0
saved=$(cat "$clock" 2>/dev/null)
case "$saved" in ''|*[!0-9]*) exit 0 ;; esac
[ "$saved" -ge 1704067200 ] 2>/dev/null || exit 0

restore_clock() {
    if [ ! -r /sys/class/rtc/rtc0/hctosys ]; then
        chroot "$root" /usr/sbin/modprobe --ignore-install rtc-pm8xxx || return 1
    fi
    for attempt in 1 2 3 4 5; do
        [ "$(cat /sys/class/rtc/rtc0/hctosys 2>/dev/null)" = 1 ] && break
        sleep 1
    done
    [ "$(cat /sys/class/rtc/rtc0/hctosys 2>/dev/null)" = 1 ] || return 1
    before=$(date +%s)
    chroot "$root" /usr/libexec/z01r-persistent-time start || return 1
    after=$(date +%s)
    [ "$after" -ge "$saved" ] && [ "$after" -ge "$before" ] || return 1
    printf '<7>Z01R early clock before init: rtc_hctosys=1 saved=%s before=%s after=%s\n' \
        "$saved" "$before" "$after" >/dev/kmsg
}
if ! restore_clock; then
    printf '<4>Z01R early saved clock restore failed\n' >/dev/kmsg
fi
