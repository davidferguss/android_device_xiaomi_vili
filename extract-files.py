#!/usr/bin/env -S PYTHONPATH=../../../tools/extract-utils python3
#
# SPDX-FileCopyrightText: 2024 The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#

from extract_utils.fixups_blob import (
    blob_fixup,
    blob_fixups_user_type,
)
from extract_utils.fixups_lib import (
    lib_fixups,
    lib_fixups_user_type,
)
from extract_utils.main import (
    ExtractUtils,
    ExtractUtilsModule,
)
from extract_utils.makefiles import (
    MakefilesCtx,
    ProductPackagesCtx,
    write_mk_guard_begin,
    write_mk_guard_end,
)

namespace_imports = [
    'device/xiaomi/vili',
    'hardware/qcom-caf/sm8350',
    'hardware/xiaomi',
    'vendor/qcom/opensource/display',
    'vendor/xiaomi/sm8350-common',
]

lib_fixups: lib_fixups_user_type = {
    **lib_fixups,
}

blob_fixups: blob_fixups_user_type = {
    'vendor/etc/camera/pureShot_parameter.xml': blob_fixup()
        .regex_replace(r'=(\d+)>', r'="\1">'),
    'vendor/etc/libnfc-nxp.conf': blob_fixup()
        .regex_replace(r'NXP_T4T_NFCEE_ENABLE=0x01', r'NXP_T4T_NFCEE_ENABLE=0x00'),
    'vendor/etc/camera/vili_motiontuning.xml': blob_fixup()
        .regex_replace('xml=version', 'xml version'),  
    'vendor/lib/hw/audio.primary.vili.so': blob_fixup()
        .replace_needed('/vendor/lib/liba2dpoffload.so', '/odm/lib/liba2dpoffload.so')
        .replace_needed('/vendor/lib/libssrec.so', '/odm/lib/libssrec.so')
        .replace_needed('libaudioroute.so', 'libaudioroute-v34.so'),
    'vendor/lib/libaudioroute_ext.so': blob_fixup()
        .replace_needed('libaudioroute.so', 'libaudioroute-v34.so'),
    'vendor/lib64/hw/camera.qcom.so': blob_fixup()
        .binary_regex_replace(b'\x73\x74\x5F\x6C\x69\x63\x65\x6E\x73\x65\x2E\x6C\x69\x63', b'\x63\x61\x6D\x65\x72\x61\x5F\x63\x6E\x66\x2E\x74\x78\x74')
        .add_needed('libprocessgroup_shim.so')
        .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so'),
    'vendor/lib64/hw/camera.xiaomi.so': blob_fixup()
        .sig_replace('50 07 00 94', '1F 20 03 D5'),
    ('vendor/lib64/hw/com.qti.chi.override.so', 'vendor/lib64/libmialgoengine.so'): blob_fixup()
         .add_needed('libprocessgroup_shim.so'),
    'vendor/lib64/vendor.xiaomi.hardware.cameraperf@1.0-impl.so': blob_fixup()
        .sig_replace('21 00 80 52 7c 00 00 94', '21 00 80 52 1F 20 03 D5'),
    # Dolby Vision (experimental): stock blobs are built for the Android 11 vendor ABI.
    # new ComponentStore: 0x108 -> 0x140 (the class is 0x120 bytes since Android 15)
    # AHandler gained mLock & co. in Android 14: the blobs' AHandler subclasses
    # overlap it and deliverMessage() deadlocks. Load the Android 13 foundation
    # first so it wins symbol lookup for the whole process.
    'vendor/bin/hw/dolbycodec2': blob_fixup()
        .sig_replace('00 21 80 52 94 00 00 94 E8 03 00 91', '00 28 80 52 94 00 00 94 E8 03 00 91')
        .add_needed('libstagefright_foundation-v33.so'),
    # new GraphicBuffer: 0x100 -> 0xe00 (0xd30 bytes since Android 16, DependencyMonitor)
    ('vendor/lib64/c2.dolby.hevc.dec.so', 'vendor/lib64/c2.dolby.hevc.sec.dec.so'): blob_fixup()
        .sig_replace('F4 03 00 AA 00 20 80 52', 'F4 03 00 AA 00 C0 81 52')
        .replace_needed('libstagefright_foundation.so', 'libstagefright_foundation-v33.so'),
    'vendor/lib64/libDecoderProcessor.so': blob_fixup()
        .replace_needed('libstagefright_foundation.so', 'libstagefright_foundation-v33.so'),
    # old objcpy(WorkBundle*, ..., BufferPoolSender*)
    'vendor/lib64/c2.dolby.client.so': blob_fixup()
        .add_needed('libcodec2_hidl_shim.so'),
    'vendor/lib/libaudiocloudctrl.so': blob_fixup()
        .replace_needed('libtinyxml2.so', 'libtinyxml2-v34.so'),
}  # fmt: skip


def android_mk_guard_begin(ctx: MakefilesCtx, _: ProductPackagesCtx):
    write_mk_guard_begin('TARGET_DEVICE', 'vili', ctx.mk_out)


def android_mk_guard_end(ctx: MakefilesCtx, _: ProductPackagesCtx):
    write_mk_guard_end(ctx.mk_out)


module = ExtractUtilsModule(
    'vili',
    'xiaomi',
    blob_fixups=blob_fixups,
    lib_fixups=lib_fixups,
    namespace_imports=namespace_imports,
    add_firmware_proprietary_file=False,
    skip_main_proprietary_file=True,
)

module.add_proprietary_file(
    'proprietary-files.txt',
    pre_makefile_generation_fn=android_mk_guard_begin,
    post_makefile_generation_fn=android_mk_guard_end,
)

if __name__ == '__main__':
    utils = ExtractUtils.device_with_common(
        module, 'sm8350-common', module.vendor
    )
    utils.run()
