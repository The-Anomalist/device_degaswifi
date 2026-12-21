#
# Copyright (C) 2014 The CyanogenMod Project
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

# LineageOS home launcher
include device/samsung/degaswifi/graphics-stack.mk

PRODUCT_PACKAGES += \
    Trebuchet

# The exact Galcore5 donor uses the explicitly selected 96-byte framebuffer ABI.
ifeq ($(TARGET_DEGAS_GALCORE_VERSION),5x)
PRODUCT_PACKAGES += gralloc.mrvl power.pxa1088
else
PRODUCT_COPY_FILES += \
    vendor/samsung/degaswifi/proprietary/system/lib/hw/gralloc.mrvl.so:system/lib/hw/gralloc.mrvl.so
endif

# Software decoders selected by the generated Nougat codec inventory.
PRODUCT_PACKAGES += \
    libstagefright_soft_opusdec \
    libstagefright_soft_aacdec \
    libstagefright_soft_avcdec

# Controlled bring-up diagnostics. Nothing runs automatically at boot.
PRODUCT_PACKAGES += \
    degas_audio_probe \
    degas_media_probe \
    degas_media_codecs \
    degas_egl_probe \
    tinyplay \
    tinycap \
    tinymix \
    tinypcminfo

# Marvell SD8887 wireless management
PRODUCT_PACKAGES += \
    MarvellWirelessDaemon

# Singularity Galaxy Tab 4 boot animation
PRODUCT_COPY_FILES += \
    device/samsung/degaswifi/bootanimation/bootanimation.zip:system/media/bootanimation.zip

# Overlays
DEVICE_PACKAGE_OVERLAYS += device/samsung/degaswifi/overlay

# Product overlays precede the shared Lineage device overlays. Prefer the
# bundled WebView even when a browser is installed during initial setup.
PRODUCT_PACKAGE_OVERLAYS += device/samsung/degaswifi/webview-overlay

# Hardware permissions
PRODUCT_COPY_FILES += \
    frameworks/native/data/etc/android.hardware.bluetooth.xml:system/etc/permissions/android.hardware.bluetooth.xml \
    frameworks/native/data/etc/android.hardware.bluetooth_le.xml:system/etc/permissions/android.hardware.bluetooth_le.xml \
    frameworks/native/data/etc/android.hardware.camera.xml:system/etc/permissions/android.hardware.camera.xml \
    frameworks/native/data/etc/android.hardware.camera.front.xml:system/etc/permissions/android.hardware.camera.front.xml \
    frameworks/native/data/etc/android.hardware.location.gps.xml:system/etc/permissions/android.hardware.location.gps.xml \
    frameworks/native/data/etc/android.hardware.sensor.gyroscope.xml:system/etc/permissions/android.hardware.sensor.gyroscope.xml \
    frameworks/native/data/etc/android.hardware.sensor.light.xml:system/etc/permissions/android.hardware.sensor.light.xml \
    frameworks/native/data/etc/android.hardware.sensor.proximity.xml:system/etc/permissions/android.hardware.sensor.proximity.xml \
    frameworks/native/data/etc/android.software.sip.voip.xml:system/etc/permissions/android.software.sip.voip.xml \
    frameworks/native/data/etc/android.hardware.sensor.accelerometer.xml:system/etc/permissions/android.hardware.sensor.accelerometer.xml \
    frameworks/native/data/etc/android.hardware.sensor.compass.xml:system/etc/permissions/android.hardware.sensor.compass.xml \
    frameworks/native/data/etc/android.hardware.touchscreen.multitouch.jazzhand.xml:system/etc/permissions/android.hardware.touchscreen.multitouch.jazzhand.xml \
    frameworks/native/data/etc/android.hardware.usb.accessory.xml:system/etc/permissions/android.hardware.usb.accessory.xml \
    frameworks/native/data/etc/android.hardware.usb.host.xml:system/etc/permissions/android.hardware.usb.host.xml \
    frameworks/native/data/etc/android.hardware.wifi.xml:system/etc/permissions/android.hardware.wifi.xml \
    frameworks/native/data/etc/android.hardware.wifi.direct.xml:system/etc/permissions/android.hardware.wifi.direct.xml \
    frameworks/native/data/etc/handheld_core_hardware.xml:system/etc/permissions/handheld_core_hardware.xml \
    frameworks/native/data/etc/tablet_core_hardware.xml:system/etc/permissions/tablet_core_hardware.xml

