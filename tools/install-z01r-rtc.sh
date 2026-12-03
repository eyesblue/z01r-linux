#!/bin/sh
# Run as root inside the ZenFone 5Z pmbootstrap rootfs before generating images.
set -eu

repo=https://eyesblue.github.io/z01r-linux/apk
key=pmos@local-6b100e92.rsa.pub
key_sha256=20761163ed530f74df913ce1162ffb2661e33e8ccea8b95a084c014e7b036522

test "$(id -u)" -eq 0
apk info -e device-asus-z01r-systemd
tmp=$(mktemp)
trap 'rm -f "$tmp"' EXIT
wget -qO "$tmp" "$repo/$key"
printf '%s  %s\n' "$key_sha256" "$tmp" | sha256sum -c -
install -d -m 0755 /etc/apk/keys /etc/apk/repositories.d
install -m 0644 "$tmp" "/etc/apk/keys/$key"
printf '@z01r %s\n' "$repo" > /etc/apk/repositories.d/z01r.list

apk update
apk add swclock-offset@z01r swclock-offset-systemd@z01r swclock-offset-z01r@z01r
for package in swclock-offset swclock-offset-systemd swclock-offset-z01r; do
    grep -Fx "$package@z01r" /etc/apk/world
done

systemctl --root=/ mask z01r-persistent-time.service
systemctl --root=/ enable swclock-offset-boot.service swclock-offset-shutdown.service
