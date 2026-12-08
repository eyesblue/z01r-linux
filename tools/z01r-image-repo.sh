#!/bin/sh
# Add the signed @z01r repository and take every Z01R package in /etc/apk/world from it.
# Run as root on the phone, or inside the pmbootstrap rootfs before exporting an image.
set -eu

repo=https://eyesblue.github.io/z01r-linux/apk
key=pmos@local-6b100e92.rsa.pub
key_sha256=20761163ed530f74df913ce1162ffb2661e33e8ccea8b95a084c014e7b036522

test "$(id -u)" -eq 0
tmp=$(mktemp)
trap 'rm -f "$tmp"' EXIT
wget -qO "$tmp" "$repo/$key"
printf '%s  %s\n' "$key_sha256" "$tmp" | sha256sum -c -
install -d -m 0755 /etc/apk/keys /etc/apk/repositories.d
install -m 0644 "$tmp" "/etc/apk/keys/$key"
printf '@z01r %s\n' "$repo" > /etc/apk/repositories.d/z01r.list
apk update

# Package names in the @z01r index.
arch=$(apk --print-arch)
wget -qO - "$repo/$arch/APKINDEX.tar.gz" | tar -xzO APKINDEX | sed -n 's/^P://p' | sort -u > "$tmp"

# World entries look like name, name@tag, name=version or name><checksum.
tagged=
for entry in $(cat /etc/apk/world); do
    name=${entry%%[@=<>~]*}
    if grep -qFx "$name" "$tmp"; then
        tagged="$tagged $name@z01r"
    fi
done
test -n "$tagged"
# shellcheck disable=SC2086
apk add $tagged
for package in $tagged; do
    grep -Fx "$package" /etc/apk/world
done
