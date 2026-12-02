#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#
# EXPERIMENTAL: Dolby Vision (board side).
#

DOLBYVISION_PATH := device/xiaomi/vili/dolbyvision

# Display HAL: advertise Hdr::DOLBY_VISION (needs the patches in
# dolbyvision/patches/hardware_qcom-caf_sm8350_display, applied by vendorsetup.sh)
SOONG_CONFIG_NAMESPACES += dolby_vision
SOONG_CONFIG_dolby_vision += enabled
SOONG_CONFIG_dolby_vision_enabled := true

# HIDL: Codec2 store "dolby" (dolbycodec2)
DEVICE_MANIFEST_FILE += $(DOLBYVISION_PATH)/manifest_dolbyvision.xml
DEVICE_FRAMEWORK_COMPATIBILITY_MATRIX_FILE += $(DOLBYVISION_PATH)/framework_matrix_dolbyvision.xml

# SEPolicy
BOARD_VENDOR_SEPOLICY_DIRS += $(DOLBYVISION_PATH)/sepolicy/vendor
