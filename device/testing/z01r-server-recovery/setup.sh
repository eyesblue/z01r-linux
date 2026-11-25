#!/bin/sh
# Stage files/runlevels only. Never restart watchdog or apply live sysctls.
set -eu
root=${1:-/}
root=${root%/}
share=$root/usr/share/z01r-server-recovery
state=$root/var/lib/z01r-server-recovery
fail() { printf '%s\n' "z01r-server-recovery: $*" >&2; exit 1; }
[ -r "$share/watchdog.conf" ] || fail 'package data missing'
[ -x "$root/etc/init.d/watchdog" ] || fail 'existing watchdog service missing'
[ -x "$root/sbin/openrc-run" ] || fail 'OpenRC missing'
[ -x "$root/bin/busybox" ] || fail 'BusyBox missing'
for svc in z01r-watchdog-guard z01r-server-policy sysctl sleep-inhibitor; do
	[ -x "$root/etc/init.d/$svc" ] || fail "missing service: $svc"
done
mkdir -p "$state"
chmod 700 "$state"
mkdir "$state/lock" 2>/dev/null || fail 'another setup is active; inspect lock'
backup=
trap '[ -z "$backup" ] || rm -rf "$backup"; rmdir "$state/lock"' EXIT
trap 'exit 1' HUP INT TERM
files='etc/conf.d/watchdog etc/sysctl.d/90-z01r-server-recovery.conf etc/runlevels/boot/sysctl etc/runlevels/default/watchdog etc/runlevels/default/sleep-inhibitor'
if [ ! -e "$state/original/complete" ]; then
	[ ! -e "$state/original" ] || fail 'incomplete original backup; inspect before retry'
	backup=$(mktemp -d "$state/original.XXXXXX")
	for path in $files; do
		[ ! -d "$root/$path" ] || fail "unexpected directory: $path"
		mkdir -p "$backup/$(dirname "$path")"
		if [ -e "$root/$path" ] || [ -L "$root/$path" ]; then
			cp -Pp "$root/$path" "$backup/$path"
		else
			: > "$backup/$path.absent"
		fi
	done
	: > "$backup/complete"
	mv "$backup" "$state/original"
	backup=
fi
# Retain the immutable first backup across reinstalls and upgrades.
printf '%s\n' incomplete > "$state/status"
mkdir -p "$root/etc/conf.d" "$root/etc/sysctl.d" "$root/etc/runlevels/boot" "$root/etc/runlevels/default"
for spec in 'watchdog.conf:etc/conf.d/watchdog' '90-z01r-server-recovery.conf:etc/sysctl.d/90-z01r-server-recovery.conf'; do
	src=${spec%%:*}; dst=$root/${spec#*:}
	if ! cmp -s "$share/$src" "$dst"; then
		install -m 644 "$share/$src" "$dst.z01r-new"
		mv -f "$dst.z01r-new" "$dst"
	fi
done
for spec in 'boot:sysctl' 'default:watchdog' 'default:sleep-inhibitor'; do
	level=${spec%%:*}; svc=${spec#*:}; dst=$root/etc/runlevels/$level/$svc
	[ ! -d "$dst" ] || fail "unexpected directory: $dst"
	if [ "$(readlink "$dst" 2>/dev/null || :)" != "/etc/init.d/$svc" ]; then
		ln -snf "/etc/init.d/$svc" "$dst"
	fi
done
printf '%s\n' staged > "$state/status"
printf '%s\n' 'Z01R recovery files staged; existing processes unchanged. Hardware and recovery tests remain pending.'