PRODUCT_CHARACTERISTICS := tablet

# Enable higher-res drawables while keeping mdpi as primary source
PRODUCT_AAPT_CONFIG := large mdpi hdpi xhdpi
PRODUCT_AAPT_PREF_CONFIG := mdpi
# Charger
PRODUCT_PACKAGES += \
    charger \
    charger_res_images

# Marvell audio_policy.conf delegates Bluetooth media to the A2DP HAL.
PRODUCT_PACKAGES += \
    audio.a2dp.default

# Net
PRODUCT_PACKAGES += \
    libnetcmdiface

# IR
PRODUCT_PACKAGES += \
    consumerir.mrvl

# Ramdisk
PRODUCT_COPY_FILES += \
    device/samsung/degaswifi/rootdir/fstab.pxa1088:root/fstab.pxa1088 \
    device/samsung/degaswifi/rootdir/init_bsp.pxa1088.rc:root/init_bsp.pxa1088.rc \
    device/samsung/degaswifi/rootdir/init.pxa1088.rc:root/init.pxa1088.rc \
    device/samsung/degaswifi/rootdir/init.pxa1088.sensor.rc:root/init.pxa1088.sensor.rc \
    device/samsung/degaswifi/rootdir/init.pxa1088.usb.rc:root/init.pxa1088.usb.rc \
    device/samsung/degaswifi/rootdir/init_bsp.pxa1088.tel.rc:root/init_bsp.pxa1088.tel.rc \
    device/samsung/degaswifi/rootdir/init.pxa1088.security.rc:root/init.pxa1088.security.rc \
    device/samsung/degaswifi/rootdir/init.pxa1088.tel.rc:root/init.pxa1088.tel.rc \
    device/samsung/degaswifi/rootdir/init.wifi.rc:root/init.wifi.rc \
    device/samsung/degaswifi/rootdir/ueventd.pxa1088.rc:root/ueventd.pxa1088.rc

# Global definitions required by the legacy Marvell libasound/HAL.
PRODUCT_COPY_FILES += \
    device/samsung/degaswifi/configs/alsa.conf:system/usr/share/alsa/alsa.conf

# Wi-Fi supplicant overlays
PRODUCT_COPY_FILES += \
    device/samsung/degaswifi/configs/wpa_supplicant_overlay.conf:system/etc/wifi/wpa_supplicant_overlay.conf \
    device/samsung/degaswifi/configs/p2p_supplicant_overlay.conf:system/etc/wifi/p2p_supplicant_overlay.conf

# Misc
PRODUCT_PACKAGES += \
    com.android.future.usb.accessory

# Unified images only expose Consumer IR after a successful hardware probe.
PRODUCT_PROPERTY_OVERRIDES += ro.degas.mc96_ir=true

# ART
PRODUCT_PROPERTY_OVERRIDES += \
    dalvik.vm.dex2oat-filter=interpret-only \
    dalvik.vm.image-dex2oat-filter=speed

$(call inherit-product, frameworks/native/build/tablet-7in-hdpi-1024-dalvik-heap.mk)

# PXA1088 Nougat bring-up: temporary unauthenticated USB debugging
PRODUCT_DEFAULT_PROPERTY_OVERRIDES += \
    ro.adb.secure=0

# Marvell PXA1088 hardware composer (HWC1)
PRODUCT_PACKAGES += \
    hwcomposer.mrvl

# Base Wi-Fi supplicant template required by Android Wi-Fi HAL.
PRODUCT_COPY_FILES += \
    device/samsung/degaswifi/configs/wpa_supplicant.conf:system/etc/wifi/wpa_supplicant.conf

# Android 7.1 Wi-Fi authentication daemon.
PRODUCT_PACKAGES += \
    wpa_supplicant

# Samsung touchscreen capacitive navigation keys
PRODUCT_COPY_FILES += \
    device/samsung/degaswifi/sec_touchscreen.kl:system/usr/keylayout/sec_touchscreen.kl
