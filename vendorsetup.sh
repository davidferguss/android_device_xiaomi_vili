#
# SPDX-FileCopyrightText: The LineageOS Project
# SPDX-License-Identifier: Apache-2.0
#
# Apply the source patches needed by device/xiaomi/vili.
# Runs on ". build/envsetup.sh"; patches already present are skipped.
#

vili_apply_patches() (
    local top="$(gettop 2>/dev/null || pwd)"
    local vili="${top}/device/xiaomi/vili"
    local dir project patch subject

    for dir in "${vili}"/dolbyvision/patches/*/ "${vili}"/patches/*/; do
        [ -d "${dir}" ] || continue
        # hardware_qcom-caf_sm8350_display -> hardware/qcom-caf/sm8350/display
        project="$(basename "${dir}" | sed 's|_|/|g')"
        [ -d "${top}/${project}/.git" ] || [ -f "${top}/${project}/.git" ] || {
            echo "vili: ${project} not found, skipping its patches" >&2
            continue
        }
        for patch in "${dir}"*.patch; do
            subject="$(sed -n 's/^Subject: \(\[PATCH[^]]*\] \)\?//p' "${patch}" | head -1)"
            if git -C "${top}/${project}" log -F --grep="${subject}" -n 1 --oneline | grep -q .; then
                continue
            fi
            if git -C "${top}/${project}" am -q "${patch}"; then
                echo "vili: applied $(basename "${patch}") to ${project}"
            else
                git -C "${top}/${project}" am --abort
                echo "vili: FAILED to apply $(basename "${patch}") to ${project}" >&2
            fi
        done
    done
)

vili_apply_patches
