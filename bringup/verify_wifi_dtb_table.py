#!/usr/bin/env python
"""Reject incomplete Degas DT tables and accidental regional thermal changes.

Compatible with the Android N build host's Python 2.7 and with Python 3.
This reads build outputs only; it never accesses or writes a device.
"""
from __future__ import print_function

import argparse
import struct
import sys


EXPECTED = set((platform, revision) for platform in (3911, 3912)
               for revision in (1, 2, 3))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read_fdt(blob):
    require(len(blob) >= 40, "short FDT header")
    fields = struct.unpack_from(">10I", blob)
    magic, total, structure, strings = fields[:4]
    string_size, structure_size = fields[8:10]
    require(magic == 0xd00dfeed, "invalid FDT magic")
    require(total <= len(blob) and structure + structure_size <= total and
            strings + string_size <= total, "invalid FDT bounds")
    names = blob[strings:strings + string_size]
    position = structure
    stack, nodes, root = [], [], None
    while position + 4 <= structure + structure_size:
        token = struct.unpack_from(">I", blob, position)[0]
        position += 4
        if token == 1:
            end = blob.find(b"\0", position, structure + structure_size)
            require(end >= 0, "unterminated node name")
            position = (end + 4) & ~3
            stack.append({})
        elif token == 2:
            require(stack, "unbalanced FDT end node")
            node = stack.pop()
            nodes.append(node)
            if not stack:
                root = node
        elif token == 3:
            require(stack and position + 8 <= structure + structure_size,
                    "invalid FDT property")
            length, name_offset = struct.unpack_from(">II", blob, position)
            position += 8
            end = names.find(b"\0", name_offset)
            require(0 <= name_offset < len(names) and end >= 0,
                    "invalid property name")
            require(position + length <= structure + structure_size,
                    "property exceeds structure")
            name = names[name_offset:end].decode("ascii")
            require(name not in stack[-1], "duplicate property " + name)
            stack[-1][name] = blob[position:position + length]
            position = (position + length + 3) & ~3
        elif token == 4:
            continue
        elif token == 9:
            require(not stack and root is not None, "unfinished FDT tree")
            return root, nodes
        else:
            raise ValueError("invalid FDT token")
    raise ValueError("missing FDT end token")


def verify_thermal(nodes, platform):
    batteries = [node for node in nodes
                 if b"samsung,sec-battery" in node.get("compatible", b"").split(b"\0")]
    require(len(batteries) == 1, "expected exactly one Samsung battery node")
    battery = batteries[0]
    for mode in ("event", "normal", "lpm"):
        if platform == 3912:
            limits = (550, 480, 20, 50)
        elif mode == "event":
            limits = (600, 460, -30, 0)
        else:
            limits = (540, 460, -50, 30)
        expected = dict(zip(("high_threshold", "high_recovery",
                             "low_threshold", "low_recovery"), limits))
        expected.update({"highlimit_threshold": 800, "highlimit_recovery": 750})
        for name, value in expected.items():
            key = "battery,temp_" + name + "_" + mode
            data = battery.get(key, b"")
            require(len(data) == 4, "missing thermal property " + key)
            require(struct.unpack(">i", data)[0] == value,
                    "unexpected {0} policy: {1}".format(platform, key))


CELLULAR = set((3909, rev) for rev in range(4))


def verify(image, config=None, profile="wifi"):
    expected = {"wifi": EXPECTED, "degas3g": CELLULAR,
                "unified": EXPECTED | CELLULAR}[profile]
    if config:
        with open(config, "r") as stream:
            options = set(line.strip() for line in stream)
        require("CONFIG_MACH_DEGAS=y" in options, "Degas support is disabled")
        require("CONFIG_MACH_DEGAS_USA=y" not in options,
                "USA compile-time battery override is enabled")
        require("CONFIG_MACH_DEGAS_BMW=y" not in options,
                "BMW compile-time battery override is enabled")
        require("CONFIG_MRVL_GPU_GALCORE=y" in options,
                "matched Galcore driver is disabled")
        if profile != "wifi":
            for option in ("CONFIG_VIBRATOR_ANDROID=y", "CONFIG_SENSORS_GRIP_SX9500=y",
                           "CONFIG_MRVL_MMP_MODEM=m", "CONFIG_TOUCHSCREEN_BT532=y"):
                require(option in options, "missing 3G configuration: " + option)
    with open(image, "rb") as stream:
        data = stream.read()
    return verify_table(data, expected)


def verify_table(data, expected):
    require(data[:6] == b"PXA-DT" and len(data) >= 14, "invalid PXA-DT header")
    version, count = struct.unpack_from("<II", data, 6)
    require(version == 1 and count == len(expected), "wrong DT version or board count")
    require(len(data) >= 14 + count * 16 + 4, "short PXA-DT table")
    require(struct.unpack_from("<I", data, 14 + count * 16)[0] == 0,
            "missing PXA-DT table terminator")
    found, regions = set(), []
    for index in range(count):
        platform, revision, offset, size = struct.unpack_from("<4I", data, 14 + index * 16)
        identity = (platform, revision)
        require(identity in expected and identity not in found,
                "unexpected or duplicate platform/revision")
        require(offset % 2048 == 0 and offset >= 2048 and size > 0 and
                offset + size <= len(data), "invalid DTB range")
        require(not any(offset < end and offset + size > start
                        for start, end in regions), "overlapping DTBs")
        root, nodes = read_fdt(data[offset:offset + size])
        require(root.get("pxa,rev-id") == struct.pack(">II", platform, revision),
                "FDT identity differs from PXA-DT index")
        verify_thermal(nodes, platform)
        if platform == 3909:
            devices = set(value for node in nodes
                          for value in node.get("compatible", b"").split(b"\0"))
            require({b"marvell,cp-heap", b"zinitix,bt532_tsp",
                     b"sx9500-i2c", b"marvell,android-vibrator"} <= devices,
                    "incomplete Degas3G hardware description")
        found.add(identity)
        regions.append((offset, offset + size))
    require(found == expected, "missing supported board")
    return sorted(found)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--degas3g", action="store_const", dest="profile", const="degas3g")
    group.add_argument("--unified", action="store_const", dest="profile", const="unified")
    parser.set_defaults(profile="wifi")
    parser.add_argument("--config", help="generated kernel .config")
    parser.add_argument("image", help="PXA-DT image")
    args = parser.parse_args()
    try:
        identities = verify(args.image, args.config, args.profile)
    except (IOError, ValueError, struct.error) as error:
        sys.stderr.write("FAIL: Degas DT validation: {0}\n".format(error))
        return 1
    print("PASS: Degas DTs {0}; thermal profiles preserved".format(identities))
    return 0


if __name__ == "__main__":
    sys.exit(main())
