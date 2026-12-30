# Install Nura Console on the ASUS ZenFone 5Z

[繁體中文](INSTALL.md) · [Project homepage](../README.md)

This guide installs the 14-r112 test image on the internal storage of the ASUS ZenFone 5Z (ZS620KL/Z01R). It boots from slot A. You need an unlocked bootloader, a USB data cable, and a computer with Android Platform-Tools.

> [!WARNING]
> Installation erases all data on the phone's internal `userdata` partition. Back up your data first.

## 1. Download and verify the images

Download [boot.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/boot.img), [asus-z01r.img](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/asus-z01r.img) and [SHA256SUMS](https://github.com/eyesblue/z01r-linux/releases/download/14-r112/SHA256SUMS) from the same release and place them in one directory. Run `sha256sum -c SHA256SUMS` on Linux or `shasum -a 256 -c SHA256SUMS` on macOS. Both image files must report `OK`.

## 2. Flash with Fastboot

Hold Power and Volume Up until the phone shows Fastboot Mode, then connect it to your computer with a USB data cable. Run the following commands from a Linux or macOS terminal. Replace the value of `serial` with the device serial shown by `fastboot devices -l`. [ASUS Fastboot instructions](https://www.asus.com/in/content/android-q-beta/) · [Android Platform-Tools](https://developer.android.com/tools/releases/platform-tools)

```sh
fastboot devices -l
serial='YOUR_ZENFONE_5Z_SERIAL'
fastboot -s "$serial" getvar serialno
fastboot -s "$serial" getvar product
fastboot -s "$serial" getvar current-slot
fastboot -s "$serial" getvar slot-unbootable:a
```

Confirm the serial, product `ZS620KL`, current slot `a`, and `slot-unbootable:a: no`. Stop if any value differs. From the download directory run:

```sh
fastboot -s "$serial" erase userdata &&
fastboot -s "$serial" -S 32M flash userdata asus-z01r.img &&
fastboot -s "$serial" flash boot_a boot.img &&
fastboot -s "$serial" reboot
```

## 3. Sign in and confirm slot A

Sign in on the handset with username **`user`** and initial password **`00000000`** (eight zeros). The console hides password input. Once signed in, use `passwd` to change it.

For USB SSH, first display the host fingerprint on the handset with `ssh-keygen -lf /etc/ssh/ssh_host_ed25519_key.pub`. Run `ssh user@172.16.42.1` on the computer with the USB network connected. Accept the host key after confirming the fingerprint matches.

Before another reboot, run these commands on the handset or over USB SSH:

```sh
cat /proc/cmdline
sudo qbootctl
findmnt -no SOURCE,FSTYPE,UUID /
findmnt -no SOURCE,FSTYPE,UUID /boot
systemctl is-active multi-user.target
sudo head -c 33955840 /dev/disk/by-partlabel/boot_a | sha256sum
```

Check the serial, `androidboot.slot_suffix=_a`, current and active slot A, and an active `multi-user.target`. `/` should be the ext4 loop `p2` with UUID `4c83f205-183a-48e6-affe-f68b00a287cb`; `/boot` should be ext2 loop `p1` with UUID `1676a854-7148-477c-83ed-b3b73cdb5da6`. Both should be on the same loop device backed by internal `userdata`; `sudo losetup -l` shows the backing device. The last command must match the `boot.img` line in the downloaded checksum manifest.

If every check passes and `sudo qbootctl -n a` says A is not marked successful, run:

```sh
sudo install -m 0600 /dev/null /run/z01r-installed-boot-verified &&
sudo systemctl start qbootctl.service &&
sudo qbootctl -n a
```

After confirming that A is marked successful, power the handset off and start it again to confirm it still boots Console from A.

## Known problems and fixes

### msm-firmware-loader conflict when installing local apk files

Message: installing local package files with `sudo apk add ./xxx.apk` fails with `ERROR: unable to select packages` and lists `msm-firmware-loader-1.9.0-r2: breaks: device-asus-z01r-systemd-…[msm-firmware-loader>=1.10.0-r1]`. Cause: images up to 14-r75 tag `msm-firmware-loader` with `@z01r` in `/etc/apk/world`, and the `@z01r` repository only has the retired 1.9.0-r2 fork. A normal `sudo apk update && sudo apk upgrade` is not affected (checked on 2026-12-22 on a clean 14-r75 image with apk-tools 3.0.12, which upgrades straight to 14-r78); it was only seen on the development phone when installing local files. The 14-r78 image no longer tags it. Fix: run `sudo apk add msm-firmware-loader` to drop the tag (no files are replaced), then install again.

**`fastboot` on the phone says "not found".** Message: `ash: line 0: fastboot: not found` (seen on 14-r48). Cause: 14-r27.1 put a phone-side `fastboot` shortcut directly into the image instead of a package. From 14-r42 images are built from packages, so it disappeared while the docs still mentioned it. The name also clashes with the computer-side `fastboot` from android-tools, which would conflict if android-tools were installed on the phone. Fix: 14-r49 ships `/usr/bin/reboot-bootloader` in `device-asus-z01r-systemd`. It runs `systemctl --reboot-argument=bootloader reboot`, through sudo for a regular user. On older images use `sudo systemctl reboot --reboot-argument=bootloader`.

**nmtui without sudo cannot connect to Wi-Fi.** Message: after entering the Wi-Fi password nmtui does not connect; it works with sudo. NetworkManager logs `audit: op="connection-add-activate" ... result="fail" reason="Not authorized to control networking."`, and `nmcli general permissions` shows `org.freedesktop.NetworkManager.network-control` as `auth`. Cause: the default NetworkManager polkit policy only lets an active login on a local seat control networking. SSH and USB serial (`ttyGS0`) logins have no seat, so authorization is required, and nmtui has no polkit agent to ask for it. postmarketOS only allows changing system connections, so the settings are saved but activation is refused. Fix: 14-r49 installs `/usr/share/polkit-1/rules.d/50-z01r-netdev-networkmanager.rules` from `device-asus-z01r`, which lets members of `netdev` manage NetworkManager from any login. This means `netdev` members can also change networking over SSH; remove an account from `netdev` if it should not. On 14-r48, create the same rule as `/etc/polkit-1/rules.d/50-z01r-netdev-networkmanager.rules`, or use `sudo nmtui`.

**Two addresses after setting a static IP.** Symptom: after entering a fixed address in nmtui, `ip addr` shows it plus a DHCP address. Cause: the IPv4 method is still Automatic, so NetworkManager treats the manual address as an extra one and still runs DHCP. Fix: set IPv4 to Manual, or run `sudo nmcli connection modify <connection> ipv4.method manual` and reactivate the connection.

## Mount network shares (CIFS)

For NAS or Windows shared folders (SMB), mount them as an ordinary directory with the kernel CIFS client. The kernel already has CIFS and UTF-8 file name support (`CONFIG_CIFS=m`, `CONFIG_NLS_UTF8=m`, loaded automatically on mount), so no kernel rebuild is needed; install `cifs-utils` from the official Alpine repository.

**Why not gvfs-smb.** File managers such as Thunar use gvfs-smb (`gvfsd-smb`) for `smb://` addresses. On 2026-12-12 a ZenFone 5Z copied large files from the same NAS over 5 GHz Wi-Fi (80 MHz, 2 spatial streams, 650 Mbit/s link rate):

| Method | Read speed |
| --- | --- |
| gvfs-smb (`smb://`) | about 19–21 MB/s |
| Kernel CIFS (`mount -t cifs`) | about 38 MB/s |

CIFS was about twice as fast and close to the practical limit of that Wi-Fi link. Slow large reads through gvfs-smb are a known upstream problem that is still open. The two runs did not strictly control for the same file or NAS-side caching, so treat the numbers as an order-of-magnitude comparison. gvfs-smb is still fine for browsing shares in a file manager; use a CIFS mount for large transfers. [GNOME gvfs issue 292](https://gitlab.gnome.org/GNOME/gvfs/-/issues/292)

**Install and mount by hand.**

```sh
sudo apk add cifs-utils
sudo mkdir -p /mnt/nas
sudo mount -t cifs //192.168.1.10/share /mnt/nas \
  -o username=NAS_USER,vers=3.0,iocharset=utf8,uid=user,gid=user
```

- Replace `//192.168.1.10/share` with the NAS address and share name, and `NAS_USER` with your NAS account; the command asks for the NAS password.
- `uid=user,gid=user` makes the files belong to the phone account `user`, so it can read and write without sudo. Use your own account name if it is not `user`.
- `iocharset=utf8` keeps non-ASCII file names intact. `vers=3.0` selects SMB 3.0; try `vers=2.1` if an older NAS refuses it.
- Unmount with `sudo umount /mnt/nas`. A manual mount does not survive a reboot.

**Mount automatically after boot.**

1. Create a credentials file that only root can read, so the NAS password is not in `/etc/fstab` or your shell history:

   ```sh
   sudo mkdir -p /etc/samba
   sudo install -m 0600 -o root -g root /dev/null /etc/samba/nas.cred
   sudo vi /etc/samba/nas.cred
   ```

   It holds two lines:

   ```
   username=NAS_USER
   password=NAS_PASSWORD
   ```

2. Add one line to `/etc/fstab` (all on one line):

   ```
   //192.168.1.10/share  /mnt/nas  cifs  credentials=/etc/samba/nas.cred,vers=3.0,iocharset=utf8,uid=user,gid=user,_netdev,nofail,x-systemd.automount,x-systemd.idle-timeout=10min  0  0
   ```

3. Apply it without rebooting:

   ```sh
   sudo systemctl daemon-reload
   sudo systemctl start mnt-nas.automount
   ls /mnt/nas
   ```

What the options do:

- `x-systemd.automount`: boot only sets up the mount point; the NAS is contacted the first time `/mnt/nas` is accessed, so boot does not hang while Wi-Fi is still connecting.
- `x-systemd.idle-timeout=10min`: unmount after 10 idle minutes and mount again on the next access.
- `nofail`: boot finishes normally when the NAS is off or on another network, instead of dropping to emergency mode.
- `_netdev`: marks it as a network filesystem that waits for the network.

Verification scope: on 14-r51 the manual mount was tested (it gave the 38 MB/s above), and a scratch fstab confirmed that this line produces `mnt-nas.automount`, started at boot by `remote-fs.target` (enabled by default). On 2026-12-16 the full sequence was tested on 14-r69: after a reboot, two shares of one NAS mounted through the credentials file on first access (idle timeout 600 seconds).

## Daily use and release history

USB OTG, battery temperature protection and thermal limits have separate feature reports with the tested kernel and conditions. [Hardware support](HARDWARE.en.md) · [OTG and charging history](porting/USB-POWER.md)

- To enter Fastboot from the running system, run `reboot-bootloader` in the phone Console or over SSH; a regular user goes through sudo and is asked for the phone password. Images up to 14-r48 lack this command: use `sudo systemctl reboot --reboot-argument=bootloader`. When the phone is off, hold Power and Volume Up instead. Run the flashing commands on the computer.
- **Wi-Fi.** Run `nmtui`; sudo is not needed. From 14-r49 the `netdev` group, which the default account is in, can manage networking from the phone Console, SSH or the USB serial console. For a static IP, set IPv4 to Manual in nmtui; adding an address while leaving it on Automatic also keeps a DHCP address.
- **Network shares.** Mount NAS or Windows shares with kernel CIFS; see [Mount network shares (CIFS)](#mount-network-shares-cifs).
- Computer-side `fastboot boot boot.img` loads the boot image for one session. Its root filesystem UUID still needs a matching image; after a normal reboot the phone selects its installed slot again.
- **Future RTC updates.** 14-r112 comes with the RTC packages installed and enabled. When newer packages are released, connect to the network, run `sudo apk update` to refresh the index, then run `sudo apk upgrade`. All three RTC packages upgrade together from `@z01r`. [Z01R package index](https://eyesblue.github.io/z01r-linux/apk/aarch64/APKINDEX.tar.gz)
- The 14-r27 and 14-r27.1 public downloads use the earlier login password listed in their release notes. At the time, the eight-zero password on the homepage applied to a separate standard installer bundle. The 14-r27.2 image and guide both use `00000000`.
- 14-r27 was booted and cold-booted from internal A. 14-r27.1 was tested from microSD for console, USB SSH, Fastboot entry and package index updates. 14-r27.2 has passed offline account, checksum, filesystem and boot-pairing checks; this image still awaits a new handset flash test. [Porting and verification](porting/README.md)

- The 14-r27.3 images passed checksum and pairing checks. Offline RTC restoration and Wi-Fi NTP handoff were tested on the ZenFone 5Z.

- 14-r49 has the same kernel as 14-r48; the device package adds `reboot-bootloader` and a NetworkManager polkit rule for the `netdev` group (see [Known problems and fixes](#known-problems-and-fixes)). It passed the 14-r48 offline checks plus checks for both files and the default account in `netdev`. On 2026-12-09 it was flashed to internal slot A of a ZenFone 5Z: USB SSH login with `user` / `00000000`, matching `boot_a` hash, UUIDs matching the kernel command line, no failed units. Over SSH the regular user had NetworkManager permissions `yes` and could scan Wi-Fi with `nmcli` without sudo; `reboot-bootloader` as the regular user asked for the password and entered Fastboot, `fastboot reboot` returned to slot A, and slot A stayed marked successful.
- 14-r50 has the same kernel as 14-r49; the device package uses the upstream `msm-firmware-loader` 1.10.0-r1 instead of the 1.9.0-r2 fork (upstream already creates `/run/msm-firmware-loader` before mounting it and now creates the `qcom/sdm845/asus-zs620kl` firmware path itself). It passed the 14-r49 offline checks plus a check that the image has upstream 1.10.0-r1 and that the other 17 `@z01r` packages match the published index. On 2026-12-10 a phone running 14-r49 was upgraded to 14-r50 from `@z01r` and rebooted: adsp, cdsp, slpi and the modem came up, Wi-Fi board data and the factory MAC were staged, the accelerometer was present, no unit failed, and slot A stayed marked successful. The same day the full 14-r50 image was flashed to internal slot A: USB SSH login with `user` / `00000000`, serial and slot A matched, `boot_a` read-back hash matched, root and `/boot` UUIDs matched the kernel command line on internal `userdata`, no failed units; all four remoteprocs came up, 1.10.0 created `qcom/sdm845/asus-zs620kl`, Wi-Fi board data and the factory MAC were staged, and the regular user had NetworkManager permissions `yes` over SSH. After marking slot A successful, `reboot-bootloader` as the regular user entered Fastboot (`current-slot: a`, `slot-successful:a: yes`) and `fastboot reboot` returned to slot A, still marked successful.
- 14-r51 has the same kernel as 14-r50. The USB gadget no longer offers remote wakeup: `bmAttributes` returns from `0xa0` to `0x80`, the configfs and upstream postmarketOS default (`postmarketos-initramfs-z01r` 3.12.5.1-r5, `device-asus-z01r` 14-r51). Before, every background packet woke a sleeping computer the phone was plugged into. Now the kernel may log `remote wakeup not configured` while that computer sleeps; see [Hardware](HARDWARE.en.md#known-kernel-message-dwc3-a600000usb-remote-wakeup-not-configured). It passed the 14-r50 offline checks plus checks that neither the initramfs nor the root `init_functions.sh` contains `0xa0` and that `z01r-usb-gadget` writes `0x80`. On 2026-12-10 a 14-r50 phone was upgraded from `@z01r` and rebooted: `bmAttributes` was `0x80`, USB and Wi-Fi SSH worked, all four remoteprocs came up, no unit failed, and slot A stayed marked successful. **Known problem:** after the computer has slept, USB networking and the USB serial console do not recover on their own; replug the cable or run `sudo systemctl restart z01r-usb-gadget` over Wi-Fi. See [Hardware](HARDWARE.en.md#known-problem-in-14-r51-usb-networking-does-not-recover-after-the-computer-sleeps).
- 14-r52 has the same kernel as 14-r51. The Xfce subpackage of `device-asus-z01r-board-profile` 1-r5 makes accelerometer auto-rotation optional and off by default, toggled with `z01r-autorotate on`/`off`/`status`; the touchscreen still always follows the current Xfce rotation. `device-asus-z01r` 14-r52 only pins the new board-profile, so the Console image content is the same as 14-r51. It passed the 14-r51 offline checks (17 `@z01r` packages match the published index). On 2026-12-13 a ZenFone 5Z running 14-r51 got the packages from this recipe: touch input was correct after Xfce rotated to landscape; `z01r-autorotate on` in an Xfce terminal on the phone screen made the display follow the phone, and `off` stopped it; over SSH iio-sensor-proxy refused the accelerometer (`Sensor claim not allowed`), so `on` only saved the setting. The image itself has not been flashed yet. The USB known problem of 14-r51 remains.
- 14-r58: kernel p61-r23, device 14-r58. The kernel requests 9 V from USB PD chargers (the stock 9 V / 1.67 A; 12 V is not requested) and keeps the stock 5-9 V USB input range; BC1.2 detection stops once a PD contract is active or after two reruns, so hot-plugging a computer no longer stays at 500 mA; the input limit is re-applied when USB input resumes; new `charge_control_limit` (0-3) and `inhibit-charge`. `z01r-battery-thermal` now lowers the battery charge current to 1.5/1.0/0.5 A at 41/43/45°C and stops charging at 48°C while USB keeps powering the phone; CPU throttling stays at 43/45/47°C. See [USB and charging](porting/USB-POWER.md#userspace-battery-temperature-protection-14-r58). Offline checks as for 14-r53, plus kernel p61-r23 and the new charge control in the thermal script. On 2026-12-14 a ZenFone 5Z got the packages from this recipe: a 9 V PD charger negotiated 9 V with a 1650 mA input limit; a hot-plugged Mac gave 3000 mA; `charge_control_limit` 1/2/3 gave 1.54/1.03/0.54 A of battery current and `inhibit-charge` about 0.01 A with USB still online. On 2026-12-18 the published image was flashed whole to internal slot A of a ZenFone 5Z: it booted in about 33 seconds, `boot_a` read back with the matching hash, no units failed, the console showed the welcome text with a single login prompt, USB SSH ran at about 39/35 MB/s, three simulated unplugs and a host/device switch worked, the panel turned off in 8 of 8 screen-off cycles, and the speaker was set to 16-bit. After marking slot A it rebooted normally. The USB known problem of 14-r51 remains.
- 14-r68: kernel p61-r33, device 14-r68; charging as in 14-r58. Fixes the Venus H.264 hardware encoder (patch 0055): output buffers follow the firmware requirement (before, they were too small, the firmware rejected all of them and produced no frame), and end of stream uses a real mapped buffer (the fake address `0xdeadb000` crashed the firmware, and the following interrupt storm hung the phone); an interrupt storm guard is added. See [Hardware](HARDWARE.en.md#venus-hardware-encoder-no-frames-then-the-whole-phone-hangs-at-the-end-fixed-in-14-r68). 14-r59 to 14-r67 and p61-r24 to r32 were unpublished test numbers. Offline checks as for 14-r58, plus kernel p61-r33, the text console default target `multi-user.target`, and no graphical or remote desktop programs in the image (LightDM, Xfce, Xorg, wayvnc, labwc, RustDesk). On 2026-12-15 a ZenFone 5Z running the p61-r32 test kernel got the packages from this recipe and rebooted: as a regular user in the `video` group, 60 NV12 frames each at 1920×1080, 1080×2246 and 2246×1080, two rounds, all encoded, ffmpeg decoded them with 0 errors, no SMMU or firmware errors, 839 Venus interrupts, no failed units. The image itself has not been flashed whole yet. The USB known problem of 14-r51 remains.
- 14-r69: same kernel p61-r33 as 14-r68. USB networking defaults to NCM instead of ECM, in both the initramfs and the system service. This fixes the problem since 14-r51 that USB networking did not recover after the computer slept. Windows 10 needs its [NCM driver selected by hand](HARDWARE.en.md#usb-networking-uses-ncm-by-default-since-14-r69). Offline checks as for 14-r68, plus NCM defaults in `deviceinfo` and `z01r-usb-gadget`, and `usb_f_ncm` in the initramfs. On 2026-12-16 the same packages were installed on a 14-r68 phone, followed by a reboot: `boot_a` updated, no failed units, slot A still marked successful. Booted while connected to a Mac, the Mac got its address, USB SSH worked (about 39 MB/s phone to Mac, 35 MB/s Mac to phone) and the USB serial port appeared; after the whole-image flash, logging in worked over USB serial and with the on-screen keyboard. After the Mac slept for about 2 minutes, USB networking worked without replugging. On 2026-12-17 a Mac slept overnight (about 6 hours; macOS woke briefly 24 times, the longest unbroken sleep was about 17 minutes). After every wake USB networking was stable within 12 seconds without replugging. The same day the published image was downloaded and flashed whole to internal slot A: it booted in about 30 seconds, `boot_a` read back with the matching hash, all four remoteprocs started, no units failed, and the Mac connected over USB networking and SSH. After reinstalling Xfce, Firefox and other packages and rebooting, 5 GHz Wi-Fi worked and slot A was still marked successful. On 2026-12-17 a phone flashed with the 14-r69 image was switched to ECM as described: the Mac connected by itself, USB SSH worked (about 40 MB/s phone to Mac) and the serial port stayed; deleting the file and rebooting returned to NCM. Not tested with an actual Windows 10 computer.
- 14-r73: kernel p61-r37, device 14-r73. Fixes powered USB-C hubs disconnecting in a loop, the phone not noticing a removed USB cable, no address for a computer connected after a hub, no IPv4 on some USB Ethernet adapters, a far too quiet speaker, and a panel that stayed on with the screen off. See [Hardware](HARDWARE.en.md#fixed-in-14-r73-usb-c-hubs-unplug-detection-wired-networking-speaker-and-screen). 14-r70 to 14-r72 and p61-r34 to r36 were unpublished test numbers. Offline checks as for 14-r69, plus kernel p61-r37. On 2026-12-18 this image was flashed whole to internal slot A of a ZenFone 5Z: it booted in 27 seconds with no failed units, and USB SSH ran at about 35-37 MB/s in both directions. Simulated unplugging and switching between USB host and device worked, the speaker ran in 16-bit, and the panel really turned off in 8 of 8 screen-off cycles. After a reboot there were still no failed units, `boot_a` read back with the matching hash, and slot A was marked successful. No physical hub was attached after flashing; the hubs and a night with a sleeping Mac were tested on test kernel p61-r36, which has the same fixes.
- 14-r75: same kernel p61-r37 as 14-r73. The console login uses `agetty --issue-file /etc/issue` and shows "Welcome to Nura!" again; the previous `--noissue` avoided util-linux 2.42.4 reprinting the login prompt on every network change (util-linux #4306). `postmarketos-initramfs-z01r` is merged with upstream 3.12.9 (3.12.9.1-r0): the default module list adds `libcomposite`, `mmc_block` and `uas`, and two typos are fixed. 14-r74 was an unpublished test number. Offline checks as for 14-r73, plus the initramfs package version, the login setting and `uas` in the initramfs. On 2026-12-18 the same packages were installed on a 14-r73 phone: six reboots worked; without any option three rounds of network changes left 21 login prompts, with the new setting a reboot, three rounds of network changes and two Wi-Fi reconnects each left one, with the welcome text. The image itself has not been flashed whole yet.
- 14-r112: kernel 7.4.0-r31 ([`554485241dde`](https://github.com/eyesblue/z01r-linux/commit/554485241dde41b8bdf57bb4468dabb858729a44)), device 14-r112, `device-asus-z01r-board-profile` 1-r7, `device-asus-z01r-sensors` 1-r8, `z01r-server-recovery` 2-r5, other packages as in 14-r81. Every driver the phone uses was reviewed and fixed, and the vibration motor, flash LED and battery charging use the ASUS parameters; see the [driver review](porting/CONCURRENCY-AUDIT.md). 14-r84 to 14-r111 and 7.4.0-r5 to r30 were unpublished test numbers. Offline checks as for 14-r81, plus the kernel version, the headphone and watchdog settings, and that the kernel has no test module parameters. All 462 packages in the image have the same versions as on the phone tested here. On 2026-12-30 the same files were installed as an upgrade: matching `boot_a`, boot in 22.5 s, no failed units, taint 0; speaker, headphone path, microphone, Bluetooth, sensors and 5 suspend cycles passed, and USB transfers were verified in both directions. **On 2026-12-30 this image was flashed whole to a ZenFone 5Z following the installation steps, and passed:** boot in 19.7 s, 19.3 s after a reboot, no failed units, taint 0; the `boot_a` hash read back, the disk UUIDs and the slot match the installation guide; speaker, headphone path, microphone, Bluetooth, sensors and 5 suspend cycles all passed; USB networking 30/40 MB/s one way with verified contents, 200 pings without loss.
- 14-r81: kernel 7.4.0-r2, device 14-r81, other packages as in 14-r78. The kernel ([`ad55c8756791`](https://github.com/eyesblue/z01r-linux/commit/ad55c8756791fff61cfb1cafa76fc383af212fa3)) keeps the Venus encoder powered from stream start to stream stop: it used to drop its runtime PM reference right after starting, so after the 2 s autosuspend the core was powered down while the session stayed open, and stopping or closing it then caused an SMMU fault and an interrupt storm, leaving Venus dead until reboot. Device package (systemd): NetworkManager's hotspot dnsmasq never relays an upstream REFUSED over UDP, so when the upstream (e.g. HiNet) refuses DNSSEC queries, clients running systemd-resolved (DNSSEC=allow-downgrade) timed out on every lookup. dnsmasq now only does DHCP (`port=0`), and a NetworkManager dispatcher script makes systemd-resolved answer DNS on the hotspot address while a shared connection is up, so the phone can still use other hotspots as a client. 14-r79 and 14-r80 were unpublished test numbers. Offline checks as for 14-r78, plus the hotspot DNS dispatcher and dnsmasq setting, no static hotspot DNS listener, and the mDNS rule. Tested on 2026-12-22: with 7.4.0-r2 the encoder idle for 3/10/30 s then drained or closed, encode-idle-encode and two sessions were 6/6 OK (7.4.0-r1 crashed after any idle over 2 s), remote desktop disconnect and service stop showed no errors, and a 10 minute decode and Wi-Fi soak had 0 failures, taint 0; the hotspot on 2.4 GHz channel 6 and 5 GHz channel 36 served a postmarketOS client on default systemd-resolved 7/7 names and HTTPS, the listener went away when the hotspot stopped, and there was no DNS loop with the phone as another hotspot's client. On 2026-12-22 the image was flashed whole to internal slot A: matching `boot_a` hash, boot in 21.3 s, USB networking after about 15 s, no failed units, taint 0, all four remoteprocs running, root and `/boot` UUIDs as published, the hotspot files present with no extra DNS listener while the hotspot is off, and `apk upgrade` found no Z01R package to upgrade once on Wi-Fi.
- 14-r78: kernel 7.4.0-r1, device 14-r78, `postmarketos-mkinitfs` 2.12.2-r2. The recipes include upstream pmaports main (`e54224c09`, 469 commits after 2026-10-29, with the new kconfigcheck rules); `msm-firmware-loader` uses the upstream recipe (the 1.9.0-r2 fork is retired), and mkinitfs keeps the Z01R module index fix and, like upstream, also triggers on `/usr/lib/firmware`. The kernel is now based on the released Linux 7.4 (sdm845-linus `8c637b1bbebd`). The former patches 0001-0061 are 154 commits on the [`z01r/linux-7.4`](https://github.com/eyesblue/z01r-linux/tree/z01r/linux-7.4) branch, so the recipe carries no patch files; the fuel gauge, Type-C GEN1 and haptics drivers stay on the Z01R-validated versions, as recorded in `SOURCE.json`. `CONFIG_NFT_REDIR=m` is enabled (required by the pmaports kconfigcheck nftables category). Device package: the Wi-Fi firewall lets mDNS (UDP 5353) through, the power key really powers the panel down, the brightness is restored before shutdown, and the USB serial console sets `TERM=vt220`. 14-r76 was an unpublished test number; 14-r77 was published to `@z01r` only, without an image. The kernel config passes the pmaports kconfigcheck default, nftables, netmount, usb_gadgets, filesystems, input, zram, containers, wireguard, waydroid, iwd and community_various categories. Offline checks as for 14-r75, plus the kernel version, the mDNS rule, and that world does not tag `msm-firmware-loader` with `@z01r`. On 2026-12-22 the kernel was first booted from RAM with `fastboot boot` and compared with a freshly booted p61-r37: same 118 modules and boot log, Venus decode at 117 fps and identical encode output, GPU at 60 fps, SLPI restart 5/5, Wi-Fi about 240-290 Mbit/s, s2idle 2/2, and a 10 minute decode, GPU and Wi-Fi soak without errors; speaker and touch checked by hand. The 14-r77 and then the 14-r78 packages were installed on a 14-r75 phone: `boot_a` updated, no failed units and taint 0 after each reboot, slot A marked successful. On 2026-12-22 it was flashed whole to internal slot A: matching `boot_a` hash, boot in 20.7 s, no failed units, taint 0, four remoteprocs running, and `apk upgrade` found nothing to upgrade once on Wi-Fi; `msm-firmware-loader` is in world with no tag and no version pin (the first upload pinned `=1.10.0-r1` and was replaced before the release went public).
- 14-r53 has the same kernel as 14-r52. `device-asus-z01r` 14-r53 keeps the system journal in RAM only (`Storage=volatile`, `/run/log/journal`, 32 MB cap, cleared at reboot). With the kernel default THP `always`, journald's mmap'd journal files sit in 2 MB folios, so every logged line wrote about 6 MB to UFS, about 5.5 GB a day on an idle phone. To debug a crash or boot problem, run `sudo z01r-persistent-log on` to store logs on disk across reboots, `sudo z01r-persistent-log off` when done, and `z01r-persistent-log status` to check. It passed the 14-r52 offline checks plus checks that the image has the `Storage=volatile` drop-in and `z01r-persistent-log`, with disk logging off. On 2026-12-13 a ZenFone 5Z running 14-r52 got the packages from this recipe: root partition writes for one logged line fell from about 6.4 MB to the idle level (about 0.3-0.6 MB per 40 s), `journalctl` still worked, `on`/`off` switched correctly, and logs already in `/var/log/journal` stayed readable. The image itself has not been flashed yet. The USB known problem of 14-r51 remains.

- 14-r48 has the same kernel and packages as 14-r47, except that the device package pins `postmarketos-ui-buffyboard-systemd` as a minimum version so mirror updates cannot break installs. It passed the same offline checks plus the version-pin check. On 2026-12-09 it was flashed to internal slot A of a ZenFone 5Z: USB SSH login with `user` / `00000000` worked, the `boot_a` read-back hash matched, the root and `/boot` UUIDs matched the kernel command line, no units failed, and slot A was marked successful.

- 14-r47 was rebuilt from the published `@z01r` packages (kernel p61-r18, device 14-r47). It passed offline checks for image pairing, SHA-256, filesystems, the `user` / `00000000` login, package checksums against the public index and `@z01r` world tags. The full image has not been flashed to a handset yet; kernel p61-r18 itself was tested on the phone with PD 5V/3A charging.

- 14-r27.4 passed image pairing, checksum, repository index and isolated RTC upgrade checks.
