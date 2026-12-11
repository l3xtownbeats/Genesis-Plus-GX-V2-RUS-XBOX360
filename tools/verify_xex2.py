#!/usr/bin/env python3
"""Structural sanity checks for the native Xbox 360 XEX2/PE32 container."""
from __future__ import annotations

import struct
import sys
from pathlib import Path


class XexError(Exception):
    pass


def u16le(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 2 > len(data):
        raise XexError(f"truncated 16-bit field at 0x{offset:X}")
    return struct.unpack_from("<H", data, offset)[0]


def u32le(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 4 > len(data):
        raise XexError(f"truncated 32-bit field at 0x{offset:X}")
    return struct.unpack_from("<I", data, offset)[0]


def u32be(data: bytes, offset: int) -> int:
    if offset < 0 or offset + 4 > len(data):
        raise XexError(f"truncated 32-bit field at 0x{offset:X}")
    return struct.unpack_from(">I", data, offset)[0]


def verify(path: Path) -> None:
    data = path.read_bytes()
    size = len(data)
    if size < 0x40:
        raise XexError("file is too small to contain an XEX2 header")
    if data[:4] != b"XEX2":
        raise XexError("missing XEX2 magic")

    pe_offset = u32be(data, 0x08)
    security_offset = u32be(data, 0x10)
    optional_count = u32be(data, 0x14)
    optional_end = 0x18 + optional_count * 8
    if optional_count == 0 or optional_count > 0x100:
        raise XexError(f"implausible optional-header count: {optional_count}")
    if optional_end > size or optional_end > pe_offset:
        raise XexError("XEX optional-header table overlaps the PE image or file end")
    if security_offset < 0x18 or security_offset + 4 > size:
        raise XexError("security-info offset is outside the file")
    if pe_offset < optional_end or pe_offset + 0x40 > size:
        raise XexError("embedded PE image offset is outside the file")
    if data[pe_offset:pe_offset + 2] != b"MZ":
        raise XexError("embedded PE image has no DOS MZ signature")

    pe_header_rel = u32le(data, pe_offset + 0x3C)
    pe_header = pe_offset + pe_header_rel
    if pe_header_rel < 0x40 or pe_header + 24 > size:
        raise XexError("embedded PE header offset is invalid")
    if data[pe_header:pe_header + 4] != bytes((0x50, 0x45, 0, 0)):
        raise XexError("embedded PE signature is missing")

    machine = u16le(data, pe_header + 4)
    section_count = u16le(data, pe_header + 6)
    optional_size = u16le(data, pe_header + 20)
    if machine != 0x01F2:
        raise XexError(f"unexpected PE machine 0x{machine:04X}; expected PowerPC 0x01F2")
    if section_count == 0 or section_count > 96:
        raise XexError(f"implausible PE section count: {section_count}")
    optional_header = pe_header + 24
    if optional_size < 2 or optional_header + optional_size > size:
        raise XexError("PE optional header is truncated")
    if u16le(data, optional_header) != 0x010B:
        raise XexError("embedded PE is not PE32")
    section_table_end = optional_header + optional_size + section_count * 40
    if section_table_end > size:
        raise XexError("PE section table is truncated")

    keys = [u32be(data, 0x18 + i * 8) for i in range(optional_count)]
    if len(keys) != len(set(keys)):
        raise XexError("duplicate XEX optional-header keys")

    print(
        "PASS: XEX2 container, embedded PowerPC PE32 headers, "
        f"{section_count} PE sections, {optional_count} XEX optional headers; "
        f"{size} bytes"
    )


if __name__ == "__main__":
    try:
        if len(sys.argv) != 2:
            raise XexError("usage: verify_xex2.py <file.xex>")
        verify(Path(sys.argv[1]))
    except (OSError, XexError, struct.error) as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)