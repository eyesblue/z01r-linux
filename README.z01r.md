# ASUS ZenFone 5Z (Z01R) on Nura Linux

This kernel integration targets the **ASUS ZenFone 5Z (ZS620KL / Z01R)**,
an ARM64 Qualcomm Snapdragon 845 device. The tested device tree is
`qcom/sdm845-asus-zs620kl.dtb`.

The source starts from [sdm845/linux, sdm845-next](https://codeberg.org/sdm845/linux)
at commit `5f71fe8ec51e7592c0c90858416eadf855e7c835`. The initial Z01R support
comes from [MR !150](https://gitlab.com/sdm845-mainline/linux/-/merge_requests/150).
The first source test tag is `z01r-v0.1.0-test1`, at
`2294bde65d23961aa08950eb7a6563b3576ee378`. Its source tree is identical to
the locally tested p61-r3 kernel tree
`1e923648b94b475791eaf23439747c67972551a6`.

## Test status

- One Z01R booted Nura from A to LightDM. Onboard Wi-Fi used the factory MAC,
  and Adreno 630 rendered using Turnip.
- After a controlled RTC s2idle cycle of about 44 seconds, USB ECM, USB SSH
  from a Mac, and charging recovered without replugging.
- Long idle USB reconnect, Mac sleep and wake, physical OTG role switching,
  and the full audio and display regression remain to be repeated on p61-r3.
  The WCD934x TX11 capture route remains unqualified. RTC calendar time can
  appear as 1970 at early boot before userspace clock recovery.
- A clean Nura rootfs, a complete public APK repository, and device firmware
  redistribution are still being qualified. There is no public flashable
  image accompanying this source tag.

## Build the kernel

Use an ARM64 Linux build environment with LLVM/Clang 18, GNU make, bc,
bison, flex, OpenSSL and ELF development headers, pahole, and zstd.
The tagged tree includes the SDM845 configuration fragment. The following
builds a development kernel using that fragment. The deployed Nura image
used an additional release configuration and matching signing inputs.

```sh
git switch --detach z01r-v0.1.0-test1
make O=../z01r-out ARCH=arm64 LLVM=-18 LOCALVERSION=-audit+ defconfig sdm845.config
make -j"$(nproc)" O=../z01r-out ARCH=arm64 LLVM=-18 LOCALVERSION=-audit+ Image.gz modules qcom/sdm845-asus-zs620kl.dtb
```

The output includes `arch/arm64/boot/Image.gz` and
`arch/arm64/boot/dts/qcom/sdm845-asus-zs620kl.dtb` under `../z01r-out`.
Use the same build and module signing key for the kernel and the modules
staged in the Nura initramfs. Local signing keys and build metadata can
change binary hashes. Building a bootable Nura installation additionally
requires compatible Z01R packages, initramfs and the device's own firmware
inputs. Follow the [upstream kernel README](README) for general build details.
