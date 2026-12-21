#!/usr/bin/env python3
"""Host checks for the Degas WebView overlay and its OTA validator."""
from io import BytesIO
from pathlib import Path
import unittest
import xml.etree.ElementTree as ET
import zipfile

from verify_webview import CONFIG, LIBRARY, PROVIDER, check_library, check_policy


def library_fixture(compression=zipfile.ZIP_STORED, padding=True, machine=40):
    stream = BytesIO()
    with zipfile.ZipFile(stream, "w", compression) as apk:
        if padding:
            apk.writestr("pad", b"x" * (4096 - 33 - 30 - len(LIBRARY)),
                         compress_type=zipfile.ZIP_STORED)
        apk.writestr(LIBRARY, b"\x7fELF\x01\x01\x01" + b"\0" * 9 +
                     b"\x03\x00" + bytes([machine, 0]))
    return zipfile.ZipFile(stream)


class WebViewTests(unittest.TestCase):
    def test_overlay_preserves_lineage_providers(self):
        device = Path(__file__).resolve().parent.parent
        resource = Path("frameworks/base/core/res") / CONFIG
        common = device.parents[2] / "vendor/cm/overlay/common" / resource
        if not common.is_file():
            self.skipTest("needs the Lineage source checkout")
        actual = ET.parse(device / "webview-overlay" / resource).getroot()
        expected = ET.parse(common).getroot()
        self.assertEqual(actual[0].get("packageName"), PROVIDER)
        self.assertEqual(actual[0].get("availableByDefault"), "true")
        self.assertCountEqual([ET.tostring(p).strip() for p in actual],
                              [ET.tostring(p).strip() for p in expected])

    def test_first_default(self):
        def provider(name):
            return ('E: webviewprovider (line=1)\n  A: packageName="%s"\n'
                    '  A: availableByDefault=(type 0x12)0xffffffff\n') % name
        chrome = provider("com.android.chrome")
        bundled = provider(PROVIDER)
        check_policy(bundled + chrome)
        for tree in ("", chrome + bundled, bundled.replace("0xffffffff", "0x0")):
            with self.assertRaises(ValueError):
                check_policy(tree)

    def test_native_library(self):
        with library_fixture() as apk:
            check_library(apk)
        for options in ({"compression": zipfile.ZIP_DEFLATED},
                        {"padding": False}, {"machine": 183}):
            with library_fixture(**options) as apk, self.assertRaises(ValueError):
                check_library(apk)


if __name__ == "__main__":
    unittest.main()
