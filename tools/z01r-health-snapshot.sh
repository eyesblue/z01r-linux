#!/bin/sh
# Z01R read-only health snapshot. Changes nothing on the system.
# Usage: z01r-health-snapshot.sh [sample_seconds]   (default 30)
# Needs sudo for dmesg, /proc/<pid>/fd and debugfs. Output goes to stdout;
# save it as ~/z01r-monitor/snap-YYYYmmdd-HHMM.txt to compare over time.
S=${1:-30}
sec() { printf '\n===== %s =====\n' "$1"; }

sec "time / boot"
date -Iseconds
uptime
cat /proc/sys/kernel/random/boot_id
uname -v
sudo qbootctl 2>/dev/null | head -8
tr ' ' '\n' < /proc/cmdline | grep -E '^androidboot.mode=' || echo 'androidboot.mode=normal'
journalctl --list-boots --no-pager 2>/dev/null | tail -3

sec "rates over ${S}s (interrupts, uevents, exec)"
cat /proc/interrupts > /tmp/.z01r-i1
timeout "$S" udevadm monitor -k 2>/dev/null | grep KERNEL > /tmp/.z01r-ue &
UP=$!
T=/sys/kernel/tracing
if sudo test -w "$T/events/sched/sched_process_exec/enable" &&
   [ "$(sudo cat $T/events/sched/sched_process_exec/enable)" = 0 ]; then
    sudo sh -c "echo > $T/trace; echo 1 > $T/events/sched/sched_process_exec/enable"
    TRACED=1
fi
sleep "$S"
[ -n "$TRACED" ] && sudo sh -c "echo 0 > $T/events/sched/sched_process_exec/enable"
wait $UP 2>/dev/null
cat /proc/interrupts > /tmp/.z01r-i2
echo "-- top interrupts (count, per second, name)"
awk -v s="$S" 'NR==FNR{if(FNR>1){t=0;for(i=2;i<=9;i++)t+=$i;a[$1]=t};next}
  FNR>1{t=0;for(i=2;i<=9;i++)t+=$i;d=t-a[$1]; if(d>0){n="";for(i=10;i<=NF;i++)n=n" "$i;
  printf "%8d %8.1f/s %s%s\n",d,d/s,$1,n}}' /tmp/.z01r-i1 /tmp/.z01r-i2 | sort -rn | head -20
echo "-- uevents: total $(wc -l < /tmp/.z01r-ue) in ${S}s, by device"
awk '{print $3}' /tmp/.z01r-ue | sed 's#.*/##' | sort | uniq -c | sort -rn | head -10
if [ -n "$TRACED" ]; then
    echo "-- programs started in ${S}s"
    sudo cat $T/trace | grep -v '^#' | sed -E 's/.*filename=([^ ]+).*/\1/' |
        sort | uniq -c | sort -rn | head -10
    sudo sh -c "echo > $T/trace"
fi
rm -f /tmp/.z01r-i1 /tmp/.z01r-i2 /tmp/.z01r-ue

sec "debug features left on (should be empty)"
sudo sh -c "grep -l '^1' $T/events/*/*/enable 2>/dev/null; cat $T/tracing_on 2>/dev/null | grep -v '^1$'"
# init/main.c is enabled by default; only report the drivers we debug.
sudo sh -c "grep -E '=p[flmt_]* ' /proc/dynamic_debug/control 2>/dev/null" |
    grep -E 'typec|tcpm|q6v5|sysmon|fastrpc|remoteproc|smbx|vbus|ath10k' | head -5

sec "remoteprocs / DSP"
for r in /sys/class/remoteproc/*; do
    printf '%-22s %s\n' "$(cat $r/name)" "$(cat $r/state)"
done
grep -E 'shutdown-ack|stop-ack|wdog|fatal' /proc/interrupts | awk '{t=0;for(i=2;i<=9;i++)t+=$i; print t, $NF}' | head -12
ls /dev/fastrpc-* 2>/dev/null | tr '\n' ' '; echo
tr '\0' ' ' < /proc/$(pidof rmtfs)/cmdline 2>/dev/null; echo

sec "services"
systemctl --failed --no-legend --no-pager
for s in hexagonrpcd-sdsp rmtfs tqftpserv z01r-modem iio-sensor-proxy z01r-watchdog \
         z01r-battery-thermal z01r-power-key z01r-usb-gadget swclock-offset-boot \
         rustdesk-prelogin rustdesk-focus-fix \
         nura-console nura-ttyd tailscaled NetworkManager lightdm smbd systemd-udevd; do
    printf '%-22s %-9s NRestarts=%-3s Mem=%s\n' "$s" "$(systemctl is-active $s)" \
        "$(systemctl show -p NRestarts --value $s)" "$(systemctl show -p MemoryCurrent --value $s)"
done
loginctl list-sessions --no-legend | wc -l | sed 's/^/logind sessions: /'

sec "memory"
grep -E '^(MemTotal|MemAvailable|Cached|Shmem|Slab|SReclaimable|SUnreclaim|KernelStack|PageTables|VmallocUsed|CmaFree|SwapTotal|SwapFree)' /proc/meminfo
ps -eo pid,rss,vsz,etimes,comm --sort=-rss | head -15
echo "-- fd counts (top 10)"
for p in $(ps -eo pid=); do
    n=$(sudo ls /proc/$p/fd 2>/dev/null | wc -l); [ "$n" -gt 0 ] && echo "$n $p $(cat /proc/$p/comm 2>/dev/null)"
done | sort -rn | head -10
cat /proc/sys/fs/file-nr | awk '{print "system file handles:", $1}'
echo "-- zombies / leftovers"
ps -eo stat,pid,ppid,comm | awk '$1 ~ /^Z/'
echo "xev substructure watchers: $(pgrep -fc 'xev -root -event substructure')"
echo "flatpak-spawn alive: $(pgrep -c flatpak-spawn)  loginctl alive: $(pgrep -c loginctl)"
df -h / /tmp /run 2>/dev/null
journalctl --disk-usage 2>/dev/null

sec "power / thermal / USB"
for f in /sys/class/power_supply/*/uevent; do
    n=$(basename $(dirname $f))
    grep -E 'STATUS|CAPACITY=|TEMP=|VOLTAGE_NOW|CURRENT_NOW|CURRENT_MAX|ONLINE|USB_TYPE' $f | sed "s/^/$n: /"
