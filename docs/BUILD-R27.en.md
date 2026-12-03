# Build Z01R Nura Console with pmbootstrap

[繁體中文](BUILD-R27.md) · [Package changes](porting/PACKAGES.md) · [Installation](INSTALL.en.md)

The tested 14-r27 recipe commit is `f075c9f6dc5e45093b85bcc3470a6dde2cbf840b`. It builds p61-r5 for the ASUS ZenFone 5Z (ZS620KL/Z01R). The build used pmbootstrap 3.12.1 in a clean ARM64 Linux workspace. The tested Nura edge snapshot selected systemd `263_rc1-r0`; builds against a different signed mirror snapshot can select different dependencies. [Recipe tree](https://github.com/eyesblue/z01r-linux/tree/f075c9f6dc5e45093b85bcc3470a6dde2cbf840b)

## Configure pmbootstrap

Install Git and pmbootstrap, then use a separate work directory and configuration. In `pmb init`, select edge, `asus`/`z01r`, Console and systemd, and set your own account and password. [pmbootstrap installation](https://docs.nura.eco/pmbootstrap/main/installation.html)

```sh
git clone --single-branch --branch z01r/pmaports-r27 \
  https://github.com/eyesblue/z01r-linux.git z01r-pmaports-r27
cd z01r-pmaports-r27

ports=$PWD
work="$HOME/z01r-r27-pmb-work"
config="$HOME/z01r-r27-pmb.cfg"
pmb() {
  PMB_CHANNELS_CFG="$ports/channels.cfg" pmbootstrap \
    -c "$config" -p "$ports" -w "$work" "$@"
}
pmb init
```

## Build the packages

Build the kernel and device-related packages from the recipe. Generic Nura/Alpine dependencies use the signed mirrors. Before building mkinitfs, supply `postmarketos-mkinitfs-2.12.2.tar.gz` and `mkinitfs-vendor-2.12.2.tar.gz` in `main/postmarketos-mkinitfs/` and verify the APKBUILD SHA-512 values. [Pinned kernel sources](porting/KERNEL-PATCHSET.md)

```sh
pmb build linux-asus-z01r
pmb build --lax msm-firmware-loader firmware-asus-z01r z01r-server-recovery \
  buffyboard postmarketos-ui-buffyboard
pmb build --lax postmarketos-mkinitfs postmarketos-initramfs-z01r \
  device-asus-z01r device-asus-z01r-board-profile device-asus-z01r-sensors
```

## Configure the filesystem and export the images

Create the rootfs first and set Console as the default target with a 12×24 font.

```sh
extra='device-asus-z01r-board-profile=1-r4,linux-asus-z01r=7.4_rc1_git20261102_p61-r5,msm-firmware-loader=1.9.0-r2,postmarketos-mkinitfs=2.12.2-r1'
pmb install --no-image --add "$extra"
pmb chroot --rootfs -- systemctl --root=/ set-default multi-user.target
pmb chroot --rootfs -- sh -c 'printf "%s\n" FONT=ter-v24n > /etc/vconsole.conf'
```

Run the Z01R RTC installer before exporting. It configures the signed `@z01r` repository, installs the existing `swclock-offset` packages and enables their systemd services in the root filesystem. RTC calibration is ready after installation. Future releases can be applied with `sudo apk update` followed by `sudo apk upgrade`.

```sh
curl -fLSs https://raw.githubusercontent.com/eyesblue/z01r-linux/main/tools/install-z01r-rtc.sh -o install-z01r-rtc.sh
pmb chroot --rootfs -- sh -ec "$(cat install-z01r-rtc.sh)"
```

For early Adreno initialization, place the device's matching vendor `a630_zap.mdt` and `a630_zap.b00`, `.b01`, `.b02` in `$work/chroot_rootfs_asus-z01r/home/.z01r-mkinitfs-zap/` before the final install. These factory files must be supplied separately. The next step uses a 4 KiB sector size for internal storage and exports both images.

```sh
pmb shutdown
pmb install --no-split --sparse --filesystem ext4 --sector-size 4096 --add "$extra"
pmb export --no-install "$PWD/export-r27"
(cd export-r27 && sha256sum boot.img asus-z01r.img > SHA256SUMS)
```

## Optional manual flashing

Follow the [installation guide](INSTALL.en.md) to back up the device and confirm its serial, product, current slot and bootable state. The following commands erase internal `userdata`. Use the two images from your own export and verify their checksums.

```sh
fastboot devices -l
serial='填入自己的 ZenFone 5Z 序號'
fastboot -s "$serial" getvar serialno
fastboot -s "$serial" getvar product
fastboot -s "$serial" getvar current-slot
fastboot -s "$serial" getvar slot-unbootable:a
```

Continue from the same export directory. First confirm `product: ZS620KL`, the correct serial, `current-slot: a`, and `slot-unbootable:a: no`.

```sh
fastboot -s "$serial" erase userdata &&
fastboot -s "$serial" -S 32M flash userdata asus-z01r.img &&
fastboot -s "$serial" flash boot_a boot.img &&
fastboot -s "$serial" reboot
```

For slot verification, compare `boot_a`, `/boot` and `/` to the digest, length and UUIDs from **this export**. The downloaded image has different fixed values. Confirm the handset's SSH fingerprint from its console before connecting over USB. [Slot A verification](INSTALL.en.md#3-sign-in-and-confirm-slot-a)

## Recorded result

The signed recipe includes the p61-r5 kernel and the Z01R systemd thermal rules. The chronological hardware record identifies earlier validated OTG, JEITA and CPU tests alongside the source-build boot check. [Hardware evidence](porting/USB-POWER.md)

The source-built image pair passed header, primary/backup GPT, filesystem, kernel, DTB, initramfs and UUID checks. The handset booted from internal A after flashing and again after poweroff. Both boots reached Console, passed USB SSH and retained the A-slot success mark. Those results apply to the recorded 14-r27 source build. [Kernel and userspace acceptance history](porting/README.md)
