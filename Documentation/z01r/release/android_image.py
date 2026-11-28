"""Shared parsing for Z01R legacy Android images and flattened device trees."""

import struct


BOOT_MAGIC = b"ANDROID!"
FDT_MAGIC = b"\xd0\x0d\xfe\xed"


def align(value, alignment):
    return (value + alignment - 1) // alignment * alignment


def read_legacy_boot(image):
    if len(image) < 1632 or image[:8] != BOOT_MAGIC:
        raise ValueError("not a legacy Android boot image")
    fields = struct.unpack_from("<10I", image, 8)
    kernel_size, _, ramdisk_size, _, second_size, _, _, page_size, dt_size, _ = fields
    if not 1632 <= page_size <= len(image) or page_size & (page_size - 1):
        raise ValueError(f"invalid boot image page size: {page_size}")
    if 0 < dt_size < 40:
        raise ValueError("unsupported legacy DT size or boot header version")

    offset = page_size
    sections = []
    for name, size in zip(("kernel", "ramdisk", "second", "DT"),
                          (kernel_size, ramdisk_size, second_size, dt_size)):
        if size and offset + size > len(image):
            raise ValueError(f"{name} section exceeds boot image")
        sections.append((offset, image[offset:offset + size]))
        offset = align(offset + size, page_size)
    return fields, sections


def fdt_size(data, offset=0):
    if len(data) - offset < 40 or not data.startswith(FDT_MAGIC, offset):
        raise ValueError("missing FDT header")
    (_, size, struct_offset, strings_offset, reserve_offset, version,
     last_version, _, strings_size, struct_size) = struct.unpack_from(">10I", data, offset)
    if not (
        40 <= size <= len(data) - offset
        and version >= 16 and last_version <= min(version, 17)
        and 40 <= reserve_offset <= size - 16 and reserve_offset % 8 == 0
        and 40 <= struct_offset <= size - 4 and struct_offset % 4 == 0
        and 40 <= strings_offset <= size - strings_size
        and (version == 16 or 4 <= struct_size <= size - struct_offset)
    ):
        raise ValueError("invalid FDT header")
    return size


def find_fdt_blobs(data):
    position = data.find(FDT_MAGIC)
    while position >= 0:
        try:
            size = fdt_size(data, position)
        except ValueError:
            position = data.find(FDT_MAGIC, position + len(FDT_MAGIC))
            continue
        yield position, data[position:position + size]
        position = data.find(FDT_MAGIC, position + size)
