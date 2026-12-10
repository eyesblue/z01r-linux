# Build Z01R Nura Console with pmbootstrap

[繁體中文](BUILD.md) · [Package changes](porting/PACKAGES.md) · [Installation](INSTALL.en.md)

This guide builds the latest release from the [`z01r/pmaports`](https://github.com/eyesblue/z01r-linux/tree/z01r/pmaports) branch for the ASUS ZenFone 5Z (ZS620KL/Z01R). Every kernel or device update is committed to this branch first. Currently the branch builds kernel `p61-r18` and device `14-r51`.

The prebuilt release images follow these steps, with two differences: they install the exact packages published in `@z01r` instead of local rebuilds, and their `/etc/apk/world` is tagged with `@z01r` after the final install. A self-built image uses the account and password you choose during `pmb init` and `pmb install`; the prebuilt `user` / `00000000` login applies only to the downloaded images. Generic Nura/Alpine packages come from the rolling edge mirrors, so their versions can differ between builds.

## Configure pmbootstrap

Use an ARM64 Linux machine with Git, pmbootstrap 3.12.1 or later, and about 30 GiB of free space. Keep the work directory and configuration separate from other pmbootstrap projects. [pmbootstrap installation](https://docs.nura.eco/pmbootstrap/main/installation.html)

```sh
git clone --single-branch --branch z01r/pmaports \
  https://github.com/eyesblue/z01r-linux.git z01r-pmaports
cd z01r-pmaports

ports=$PWD
work="$HOME/z01r-pmb-work"
config="$HOME/z01r-pmb.cfg"
pmb() {
  PMB_CHANNELS_CFG="$ports/channels.cfg" pmbootstrap \
    -c "$config" -p "$ports" -w "$work" "$@"
}
pmb init
```

In `pmb init`, select edge, `asus`/`z01r`, Console and systemd, and set your own user name and password.

## Build the packages

Before building mkinitfs, place `postmarketos-mkinitfs-2.12.2.tar.gz` and `mkinitfs-vendor-2.12.2.tar.gz` in `main/postmarketos-mkinitfs/` and check them against the SHA-512 values in its `APKBUILD`. The Nura mirror carries a newer mkinitfs, so it needs `--force`. From 14-r50 msm-firmware-loader is the upstream 1.10.0-r1 package from the mirror and is not built.

```sh
pmb build linux-asus-z01r
pmb build --force postmarketos-mkinitfs
pmb build --lax firmware-asus-z01r z01r-server-recovery buffyboard postmarketos-ui-buffyboard \
  swclock-offset postmarketos-initramfs-z01r device-asus-z01r \
  device-asus-z01r-board-profile device-asus-z01r-sensors
```

## Create the root filesystem

Pin the Z01R packages, then set Console as the default target with a 12×24 font.

```sh
extra='device-asus-z01r=14-r51,device-asus-z01r-board-profile=1-r4,linux-asus-z01r=7.4_rc1_git20261102_p61-r18,msm-firmware-loader=1.10.0-r1,postmarketos-mkinitfs=2.12.2-r1'
pmb install --no-image --add "$extra"
pmb chroot --rootfs -- systemctl --root=/ set-default multi-user.target
pmb chroot --rootfs -- sh -c 'printf "%s\n" FONT=ter-v24n > /etc/vconsole.conf'
```

Add the signed `@z01r` repository so the phone can install later kernel and device updates with `sudo apk update` and `sudo apk upgrade`. The script checks the key's SHA-256, writes `/etc/apk/repositories.d/z01r.list` and tags every Z01R package in `/etc/apk/world` with `@z01r`.

```sh
pmb chroot --rootfs -- sh -ec "$(curl -fLSs https://raw.githubusercontent.com/eyesblue/z01r-linux/main/tools/z01r-image-repo.sh)"
```

Remove the build machine's SSH host keys so each phone generates its own on first boot.

```sh
pmb chroot --rootfs -- sh -c 'rm -f /etc/ssh/ssh_host_*_key /etc/ssh/ssh_host_*_key.pub'
```

For early Adreno initialization, place your own device's vendor `a630_zap.mdt` and `a630_zap.b00`, `.b01`, `.b02` in `$work/chroot_rootfs_asus-z01r/home/.z01r-mkinitfs-zap/` before the final install. These factory files must be supplied separately.

## Export the images

The next step uses a 4 KiB sector size for internal storage and exports both images.

```sh
pmb shutdown
pmb install --no-split --sparse --filesystem ext4 --sector-size 4096 --add "$extra"
pmb export --no-install "$PWD/export"
mkdir -p release
cp -L export/boot.img export/asus-z01r.img release/
(cd release && sha256sum boot.img asus-z01r.img > SHA256SUMS)
```

The final `pmb install` writes the version-pinned names from `$extra` back into `/etc/apk/world`. After the first boot, connect the phone to the network and run the repository script once more, so later `sudo apk upgrade` runs take kernel and device updates from `@z01r`:

```sh
curl -fLSs https://raw.githubusercontent.com/eyesblue/z01r-linux/main/tools/z01r-image-repo.sh | sudo sh -e
```

`boot.img` and `asus-z01r.img` are a pair: the boot image carries the UUIDs of this export's `/boot` and `/`. Flash them together as described in the [installation guide](INSTALL.en.md), and check slot A against the hashes and UUIDs of your own export.

## Version pins in the recipes

The rolling Nura and Alpine mirrors keep only the newest build of each package. When a mirror package is rebuilt, the old version disappears. An exact pin on it (`name=1.2-r3`) then makes image builds and `apk upgrade` on phones fail. This happened with `hexagonrpcd` 0.4.0-r3 in device 14-r46 and was found again for `postmarketos-ui-buffyboard-systemd` 4-r0 in 14-r47.

- Pin exactly (`=`) only packages whose exact files are published in `@z01r`: the kernel, firmware, device packages, swclock, our mkinitfs and buffyboard builds.
- Pin every other package with a minimum version (`>=`), using the version you tested.

When you change a recipe, check the pins against the published `@z01r` index. Pass the package files you are about to publish so they count as published:

```sh
curl -fLSsO https://raw.githubusercontent.com/eyesblue/z01r-linux/main/tools/z01r-check-pins.sh
sh z01r-check-pins.sh "$ports"
# before publishing: sh z01r-check-pins.sh "$ports" path/to/new/*.apk
```

It checks every Z01R recipe and every recipe whose package is published in `@z01r`, and fails on an exact pin that `@z01r` does not carry. Every `@z01r` publish and every prebuilt image build runs this check first.

Older recorded builds: [14-r27](BUILD-R27.en.md) · [14-r26](BUILD-R26.md)
