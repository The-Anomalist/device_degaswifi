# Validation status

This is an Android 7.1.2 bring-up for the SM-T230 and SM-T230NU Wi-Fi tablets,
with a matched Vivante Galcore 5.0.11:31013 kernel/userspace stack. Do not mix
the current userspace with an older Galcore 4.x boot image.

## December 3, 2026 installed-build smoke test

Test device: SM-T230NU; installed kernel **#68**, not the newly built unified
kernel #69. SELinux remained enforcing. No experimental EGL lookup library
was active, no image was flashed, and no data was wiped.

| Check | Observed result |
| --- | --- |
| Native hardware shader/color-matrix readback | 20/20 passed |
| Core program-binary export and cross-process reload | 3 export/reload pairs passed |
| Force-stopped Settings launch | 4/4 completed; first draw 3.126–3.547 s |
| Force-stopped Chrome `about:blank` launch | 4/4 completed; first draw 4.399–5.870 s |
| Settings scrolling | 12 gestures completed; smoothness is not established |
| Wi-Fi + Bluetooth ON | Passed |
| Bluetooth OFF/ON while Wi-Fi ON | Passed |
| Wi-Fi OFF while Bluetooth ON | **Failed**: sd8xxx unload returned EAGAIN after retries |
| Restoration | Wi-Fi/BT both ON, original EGL hash unchanged |

The planned four radio cycles stopped at the first Wi-Fi-off failure; do not
describe them as completed or successful. The driver pins its module while
network interfaces are open, but the exact owner/race behind this observed
EAGAIN still needs targeted investigation.

Evidence was retained on the development host under
`~/Desktop/degas-stability-commit-20261203-050711/`.

This short smoke test is not long-term stability certification. App-launch
lag remains unresolved. SM-T230 runtime boot/charging/peripherals, new unified
image runtime behavior, clean installs, pairing/audio, overnight recurrence,
suspend/resume and camera have not been validated by this pass.

## Build-time checks

The default boot/recovery recipe validates six Wi-Fi and four SM-T231
board/revision entries and the regional thermal profiles. Run the host tests:

    python bringup/test_verify_wifi_dtb_table.py

After generating a full OTA, check its actual installer assertions:

    python bringup/verify_ota_aliases.py --unified /path/to/generated-rom.zip

Omit `--unified` for `DEGAS_UNIFIED_3G=false`. See [the unified build
notes](unified/README.md) for the SM-T231 radio limitations.

## WebView

The Degas product overlay puts the bundled `com.android.webview` first,
followed by Google WebView and Chrome Stable. Nougat honors an existing valid
provider selection first. To switch back, choose Android WebView under
Developer options > WebView implementation. The ROM retains the shared
Lineage provider certificates and does not install Google packages.

Run `bringup/verify_webview.py` against the final file-based OTA as described
in the [unified build notes](unified/README.md). Compare the overlay against
`vendor/cm/overlay/common/frameworks/base/core/res/res/xml/config_webview_packages.xml`
when syncing provider changes. Recheck real rendering after any APK update.
Chromium 119 is obsolete; provider selection does not supply security patches.

## Unshipped diagnostics

The EGL lookup optimization remains audit-only. Native measurements were
promising, but its app-level test routes failed. Those diagnostic libraries,
temporary wrappers, backups and logs are not production changes and must not
be included in released builds.
