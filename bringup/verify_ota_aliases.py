#!/usr/bin/env python
"""Check persistent Wi-Fi recovery aliases and an optional generated OTA ZIP."""
from __future__ import print_function

import argparse
import os
import re
import sys
import zipfile


EXPECTED = set(("degas", "degaswifi", "SM-T230", "SM-T230NU"))


def verify_script(script):
    for prop in ("ro.product.device", "ro.build.product"):
        pattern = r'getprop\("' + re.escape(prop) + r'"\)\s*==\s*"([^"]+)"'
        actual = set(re.findall(pattern, script))
        if actual != EXPECTED:
            raise ValueError("unexpected {0} aliases: {1}".format(prop, sorted(actual)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("zip", nargs="?", help="generated full OTA ZIP")
    args = parser.parse_args()
    board = os.path.join(os.path.dirname(os.path.dirname(
        os.path.abspath(__file__))), "BoardConfig.mk")
    with open(board) as stream:
        config = stream.read()
    values = re.findall(r"^TARGET_OTA_ASSERT_DEVICE\s*:=\s*(\S+)\s*$", config, re.M)
    if len(values) != 1 or set(values[0].split(",")) != EXPECTED:
        raise ValueError("BoardConfig.mk must persist all four Wi-Fi identifiers")
    if args.zip:
        with zipfile.ZipFile(args.zip) as archive:
            script = archive.read("META-INF/com/google/android/updater-script").decode("utf-8")
        verify_script(script)
    print("PASS: persistent degas/degaswifi and SM-T230/SM-T230NU OTA aliases")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (IOError, ValueError, KeyError, zipfile.BadZipfile) as error:
        sys.stderr.write("FAIL: OTA alias validation: {0}\n".format(error))
        sys.exit(1)
