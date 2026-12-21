# Experimental three-model full OTA

The normal `aosp_degaswifi-userdebug` build now defaults to the full
SM-T230, SM-T230NU and SM-T231 package. Set `DEGAS_UNIFIED_3G=false`
only for a Wi-Fi-only build. Use a separate clean output directory when
switching profiles to avoid mixing generated configs and boot images.

The unified profile adds four 3909 DTBs to 3911/3912, enables the vibrator
and SX9500 in the shared kernel, and accepts `degas3g` and `SM-T231`.
Validate the final file from the Android tree:

```
python3 -B device/samsung/degaswifi/bringup/verify_ota_aliases.py --unified path/to/rom.zip
python3 -B device/samsung/degaswifi/bringup/verify_webview.py --aapt out/host/linux-x86/bin/aapt path/to/rom.zip
```

The installer needs recovery `/sbin/sh` and readable partition uevents.
If the layout check fails, collect the labels and sizes below. Do not
remove the check. The existing fixed fstab and installer must agree.

```
adb shell 'for i in 4 9 10 14 15 16; do cat /sys/class/block/mmcblk0p$i/uevent /sys/class/block/mmcblk0p$i/size; done'
adb shell 'getprop ro.product.device; getprop ro.build.product; getprop ro.product.model'
```

Reference tables with the same ten platform/revision pairs:
[TeamWin](https://github.com/TeamWin/android_device_samsung_degas/blob/b007d17d17cb0d7c4dd69c36d1218b0098208855/dt.img)
and [degas3g](https://github.com/mikalv/android_device_samsung_degas3g/blob/c52e8ec1027531c79ca4fd1a02a622ca2a919d5c/rootdir/boot.img-dt).
Their fstabs use partition labels, not proof of partition numbers.

The first SM-T231 test target is boot, display, touch, charging, Wi-Fi,
vibration and sensors. Android still uses the Wi-Fi product identity and
`ro.radio.noril=yes`. SIM, voice, SMS and mobile data require separate
Marvell RIL and modem integration. Do not use MODEM/NVM presence to
identify cellular hardware: both partitions exist on SM-T230NU too.

For a stalled debug boot, use recovery to copy `/data/misc/logd/degas-boot`
and, if present, `degas-boot.1` before retrying. These files contain selected
boot event timestamps, with one 64 KiB rotation. Recording stops at
`sys.boot_completed=1`. Repeated preload or system-run events suggest a
restart; package scan and screen-enable events distinguish later stages.
An absent file can also mean that `/data` or logging was unavailable.
