#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#
# EXPERIMENTAL: Dolby Vision decoding using vili stock blobs.
# Blobs are listed under "# Dolby Vision" in proprietary-files.txt.
#

DOLBYVISION_PATH := device/xiaomi/vili/dolbyvision

# Codec2 store service (own rc: the stock one has the same name as Sony's)
PRODUCT_COPY_FILES += \
    $(DOLBYVISION_PATH)/dolbycodec2.rc:$(TARGET_COPY_OUT_VENDOR)/etc/init/dolbycodec2.rc

# Shim: old objcpy(...BufferPoolSender*) for c2.dolby.client.so
PRODUCT_PACKAGES += \
    libcodec2_hidl_shim

# Media codecs
# media_codecs_lahaina.xml overrides the one from sm8350-common
# (device PRODUCT_COPY_FILES take precedence) to include the DV decoders.
PRODUCT_COPY_FILES += \
    $(DOLBYVISION_PATH)/media_codecs_dolby_vision.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_dolby_vision.xml \
    $(DOLBYVISION_PATH)/media_codecs_lahaina.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_lahaina.xml

# Properties
PRODUCT_VENDOR_PROPERTIES += \
    ro.vendor.display.dolbyvision.support=true \
    ro.vendor.audio.dolby.vision.support=true
