#!/usr/bin/env python3
"""Repack a legacy Android boot image with an appended public DTB."""

import argparse
import hashlib
import os
from pathlib import Path
import struct
from tempfile import NamedTemporaryFile

from android_image import align, fdt_size, find_fdt_blobs, read_legacy_boot


def check_load_ranges(parts):
    ranges = sorted((address, address + len(data), name)
                    for name, address, data in parts if data)
    for _, end, name in ranges:
        if end > 2**32:
            raise ValueError(f"{name} exceeds the 32-bit load address space")
    for (_, end, first), (start, _, second) in zip(ranges, ranges[1:]):
        if end > start:
            raise ValueError(f"{first} and {second} load ranges overlap")


def repack(args):
    image = args.source.read_bytes()
    fields, sections = read_legacy_boot(image)
    kernel_size, kernel_addr, _, ramdisk_addr, _, second_addr, _, page_size, dt_size, _ = fields
    if dt_size:
        raise ValueError("source uses a separate legacy DT section")

    (_, kernel), (_, ramdisk), (_, second), _ = sections
    blobs = list(find_fdt_blobs(kernel))
    if len(blobs) != 1:
        raise ValueError("kernel must contain exactly one appended DTB")
    fdt_offset, old_fdt = blobs[0]
    if fdt_offset + len(old_fdt) != len(kernel):
        raise ValueError("appended DTB is not the final kernel payload")
    replacement = args.dtb.read_bytes()
    if fdt_size(replacement) != len(replacement):
        raise ValueError("replacement DTB has trailing data")

    replacement_kernel = args.kernel.read_bytes() if args.kernel else kernel[:fdt_offset]
    if not replacement_kernel or next(find_fdt_blobs(replacement_kernel), None):
        raise ValueError("replacement kernel must be nonempty and free of appended DTBs")
    if args.ramdisk:
        ramdisk = args.ramdisk.read_bytes()
    new_kernel = replacement_kernel + replacement
    check_load_ranges((("kernel", kernel_addr, new_kernel),
                       ("ramdisk", ramdisk_addr, ramdisk),
                       ("second stage", second_addr, second)))

    header = bytearray(image[:page_size])
    struct.pack_into("<I", header, 8, len(new_kernel))
    struct.pack_into("<I", header, 16, len(ramdisk))
    if args.cmdline_from:
        cmdline_image = args.cmdline_from.read_bytes()
        read_legacy_boot(cmdline_image)
        header[64:576] = cmdline_image[64:576]
        header[608:1632] = cmdline_image[608:1632]

    boot_id = hashlib.sha1()
    for payload in (new_kernel, ramdisk, second):
        boot_id.update(payload)
        boot_id.update(struct.pack("<I", len(payload)))
    header[576:608] = boot_id.digest().ljust(32, b"\0")

    with NamedTemporaryFile(dir=args.output.parent) as output:
        output.write(header)
        for payload in (new_kernel, ramdisk, second):
            output.write(payload)
            output.write(b"\0" * (align(len(payload), page_size) - len(payload)))
        size = output.tell()
        output.flush()
        os.link(output.name, args.output)

    print(f"replaced DTB {len(old_fdt)} -> {len(replacement)} bytes")
    print(f"kernel payload {kernel_size} -> {len(new_kernel)} bytes")
    print(f"wrote {args.output} ({size} bytes)")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("dtb", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--kernel", type=Path, help="replacement kernel without an appended DTB")
    parser.add_argument("--ramdisk", type=Path, help="replacement compressed ramdisk")
    parser.add_argument("--cmdline-from", type=Path, help="copy cmdline fields from a legacy boot image")
    try:
        repack(parser.parse_args())
    except (OSError, ValueError) as error:
        parser.exit(1, f"{error}\n")


if __name__ == "__main__":
    main()
