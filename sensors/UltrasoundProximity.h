/*
 * SPDX-FileCopyrightText: 2026 SkylineUI
 * SPDX-License-Identifier: Apache-2.0
 *
 * Open-source ultrasound proximity sub-HAL for the Xiaomi 11T Pro (vili).
 *
 * The idea follows OpenUI's ultrasound proximity for tucana: the sensor HAL
 * asks the audio HAL to run the ultrasound engine on the ADSP and reads the
 * result from the kernel. On vili the engine is Xiaomi's MIUS: the audio HAL
 * starts it through /dev/socket/audio_hw_socket and the kernel driver
 * (techpack/audio/asoc/iio/us_prox.c) reports it on the "distance" IIO device.
 */

#pragma once

#include <V2_1/SubHal.h>

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

namespace android {
namespace hardware {
namespace sensors {
namespace V2_1 {
namespace subhal {
namespace implementation {

using ::android::sp;
using ::android::hardware::hidl_handle;
using ::android::hardware::hidl_string;
using ::android::hardware::hidl_vec;
using ::android::hardware::Return;
using ::android::hardware::sensors::V1_0::OperationMode;
using ::android::hardware::sensors::V1_0::RateLevel;
using ::android::hardware::sensors::V1_0::Result;
using ::android::hardware::sensors::V1_0::SharedMemInfo;
using ::android::hardware::sensors::V2_1::Event;
using ::android::hardware::sensors::V2_1::ISensors;
using ::android::hardware::sensors::V2_1::SensorInfo;
using ::android::hardware::sensors::V2_1::implementation::IHalProxyCallback;
using ::android::hardware::sensors::V2_1::implementation::ISensorsSubHal;

class UltrasoundProximitySubHal : public ISensorsSubHal {
  public:
    UltrasoundProximitySubHal();
    ~UltrasoundProximitySubHal();

    Return<void> getSensorsList_2_1(ISensors::getSensorsList_2_1_cb _hidl_cb) override;
    Return<Result> injectSensorData_2_1(const Event& event) override;
    Return<Result> initialize(const sp<IHalProxyCallback>& halProxyCallback) override;
    Return<Result> setOperationMode(OperationMode mode) override;
    Return<Result> activate(int32_t sensorHandle, bool enabled) override;
    Return<Result> batch(int32_t sensorHandle, int64_t samplingPeriodNs,
                         int64_t maxReportLatencyNs) override;
    Return<Result> flush(int32_t sensorHandle) override;
    Return<void> registerDirectChannel(const SharedMemInfo& mem,
                                       ISensors::registerDirectChannel_cb _hidl_cb) override;
    Return<Result> unregisterDirectChannel(int32_t channelHandle) override;
    Return<void> configDirectReport(int32_t sensorHandle, int32_t channelHandle, RateLevel rate,
                                    ISensors::configDirectReport_cb _hidl_cb) override;
    Return<void> debug(const hidl_handle& fd, const hidl_vec<hidl_string>& args) override;
    const std::string getName() override { return "SkylineUltrasoundProximity"; }

  private:
    void run();
    void post(float distance, bool metaFlush);
    bool setEngine(bool enable);
    void closeEngineSocket();
    bool setBuffer(bool enable);
    void wake();

    SensorInfo mInfo;
    sp<IHalProxyCallback> mCallback;

    std::mutex mLock;
    std::condition_variable mCv;
    std::atomic_bool mEnabled{false};
    std::atomic_bool mStop{false};
    std::thread mThread;
    int mWakeFd = -1;

    // Last distance sent to the framework (-1 = nothing since the last activation).
    std::atomic<float> mLastDistance{-1.0f};

    // Connection to the audio HAL, kept open like the stock client does.
    int mEngineFd = -1;
    std::string mIioDir;
    std::string mIioNode;

    // Counters for dumpsys.
    std::atomic<uint32_t> mActivations{0};
    std::atomic<uint32_t> mEngineFailures{0};
    std::atomic<uint32_t> mEvents{0};
};

}  // namespace implementation
}  // namespace subhal
}  // namespace V2_1
}  // namespace sensors
}  // namespace hardware
}  // namespace android
