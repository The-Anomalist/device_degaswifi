#!/usr/bin/env python
"""Host-only regression tests for both Degas release profiles."""
from __future__ import print_function

import os
import shutil
import struct
import tempfile
import unittest

from verify_wifi_dtb_table import CELLULAR, EXPECTED, verify


def padded(data, alignment):
    return data + b"\0" * ((-len(data)) % alignment)


def fixture_fdt(platform, revision, bad_thermal=False):
    names = []
    name_offsets = {}

    def prop(name, value):
        encoded = name.encode("ascii") + b"\0"
        if name not in name_offsets:
            name_offsets[name] = sum(len(item) for item in names)
            names.append(encoded)
        return struct.pack(">III", 3, len(value), name_offsets[name]) + padded(value, 4)

    structure = struct.pack(">I", 1) + b"\0\0\0\0"
    structure += prop("pxa,rev-id", struct.pack(">II", platform, revision))
    structure += struct.pack(">I", 1) + padded(b"battery\0", 4)
    structure += prop("compatible", b"samsung,sec-battery\0")
    for mode in ("event", "normal", "lpm"):
        limits = ((550, 480, 20, 50) if platform == 3912 else
                  (600, 460, -30, 0) if mode == "event" else
                  (540, 460, -50, 30))
        values = dict(zip(("high_threshold", "high_recovery",
                           "low_threshold", "low_recovery"), limits))
        values.update({"highlimit_threshold": 800, "highlimit_recovery": 750})
        if bad_thermal and mode == "normal":
            values["low_threshold"] = -99
        for name in sorted(values):
            structure += prop("battery,temp_" + name + "_" + mode,
                              struct.pack(">i", values[name]))
    structure += struct.pack(">I", 2)
    if platform == 3909:
        for compatible in (b"marvell,cp-heap", b"zinitix,bt532_tsp",
                           b"sx9500-i2c", b"marvell,android-vibrator"):
            structure += struct.pack(">I", 1) + padded(compatible + b"\0", 4)
            structure += prop("compatible", compatible + b"\0")
            structure += struct.pack(">I", 2)
    structure += struct.pack(">II", 2, 9)
    strings = b"".join(names)
    off_structure = 56  # header plus empty reservation map
    off_strings = off_structure + len(structure)
    total = off_strings + len(strings)
    header = struct.pack(">10I", 0xd00dfeed, total, off_structure,
                         off_strings, 40, 17, 16, 0, len(strings), len(structure))
    return header + b"\0" * 16 + structure + strings


def fixture_table(identities=None, bad_thermal=False, mismatch=False):
    identities = sorted(EXPECTED) if identities is None else identities
    offset = 2048
    entries, blobs = [], []
    for index, (platform, revision) in enumerate(identities):
        actual_platform = 3912 if mismatch and index == 0 else platform
        blob = padded(fixture_fdt(actual_platform, revision, bad_thermal), 2048)
        entries.append(struct.pack("<4I", platform, revision, offset, len(blob)))
        blobs.append(blob)
        offset += len(blob)
    table = b"PXA-DT" + struct.pack("<II", 1, len(identities))
    table += b"".join(entries) + struct.pack("<I", 0)
    return padded(table, 2048) + b"".join(blobs)


class UnifiedWifiTests(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.mkdtemp(
            prefix="degas-dt-test-", dir=os.environ.get("DEGAS_TEST_OUTPUT"))
        self.image = os.path.join(self.directory, "dt.img")
        self.config = os.path.join(self.directory, ".config")
        with open(self.config, "w") as stream:
            stream.write("CONFIG_MACH_DEGAS=y\nCONFIG_MRVL_GPU_GALCORE=y\n")

    def tearDown(self):
        shutil.rmtree(self.directory)

    def check(self, data, valid):
        with open(self.image, "wb") as stream:
            stream.write(data)
        if valid:
            self.assertEqual(verify(self.image, self.config), sorted(EXPECTED))
        else:
            with self.assertRaises(ValueError):
                verify(self.image, self.config)

    def test_valid_dual_wifi(self):
        self.check(fixture_table(), True)

    def test_unified_requires_fragment_and_all_ten_boards(self):
        boards = sorted(EXPECTED | CELLULAR)
        with open(self.image, "wb") as stream:
            stream.write(fixture_table(boards))
        with self.assertRaises(ValueError):
            verify(self.image, self.config, "unified")
        with open(self.config, "a") as stream:
            stream.write("CONFIG_VIBRATOR_ANDROID=y\nCONFIG_SENSORS_GRIP_SX9500=y\n"
                         "CONFIG_MRVL_MMP_MODEM=m\nCONFIG_TOUCHSCREEN_BT532=y\n")
        self.assertEqual(verify(self.image, self.config, "unified"), boards)
        with open(self.image, "wb") as stream:
            stream.write(fixture_table())
        with self.assertRaises(ValueError):
            verify(self.image, self.config, "unified")

    def test_nu_only_regression(self):
        self.check(fixture_table([(3912, revision) for revision in (1, 2, 3)]), False)

    def test_3g_entry(self):
        ids = sorted(EXPECTED)
        ids[0] = (3909, 1)
        self.check(fixture_table(ids), False)

    def test_duplicate_entry(self):
        ids = sorted(EXPECTED)
        ids[1] = ids[0]
        self.check(fixture_table(ids), False)

    def test_wrong_root_identity(self):
        self.check(fixture_table(mismatch=True), False)

    def test_changed_thermal_policy(self):
        self.check(fixture_table(bad_thermal=True), False)

    def test_compile_time_usa_override(self):
        with open(self.config, "a") as stream:
            stream.write("CONFIG_MACH_DEGAS_USA=y\n")
        self.check(fixture_table(), False)

    def test_short_image(self):
        self.check(b"PXA-DT", False)


if __name__ == "__main__":
    unittest.main()
