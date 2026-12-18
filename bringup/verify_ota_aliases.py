#!/usr/bin/env python
"""Check Degas recovery aliases, installer preflight and packaged board IDs."""
from __future__ import print_function

import argparse
import os
import re
import struct
import sys
import zipfile

import verify_wifi_dtb_table as dt

EXPECTED = set(("degas", "degaswifi", "SM-T230", "SM-T230NU"))


def verify_script(script, expected=EXPECTED):
    for prop in ("ro.product.device", "ro.build.product"):
        pattern = r'getprop\("' + re.escape(prop) + r'"\)\s*==\s*"([^"]+)"'
        actual = set(re.findall(pattern, script))
        if actual != expected:
            raise ValueError("unexpected {0} aliases: {1}".format(prop, sorted(actual)))


def verify_boot(boot, unified):
    # Samsung PXA header: DT size precedes tags address and page size.
    header = struct.unpack_from("<8s10I", boot)
    page = header[10]
    if header[0] != b"ANDROID!" or page != 2048 or len(boot) > 12582912:
        raise ValueError("invalid Degas boot image")
    start = page + sum(((header[i] + page - 1) // page) * page for i in (1, 3, 5))
    dt.verify_table(boot[start:start + header[7]],
                    dt.EXPECTED | dt.CELLULAR if unified else dt.EXPECTED)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--unified", action="store_true", help="require all three models")
    parser.add_argument("zip", nargs="?", help="generated full OTA ZIP")
    args = parser.parse_args()
    board = os.path.join(os.path.dirname(os.path.dirname(
        os.path.abspath(__file__))), "BoardConfig.mk")
    with open(board) as stream:
        config = stream.read()
    values = re.findall(r"^TARGET_OTA_ASSERT_DEVICE\s*:=\s*(\S+)\s*$", config, re.M)
    if not values or set(values[0].split(",")) != EXPECTED:
        raise ValueError("BoardConfig.mk must persist all four Wi-Fi identifiers")
    if values[1:] != ["$(TARGET_OTA_ASSERT_DEVICE),degas3g,SM-T231"]:
        raise ValueError("unexpected unified alias override")
    expected = EXPECTED | {"degas3g", "SM-T231"} if args.unified else EXPECTED
    if args.zip:
        with zipfile.ZipFile(args.zip) as archive:
            script = archive.read("META-INF/com/google/android/updater-script").decode("utf-8")
            verify_script(script, expected)
            verify_boot(archive.read("boot.img"), args.unified)
            if args.unified:
                archive.getinfo("degas-layout.sh")
                guard = 'run_program("/sbin/sh", "/tmp/degas-layout.sh") == "0"'
                if guard not in script or "/dev/block/" in script.split(guard)[0]:
                    raise ValueError("missing or late partition preflight")
    print("PASS: Degas OTA aliases {0}".format(sorted(expected)))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (IOError, ValueError, KeyError, struct.error, zipfile.BadZipfile) as error:
        sys.stderr.write("FAIL: OTA alias validation: {0}\n".format(error))
        sys.exit(1)
