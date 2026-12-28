Copyright (C) 2024 - The LineageOS Project

Device configuration for Xiaomi 11T Pro
=======================================

The Xiaomi 11T Pro (codenamed _"vili"_) is a high end smartphone from Xiaomi

It was released in September 2021

## Build SkylineUI

You need [Git and Repo](https://source.android.com/setup/build/downloading), [Git LFS](https://git-lfs.com) and `wget`.
Set your Git name and email first, because some patches are applied with `git am`.

```bash
# SkylineUI source. Do not add --depth=1, see below
repo init -u https://github.com/SkylineUI-ROM/android_manifest.git -b skylineui-A17 --git-lfs

# Everything this phone needs, including this tree
mkdir -p .repo/local_manifests
curl -fLo .repo/local_manifests/vili.xml https://raw.githubusercontent.com/davidferguss/android_device_xiaomi_vili/skylineui-A17/manifest/vili.xml

# Download
repo sync -c --no-tags --no-clone-bundle

# Build
source build/envsetup.sh
breakfast vili
m pixelos
```

Do not clone this tree by hand. If `device/xiaomi/vili` already exists, delete it before `repo sync`.

[manifest/vili.xml](manifest/vili.xml) downloads the trees listed in `custom.dependencies` and also
makes these changes:

- **Firmware:** adds OS1.0.22.0.UKDMIXM from [0mar99](https://gitlab.com/0mar99/vendor-xiaomi-vili-firmware). The ZIP installs it.
- **GameBar:** adds the performance overlay by [kenway214](https://github.com/kenway214), from [0mar99's repository](https://github.com/0mar99/packages_apps_GameBar), at the revision our bypass charging patch is made for.
- **Dolby:** removes the PixelOS Dolby app, because this phone uses LunarisDolby.

Loading `build/envsetup.sh` applies patches to other projects:

- `vendorsetup.sh` in this tree applies the ones in [patches](patches) and [dolbyvision/patches](dolbyvision/patches).
- `vendorsetup.sh` in `vendor/xiaomi/camera` downloads its own with `wget` and applies them.

Both scripts read the Git history to skip patches that are already there. With `--depth=1` that history
is missing, a camera patch is applied twice and the build fails.

> [!IMPORTANT]
> If you share your build, set `SKYLINEUI_BUILD_TYPE` to `UNOFFICIAL` and `SKYLINEUI_MAINTAINER` to
> your name in `custom_vili.mk`.

> [!NOTE]
> Without your own keys, the build is signed with the public test keys. It cannot be installed over
> our releases without wiping data.

## Device specifications

Basic   | Spec Sheet
-------:|:---------------------
CPU     | Kryo 680, Up to 2.8 GHz, Octa-core CPU
Chipset | Qualcomm Snapdragon 888 (SM8350)
GPU     | Adreno 660
Memory  | 8/12 GB, LPDDR5
Storage | 128/256/512, UFS 3.1
Shipped Android Version | Android 11 (MIUI 12.5)
Battery | Non-removable 5000 mAh dual cell battery
Display | 2400 x 1080 pixels, 6.67 inches (~395 ppi), up to 120Hz, OLED
Camera  | 108 MP main, 8 MP ultra-wide angle, 5 MP telemacro, 16 MP front

## Device picture
![Xiaomi 11T Pro](https://i01.appmifile.com/webfile/globalimg/products/pc/xiaomi-11t-pro/specs-header.png "Xiaomi 11T Pro")