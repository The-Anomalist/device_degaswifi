# Unified Wi-Fi kernel

This page covers the optional `DEGAS_UNIFIED_3G=false` profile.
See [the three-model build](unified/README.md) for the default.
The Wi-Fi-only `aosp_degaswifi` product uses one kernel configuration:
`pxa1088_degaswifi_defconfig`.

Supported boot-image platform IDs are:

| Model | PXA platform | Board revisions |
| --- | --- | --- |
| SM-T230 | 3911 | 1, 2, 3 |
| SM-T230NU | 3912 | 1, 2, 3 |

The bootloader chooses the matching device tree from the same `boot.img`.
Both ROM and recovery use the same six-entry Wi-Fi table. Do not package the
unrelated 3909/3G trees or infer SM-T231 support.

The generated OTA updater-script accepts the legacy recovery identifiers `degas`
and `degaswifi`, as well as `SM-T230` and `SM-T230NU`. This is controlled by
`TARGET_OTA_ASSERT_DEVICE` in `BoardConfig.mk`, not by editing each released ZIP.
The `degas` alias does not expand hardware support beyond the Wi-Fi models above.

## Regional behavior

Do not enable `CONFIG_MACH_DEGAS_USA` in the shared configuration: its battery
parser override would apply the NU charging-temperature policy to every board.
The NU DTS files instead contain the same limits that the working NU kernel
previously selected in C. EUR trees retain their existing values. Other hardware
differences, such as IR pinmux, remain in the separate board trees.

The historic EUR/USA defconfigs remain as reference/legacy build inputs; the
normal product does not switch between them. Make future common-kernel changes
in `pxa1088_degaswifi_defconfig`.

The legacy Android model/fingerprint remain unchanged for userspace compatibility,
as in the November 17 build. They do not select the kernel's board topology.

## Build and release checks

The boot recipe explicitly stages only the six Wi-Fi trees and runs
`bringup/verify_wifi_dtb_table.py`. It rejects missing/duplicate board IDs, mismatched
FDT identities, 3G entries, invalid ranges, compile-time regional overrides and
unexpected regional thermal limits.

Keep the current Galcore 5.x kernel/userspace pair. Do not mix an older 4.x boot
image with the current graphics libraries.

A successful build or DT check is not a runtime boot test. SM-T230 boot,
charging and peripherals still require validation by a tester with that model.
Never require a data wipe just to replace a correctly matched boot image.