done
for z in /sys/class/thermal/thermal_zone*; do
    printf '%s=%s ' "$(cat $z/type)" "$(cat $z/temp 2>/dev/null)"
done; echo
grep -E 'msg-tx$|msg-rx$|msg-rx-discarded|msg-tx-failed|type-c-change' /proc/interrupts | awk '{t=0;for(i=2;i<=9;i++)t+=$i; print t, $NF}'
L=$(sudo sh -c 'ls -d /sys/kernel/debug/usb/tcpm-*/log' 2>/dev/null | head -1)
[ -n "$L" ] && sudo cat "$L" | grep -cE 'SOFT_RESET|HARD_RESET' | sed 's/^/tcpm resets since last read: /'
ip -br a | grep -E 'wlan0|usb0|tailscale0'

sec "time keeping (swclock-offset)"
timedatectl 2>/dev/null | grep -E 'Local time|synchronized|NTP service'
sudo journalctl -b -u swclock-offset-boot -o cat --no-pager 2>/dev/null | grep -E 'restored|refus|invalid|error' | tail -2
sudo ls -l --time-style=+%F_%T /var/cache/swclock-offset/offset-storage 2>/dev/null | awk '{print "offset file:", $6}'
echo "legacy z01r-persistent-time: $(systemctl is-enabled z01r-persistent-time 2>&1)"

sec "USB role vs gadget (must agree)"
ROLE=$(cat /sys/class/usb_role/*/role 2>/dev/null)
UDC=$(cat /sys/kernel/config/usb_gadget/g1/UDC 2>/dev/null)
STATE=$(cat /sys/class/udc/a600000.usb/state 2>/dev/null)
UNIT=$(systemctl show -p ActiveState --value z01r-usb-gadget)
echo "role=$ROLE udc_state=${STATE:-absent} gadget_udc=${UDC:-none} unit=$UNIT usb0=$(cat /sys/class/net/usb0/operstate 2>/dev/null || echo absent)"
# In host mode the controller is absent; a gadget whose UDC name is still set
# is only waiting for it and rebinds by itself, so that is not a leak.
case "$ROLE" in
    host)   [ "$UNIT" = active ] && echo "ANOMALY: z01r-usb-gadget active in host mode" || echo "OK host mode" ;;
    device) [ "$UNIT" = active ] && [ -n "$UDC" ] && echo "OK device mode, gadget bound" ||
                echo "ANOMALY: device mode but gadget not running (unit=$UNIT udc=${UDC:-none})" ;;
esac
[ "$(systemctl is-failed z01r-usb-gadget)" = failed ] && echo "ANOMALY: z01r-usb-gadget failed"

sec "packages (no network; uses the last apk update)"
echo "repositories: $(cat /etc/apk/repositories.d/*.list 2>/dev/null | tr '\n' ' ')"
echo "checksum-pinned world entries (should be 0): $(grep -c '><' /etc/apk/world)"
echo "untagged z01r packages in world (should be none): $(grep -E '^(device-asus-z01r|linux-asus-z01r)[^@]*$' /etc/apk/world | tr '\n' ' ')"
apk info -v 2>/dev/null | grep -E '^(linux-asus-z01r|device-asus-z01r-systemd|swclock-offset-z01r)-[0-9]'
echo "upgradable: $(apk upgrade --simulate 2>/dev/null | grep -cE 'Upgrading|Installing')"
ls -l --time-style=+%F_%T /var/cache/apk/APKINDEX.*.tar.gz 2>/dev/null | awk '{print "index cache:", $6, $7}'

sec "kernel messages after boot+120s (should be empty)"
sudo dmesg | awk -F'[][]' '$2+0>120' | tail -40
sec "kernel warnings/errors since boot (grouped)"
sudo dmesg -l emerg,alert,crit,err,warn | sed -E 's/^\[[ 0-9.]+\] //; s/[0-9]+/N/g' | sort | uniq -c | sort -rn | head -25
sec "journal: errors in last hour"
sudo journalctl --since -1h -p err --no-pager -o short-iso | tail -30
sec "previous boot ending"
sudo journalctl -b -1 --no-pager -o short-iso 2>/dev/null | tail -5
