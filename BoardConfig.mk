# Copyright (C) 2014-2025 The-Anomalist
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#

# Temporarily skip generating OTA public keys so we don't need dumpkey.jar
PRODUCT_OTA_PUBLIC_KEYS :=

TARGET_SPECIFIC_HEADER_PATH := device/samsung/degaswifi/include

# --- Build knobs / bring-up helpers ---
BUILD_BROKEN_DUP_RULES := true
BUILD_BROKEN_ELF_PREBUILT_PRODUCT_COPY_FILES := true
BUILD_BROKEN_ENFORCE_SYSPROP_OWNER := true
BUILD_BROKEN_VENDOR_PROPERTY_NAMESPACE := true
WITH_ADDRESS_SANITIZER := false
USE_CLANG_PLATFORM_BUILD := false
## TARGET_NO_BOOTANIMATION := true


# MRVL hardware
BOARD_USES_MRVL_HARDWARE := true
MRVL_ION := true

# Architecture
TARGET_ARCH := arm
TARGET_ARCH_VARIANT := armv7-a-neon
TARGET_CPU_VARIANT := cortex-a9
TARGET_BOARD_PLATFORM := mrvl
# Marvell PXA1088 SoC — enable platform-specific module discovery
TARGET_SOC := pxa1088
TARGET_CPU_ABI := armeabi-v7a
TARGET_CPU_ABI2 := armeabi
TARGET_CPU_SMP := true



# Force Clang for all TARGET (device) code on Nougat
TARGET_BUILD_USE_CLANG := true
USE_CLANG_PLATFORM_BUILD := true

# Make sure LLVM triple is set (helps some modules on N)
LLVM_TRIPLE := arm-linux-androideabi
TARGET_KERNEL_SOURCE := kernel/samsung/degaswifi
# One kernel; the bootloader selects the board and regional thermal data.
TARGET_KERNEL_CONFIG := pxa1088_degaswifi_defconfig
KERNEL_TOOLCHAIN := $(ANDROID_BUILD_TOP)/prebuilts/gcc/linux-x86/arm/arm-eabi-4.8/bin
TARGET_KERNEL_CROSS_COMPILE_PREFIX := arm-eabi-

# Samsung's libacm blob uses MD5 symbols without declaring libcrypto.so.
# Load libcrypto only when the linker loads that exact legacy blob.
LINKER_FORCED_SHIM_LIBS := /system/lib/libacm.so|libcrypto.so

# Boot / mkbootimg (PXA1088)
BOARD_CUSTOM_BOOTIMG_MK := device/samsung/degaswifi/mkbootimg.mk
BOARD_KERNEL_BASE := 0x10000000
BOARD_PAGE_SIZE := 2048
BOARD_KERNEL_OFFSET := 0x00008000     # => 0x10008000
BOARD_RAMDISK_OFFSET := 0x01000000    # => 0x11000000
BOARD_SECOND_OFFSET := 0x00f00000     # => 0x10f00000
BOARD_TAGS_OFFSET := 0x00000100       # => 0x10000100
# Keep cmdline minimal; bootloader typically appends device-specific args
BOARD_KERNEL_CMDLINE := console=ttyS0,115200n8 androidboot.hardware=pxa1088

# No bootloader/radio images
TARGET_NO_BOOTLOADER := true
TARGET_NO_RADIOIMAGE := true

# Default to all three tablets, including when the build environment is fresh.
DEGAS_UNIFIED_3G ?= true
ifneq ($(DEGAS_UNIFIED_3G),true)
ifneq ($(DEGAS_UNIFIED_3G),false)
$(error DEGAS_UNIFIED_3G must be true or false)
endif
endif
TARGET_OTA_ASSERT_DEVICE := degas,degaswifi,SM-T230,SM-T230NU
ifeq ($(DEGAS_UNIFIED_3G),true)
TARGET_KERNEL_ADDITIONAL_CONFIG := pxa1088_degas3g_nougat.config
TARGET_OTA_ASSERT_DEVICE := $(TARGET_OTA_ASSERT_DEVICE),degas3g,SM-T231
TARGET_RELEASETOOLS_EXTENSIONS := device/samsung/degaswifi/unified
endif

# Avoid compiling the entire boot class path on a cold tablet. Retain the
# original dex files so ART can regenerate the image if necessary.
ifeq ($(HOST_OS),linux)
WITH_DEXPREOPT ?= true
WITH_DEXPREOPT_BOOT_IMG_ONLY ?= true
WITH_DEXPREOPT_PIC ?= true
DEX_PREOPT_DEFAULT ?= nostripping
endif

# Use file-based OTA zips
BLOCK_BASED_OTA := false

# Audio
BOARD_USES_ALSA_AUDIO := true

# Bluetooth
BOARD_BLUETOOTH_BDROID_BUILDCFG_INCLUDE_DIR := device/samsung/degaswifi/bluetooth
BOARD_HAVE_BLUETOOTH := true
BOARD_HAVE_BLUETOOTH_MRVL := true
MRVL_WIRELESS_DAEMON_API := true

# Nougat init reads one byte from this path in addition to ro.bootmode.
# sec_battery exposes '1' only for a low-power charging boot.
BOARD_CHARGING_MODE_BOOTING_LPM := /sys/class/power_supply/battery/batt_lp_charging

# WebView
PRODUCT_PREBUILT_WEBVIEWCHROMIUM := yes

