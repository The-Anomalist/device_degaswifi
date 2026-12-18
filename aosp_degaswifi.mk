# Copyright (C) 2013 The Android Open Source Project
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

# First destination wins in PRODUCT_COPY_FILES. Override core_minimal's
# CPU0-only zygote placement on this hotplug-enabled, non-USE_CPUSETS build.
PRODUCT_COPY_FILES += \
    device/samsung/degaswifi/rootdir/init.zygote32.rc:root/init.zygote32.rc

# Inherit from those products. Most specific first.
$(call inherit-product, $(SRC_TARGET_DIR)/product/full_base.mk)

# Lineage common configuration and policy for a Wi-Fi-only tablet.
$(call inherit-product, vendor/cm/config/common_full_tablet_wifionly.mk)

# Set those variables here to overwrite the inherited values.
PRODUCT_NAME := aosp_degaswifi
PRODUCT_DEVICE := degaswifi
PRODUCT_BRAND := samsung
PRODUCT_MANUFACTURER := samsung
PRODUCT_MODEL := SM-T230NU

PRODUCT_BUILD_PROP_OVERRIDES += \
    BUILD_FINGERPRINT=samsung/degaswifixx/degaswifi:4.4.2/KOT49H/T230NUXXU0APA1:user/release-keys \
    PRIVATE_BUILD_DESC="degaswifixx-user 4.4.2 KOT49H T230NUXXU0APA1 release-keys"

# Inherit makefile
$(call inherit-product, device/samsung/degaswifi/device.mk)

# Vendor blobs
$(call inherit-product-if-exists, vendor/samsung/degaswifi/degaswifi-vendor.mk)
