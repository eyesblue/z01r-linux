#!/bin/sh
# Restore staged files only; never change a running watchdog or live sysctls.
set -eu
root=${1:-/}; root=${root%/}
state=$root/var/lib/z01r-server-recovery
backup=$state/original
[ -f "$backup/complete" ] || { echo 'No complete original backup' >&2; exit 1; }
mkdir "$state/lock" 2>/dev/null || { echo 'Setup/restore already active' >&2; exit 1; }
stage=
trap '[ -z "$stage" ] || rm -rf "$stage"; rmdir "$state/lock"' EXIT
trap 'exit 1' HUP INT TERM
for path in etc/conf.d/watchdog etc/sysctl.d/90-z01r-server-recovery.conf etc/runlevels/boot/sysctl etc/runlevels/default/watchdog etc/runlevels/default/sleep-inhibitor; do
	[ ! -d "$root/$path" ] || { echo "Unexpected directory: $path" >&2; exit 1; }
	if [ -e "$backup/$path.absent" ]; then
		rm -f "$root/$path"
	else
		[ -e "$backup/$path" ] || [ -L "$backup/$path" ]
		dir=$(dirname "$root/$path")
		stage=$(mktemp -d "$dir/.z01r-restore.XXXXXX")
		cp -Pp "$backup/$path" "$stage/entry"
		mv -f "$stage/entry" "$root/$path"
		rmdir "$stage"
		stage=
	fi
done
printf '%s\n' files-restored > "$state/status"
echo 'Original files/runlevels restored; running processes and live sysctls unchanged.'
