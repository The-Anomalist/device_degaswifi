"""Full OTA only: check the installed partition map before any mount or format."""
import common


# The recovery device name "degas" alone cannot distinguish all variants.
# Check every fixed fstab target, including EFS, without opening block devices.
PREFLIGHT = b'''#!/sbin/sh
check() {
    node=mmcblk0p$1
    [ -b "/dev/block/$node" ] || exit 1
    label=
    while IFS='=' read -r key value; do
        if [ "$key" = PARTNAME ]; then label=$value; fi
    done < "/sys/class/block/$node/uevent" || exit 1
    [ "$label" = "$2" ] || exit 1
    read -r sectors < "/sys/class/block/$node/size" || exit 1
    [ "$sectors" -ge "$3" ] || exit 1
}
check 4 EFS 1
check 9 RECOVERY 24576
check 10 KERNEL 24576
check 14 CACHE 1
check 15 SYSTEM 4343808
check 16 USER 1
exit 0
'''


def FullOTA_Assertions(info):
    common.ZipWriteStr(info.output_zip, "degas-layout.sh", PREFLIGHT)
    info.script.AppendExtra(
        'assert(package_extract_file("degas-layout.sh", "/tmp/degas-layout.sh") && '
        'run_program("/sbin/sh", "/tmp/degas-layout.sh") == "0" || '
        'abort("Unsupported or unreadable Degas partition map. Installation stopped."));')


def IncrementalOTA_Assertions(info):
    raise ValueError("Unified Degas bring-up requires a full OTA")
