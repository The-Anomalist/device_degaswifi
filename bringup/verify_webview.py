#!/usr/bin/env python3
"""Check the WebView selected by a full Degas OTA, including compiled overlays."""
import argparse
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile
import zipfile

PROVIDER = "com.android.webview"
LIBRARY = "lib/armeabi-v7a/libwebviewchromium.so"
CONFIG = "res/xml/config_webview_packages.xml"


def check_policy(tree):
    # Nougat takes the first available default unless the user chose one.
    for provider in re.split(r"^\s*E: webviewprovider\b", tree, flags=re.M)[1:]:
        if not re.search(r'availableByDefault=.*(?:0xffffffff|"true")', provider):
            continue
        if 'packageName="%s"' % PROVIDER in provider:
            return
        break
    raise ValueError("bundled WebView is not the first default in framework-res")


def check_library(apk):
    info = apk.getinfo(LIBRARY)
    if info.compress_type != zipfile.ZIP_STORED:
        raise ValueError("WebView native library is compressed")
    # ZIP local and central extra fields can differ after zipalign.
    apk.fp.seek(info.header_offset + 26)
    name, extra = struct.unpack("<HH", apk.fp.read(4))
    if (info.header_offset + 30 + name + extra) % 4096:
        raise ValueError("WebView native library is not page aligned")
    with apk.open(info) as lib:
        elf = lib.read(20)
        if elf[:7] != b"\x7fELF\x01\x01\x01" or elf[16:] != b"\x03\x00\x28\x00":
            raise ValueError("WebView requires a 32-bit ARM shared object")


def verify(rom, aapt):
    def dump(apk, resource):
        return subprocess.check_output(
            [aapt, "dump", "xmltree", str(apk), resource], text=True)

    with zipfile.ZipFile(rom) as ota, tempfile.TemporaryDirectory() as temp:
        for component in ("etc/permissions/android.software.webview.xml",
                          "lib/libwebviewchromium_loader.so",
                          "lib/libwebviewchromium_plat_support.so"):
            if not ota.getinfo("system/" + component).file_size:
                raise ValueError("empty " + component)
        framework = ota.extract("system/framework/framework-res.apk", temp)
        check_policy(dump(framework, CONFIG))
        path = ota.extract("system/app/webview/webview.apk", temp)
        manifest = dump(path, "AndroidManifest.xml")
        sdk = re.search(r":minSdkVersion.*?\)\s*=\s*\(type \w+\)(0x\w+)", manifest)
        if not sdk or int(sdk.group(1), 16) > 25:
            raise ValueError("WebView must support Android 7.1 (API 25)")
        if ('package="' + PROVIDER + '"') not in manifest or not re.search(
                r':name[^=\n]*="com\.android\.webview\.WebViewLibrary"[^\n]*\n'
                r'\s*A: [^\n]*:value[^=\n]*="libwebviewchromium\.so"', manifest):
            raise ValueError("wrong WebView package or native library metadata")
        with zipfile.ZipFile(path) as apk:
            check_library(apk)
            if apk.testzip() is not None:
                raise ValueError("WebView APK CRC failure")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--aapt", default=shutil.which("aapt") or "out/host/linux-x86/bin/aapt")
    args = parser.parse_args()
    try:
        verify(args.rom, args.aapt)
    except (OSError, KeyError, ValueError, struct.error, zipfile.BadZipFile,
            subprocess.CalledProcessError) as error:
        parser.exit(1, "FAIL: WebView: %s\n" % error)
    print("PASS: standalone WebView first, minSdk <= 25, page-aligned ARM library")
