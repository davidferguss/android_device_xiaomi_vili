/*
 * SPDX-FileCopyrightText: 2024 Flakeforever
 * SPDX-License-Identifier: Apache-2.0
 *
 * c2.dolby.client.so (Android 11 vendor ABI) needs the old
 *   V1_0::utils::objcpy(WorkBundle*, const std::list<std::unique_ptr<C2Work>>&,
 *                       BufferPoolSender*)
 * Since Android 15 BufferPoolSender is a template
 * (BufferPoolSender<BufferPoolTypes>), so forward the old symbol to the new one.
 */

#include <stdint.h>

extern "C" bool
_ZN7android8hardware5media2c24V1_05utils6objcpyEPNS3_10WorkBundleERKNSt3__14listINS7_10unique_ptrI6C2WorkNS7_14default_deleteISA_EEEENS7_9allocatorISD_EEEEPNS_16BufferPoolSenderINS4_15BufferPoolTypesEEE(
        void* d, const void* s, void* bufferPoolSender);

extern "C" bool
_ZN7android8hardware5media2c24V1_05utils6objcpyEPNS3_10WorkBundleERKNSt3__14listINS7_10unique_ptrI6C2WorkNS7_14default_deleteISA_EEEENS7_9allocatorISD_EEEEPNS4_16BufferPoolSenderE(
        void* d, const void* s, void* bufferPoolSender) {
    return _ZN7android8hardware5media2c24V1_05utils6objcpyEPNS3_10WorkBundleERKNSt3__14listINS7_10unique_ptrI6C2WorkNS7_14default_deleteISA_EEEENS7_9allocatorISD_EEEEPNS_16BufferPoolSenderINS4_15BufferPoolTypesEEE(
            d, s, bufferPoolSender);
}