# CM/Lineage/AOSP hardware class (custom)
BOARD_HARDWARE_CLASS := device/samsung/degaswifi/aosphw

# Graphics
BOARD_HAVE_PIXEL_FORMAT_INFO := true
NUM_FRAMEBUFFER_SURFACE_BUFFERS := 3
USE_OPENGL_RENDERER := true
ENABLE_HWC_GC_PATH := true

# Partitions
TARGET_USERIMAGES_USE_EXT4 := true
BOARD_BOOTIMAGE_PARTITION_SIZE := 12582912
BOARD_RECOVERYIMAGE_PARTITION_SIZE := 12582912
BOARD_SYSTEMIMAGE_PARTITION_SIZE := 2224029696
BOARD_USERDATAIMAGE_PARTITION_SIZE := 5230297088
BOARD_FLASH_BLOCK_SIZE := 131072
BOARD_UMS_LUNFILE := "/sys/class/android_usb/f_mass_storage/lun0/file"

# Recovery
TARGET_RECOVERY_FSTAB := device/samsung/degaswifi/rootdir/fstab.pxa1088
BOARD_HAS_DOWNLOAD_MODE := true
SINGULARITY_RECOVERY := true
# TARGET_PLATFORM_DEVICE_BASE := /devices/soc.2/

ifeq ($(WITH_TWRP),true)
TARGET_RECOVERY_FSTAB := device/samsung/degaswifi/recovery.twrp.fstab
TW_THEME := portrait_hdpi
TW_DEVICE_VERSION := Singularity-SM-T230-SM-T230NU
TW_HAS_DOWNLOAD_MODE := true
TW_EXCLUDE_MTP := true
TW_EXCLUDE_DEFAULT_USB_INIT := true
TW_EXCLUDE_SUPERSU := true
TW_EXCLUDE_ENCRYPTED_BACKUPS := true
BOARD_HAS_NO_REAL_SDCARD := true
RECOVERY_SDCARD_ON_DATA := true
endif

# Vold
BOARD_VOLD_EMMC_SHARES_DEV_MAJOR := true
TARGET_USE_CUSTOM_LUN_FILE_PATH := "/sys/class/android_usb/f_mass_storage/lun%d/file"

# Legacy MMAP for pre-lollipop blobs
BOARD_USES_LEGACY_MMAP := true

# SELinux
include vendor/cm/build/core/config.mk
include vendor/cm/sepolicy/sepolicy.mk

BOARD_SEPOLICY_DIRS += \
    device/samsung/degaswifi/sepolicy
# Keep only if it actually contains .te/context files
BOARD_SEPOLICY_DIRS += \
    device/samsung/degaswifi/sepolicy-custom
SELINUX_FC := device/samsung/degaswifi/sepolicy/file_contexts
# SELINUX_IGNORE_NEVERALLOWS := true
BOARD_SEPOLICY_VERS := 25.0

# Temporary PXA1088 bring-up: disable ADB authentication
# Development builds only
ifeq ($(TARGET_BUILD_VARIANT),userdebug)
ADDITIONAL_DEFAULT_PROPERTIES := $(filter-out ro.adb.secure=%,$(ADDITIONAL_DEFAULT_PROPERTIES))
ADDITIONAL_DEFAULT_PROPERTIES += ro.adb.secure=0
endif

# Wi-Fi (align with sd8887 kernel modules)
BOARD_HAVE_MARVELL_WIFI := true
BOARD_WLAN_VENDOR := MRVL
WIFI_DRIVER_MODULE_PATH := "/system/lib/modules/sd8xxx.ko"
WIFI_DRIVER_MODULE_NAME := "sd8xxx"
WIFI_DRIVER_MODULE_ARG := "cfg80211_wext=12 sta_name=wlan uap_name=wlan wfd_name=p2p fw_name=mrvl/sd8887_uapsta.bin"
WIFI_DRIVER_FW_PATH_PARAM := "/sys/module/sd8xxx/parameters/fw_name"
WIFI_DRIVER_FW_PATH_STA := "/system/etc/firmware/mrvl/sd8887_uapsta.bin"
WIFI_DRIVER_FW_PATH_AP  := "/system/etc/firmware/mrvl/sd8887_uapsta.bin"
WIFI_DRIVER_FW_PATH_P2P := "/system/etc/firmware/mrvl/sd8887_uapsta.bin"
WIFI_EXT_MODULE_PATH := "/system/lib/modules/mlan.ko"
WIFI_EXT_MODULE_NAME := "mlan"
WIFI_EXT_MODULE_ARG := ""
MRVL_WIRELESS_DAEMON_API := true

# Avoid unreliable MMC erase/discard during recovery formatting.
BOARD_SUPPRESS_EMMC_WIPE := true

BOARD_WLAN_DEVICE := mrvl

BOARD_WPA_SUPPLICANT_DRIVER := NL80211

BOARD_HOSTAPD_DRIVER := NL80211

WPA_SUPPLICANT_VERSION := VER_0_8_X

# Use the proprietary Marvell audio policy HAL
USE_LEGACY_AUDIO_POLICY := 1

# Experimental Vivante Galcore 5.x graphics stack
include device/samsung/degaswifi/graphics-stack.mk

ifeq ($(TARGET_DEGAS_GALCORE_VERSION),5x)
LINKER_FORCED_SHIM_LIBS := $(LINKER_FORCED_SHIM_LIBS):/system/lib/hw/gralloc.mrvl.so|libdegas_fb_compat.so
endif
