/*
 * SPDX-FileCopyrightText: 2026 SkylineUI
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "sensors.vili.proximity"

#include "UltrasoundProximity.h"

#include <android-base/file.h>
#include <android-base/strings.h>
#include <dirent.h>
#include <fcntl.h>
#include <log/log.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <utils/SystemClock.h>

#include <cerrno>
#include <cstring>
#include <sstream>

namespace android {
namespace hardware {
namespace sensors {
namespace V2_1 {
namespace subhal {
namespace implementation {

using ::android::base::ReadFileToString;
using ::android::base::Trim;
using ::android::base::WriteStringToFd;
using ::android::base::WriteStringToFile;
using ::android::hardware::Void;
using ::android::hardware::sensors::V1_0::MetaDataEventType;
using ::android::hardware::sensors::V1_0::SensorFlagBits;
using ::android::hardware::sensors::V1_0::SensorStatus;
using ::android::hardware::sensors::V2_1::SensorType;

namespace {

constexpr int32_t kHandle = 1;

// Audio HAL control socket, the same one Xiaomi's libultrasound.so talks to.
constexpr const char* kEngineSocket = "/dev/socket/audio_hw_socket";
// Request understood by the stock audio HAL: command 17, version 1, then the on/off byte.
constexpr size_t kEngineRequestSize = 264;
constexpr int32_t kEngineCommand = 17;
constexpr int32_t kEngineVersion = 1;
constexpr int kEngineTimeoutMs = 3000;
constexpr int kEngineAttempts = 3;

// Name of the IIO device registered by techpack/audio/asoc/iio/us_prox.c.
constexpr const char* kIioName = "distance";
constexpr const char* kIioSysfs = "/sys/bus/iio/devices";
// One scan: u16 proximity value, padding, s64 timestamp.
constexpr size_t kScanSize = 16;

// The kernel reports 0 when nothing is near and 5 when something is.
constexpr float kNear = 0.0f;
constexpr float kFar = 5.0f;

// If the engine says nothing after an activation, report "far" so the
// framework always gets the initial value an on-change sensor must send.
constexpr int kFirstEventTimeoutMs = 1000;

}  // namespace

UltrasoundProximitySubHal::UltrasoundProximitySubHal() {
    mInfo.sensorHandle = kHandle;
    mInfo.name = "Ultrasound Proximity";
    mInfo.vendor = "SkylineUI";
    mInfo.version = 1;
    mInfo.type = SensorType::PROXIMITY;
    mInfo.typeAsString = "android.sensor.proximity";
    mInfo.maxRange = kFar;
    mInfo.resolution = kFar;
    mInfo.power = 0.5f;
    mInfo.minDelay = 0;
    mInfo.maxDelay = 0;
    mInfo.fifoReservedEventCount = 0;
    mInfo.fifoMaxEventCount = 0;
    mInfo.requiredPermission = "";
    mInfo.flags = static_cast<uint32_t>(SensorFlagBits::ON_CHANGE_MODE) |
                  static_cast<uint32_t>(SensorFlagBits::WAKE_UP);

    mWakeFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    mThread = std::thread(&UltrasoundProximitySubHal::run, this);
}

UltrasoundProximitySubHal::~UltrasoundProximitySubHal() {
    mStop = true;
    mEnabled = false;
    mCv.notify_all();
    wake();
    if (mThread.joinable()) mThread.join();
    closeEngineSocket();
    if (mWakeFd >= 0) close(mWakeFd);
}

void UltrasoundProximitySubHal::wake() {
    if (mWakeFd < 0) return;
    uint64_t one = 1;
    (void)!write(mWakeFd, &one, sizeof(one));
}

Return<void> UltrasoundProximitySubHal::getSensorsList_2_1(
        ISensors::getSensorsList_2_1_cb _hidl_cb) {
    _hidl_cb({mInfo});
    return Void();
}

Return<Result> UltrasoundProximitySubHal::initialize(
        const sp<IHalProxyCallback>& halProxyCallback) {
    mCallback = halProxyCallback;
    return Result::OK;
}

Return<Result> UltrasoundProximitySubHal::setOperationMode(OperationMode mode) {
    return mode == OperationMode::NORMAL ? Result::OK : Result::BAD_VALUE;
}

Return<Result> UltrasoundProximitySubHal::activate(int32_t sensorHandle, bool enabled) {
    if (sensorHandle != kHandle) return Result::BAD_VALUE;
    {
        std::lock_guard<std::mutex> lock(mLock);
        if (enabled == mEnabled) {
            // Already on: send the current state again, as a fresh client expects it.
            float last = mLastDistance;
            if (enabled && last >= 0) post(last, false);
            return Result::OK;
        }
        mEnabled = enabled;
        if (enabled) {
            mActivations++;
            mLastDistance = -1.0f;
        }
    }
    mCv.notify_all();
    wake();
    return Result::OK;
}

Return<Result> UltrasoundProximitySubHal::batch(int32_t sensorHandle, int64_t, int64_t) {
    return sensorHandle == kHandle ? Result::OK : Result::BAD_VALUE;
}

Return<Result> UltrasoundProximitySubHal::flush(int32_t sensorHandle) {
    if (sensorHandle != kHandle) return Result::BAD_VALUE;
    post(0, true);
    return Result::OK;
}

Return<Result> UltrasoundProximitySubHal::injectSensorData_2_1(const Event&) {
    return Result::INVALID_OPERATION;
}

Return<void> UltrasoundProximitySubHal::registerDirectChannel(
        const SharedMemInfo&, ISensors::registerDirectChannel_cb _hidl_cb) {
    _hidl_cb(Result::INVALID_OPERATION, -1);
    return Void();
}

Return<Result> UltrasoundProximitySubHal::unregisterDirectChannel(int32_t) {
    return Result::INVALID_OPERATION;
}

Return<void> UltrasoundProximitySubHal::configDirectReport(
        int32_t, int32_t, RateLevel, ISensors::configDirectReport_cb _hidl_cb) {
    _hidl_cb(Result::INVALID_OPERATION, 0);
    return Void();
}

Return<void> UltrasoundProximitySubHal::debug(const hidl_handle& fd,
                                              const hidl_vec<hidl_string>&) {
    if (fd.getNativeHandle() == nullptr || fd->numFds < 1) return Void();
    std::ostringstream out;
    out << "Ultrasound proximity (MIUS over " << kEngineSocket << ")\n"
        << "  enabled: " << mEnabled.load() << "\n"
        << "  last distance: " << mLastDistance.load() << "\n"
        << "  iio: " << (mIioNode.empty() ? "not found" : mIioNode) << "\n"
        << "  activations: " << mActivations.load() << ", events: " << mEvents.load()
        << ", engine failures: " << mEngineFailures.load() << "\n";
    WriteStringToFd(out.str(), fd->data[0]);
    return Void();
}

void UltrasoundProximitySubHal::post(float distance, bool metaFlush) {
    sp<IHalProxyCallback> callback = mCallback;
    if (callback == nullptr) return;
    Event event{};
    event.timestamp = elapsedRealtimeNano();
    if (metaFlush) {
        // A flush complete event carries the handle of the flushed sensor.
        event.sensorHandle = kHandle;
        event.sensorType = SensorType::META_DATA;
        event.u.meta.what = MetaDataEventType::META_DATA_FLUSH_COMPLETE;
    } else {
        event.sensorHandle = kHandle;
        event.sensorType = SensorType::PROXIMITY;
        event.u.scalar = distance;
        mLastDistance = distance;
        mEvents++;
    }
    std::vector<Event> events{event};
    callback->postEvents(events, callback->createScopedWakelock(!metaFlush));
}

void UltrasoundProximitySubHal::closeEngineSocket() {
    if (mEngineFd >= 0) close(mEngineFd);
    mEngineFd = -1;
}

bool UltrasoundProximitySubHal::setEngine(bool enable) {
    for (int attempt = 1; attempt <= kEngineAttempts; attempt++) {
        if (mEngineFd < 0) {
            mEngineFd = socket(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0);
            if (mEngineFd < 0) {
                ALOGE("socket: %s", strerror(errno));
                return false;
            }
            sockaddr_un addr{};
            addr.sun_family = AF_UNIX;
            strlcpy(addr.sun_path, kEngineSocket, sizeof(addr.sun_path));
            if (connect(mEngineFd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
                ALOGW("connect %s: %s", kEngineSocket, strerror(errno));
                closeEngineSocket();
                usleep(200000);
                continue;
            }
        }
        uint8_t request[kEngineRequestSize] = {};
        memcpy(request, &kEngineCommand, sizeof(kEngineCommand));
        memcpy(request + 4, &kEngineVersion, sizeof(kEngineVersion));
        request[8] = enable ? 1 : 0;
        if (write(mEngineFd, request, sizeof(request)) != static_cast<ssize_t>(sizeof(request))) {
            ALOGW("write: %s", strerror(errno));
            closeEngineSocket();
            continue;
        }
        pollfd pfd{.fd = mEngineFd, .events = POLLIN};
        uint8_t reply[2] = {};
        if (poll(&pfd, 1, kEngineTimeoutMs) != 1 || !(pfd.revents & POLLIN) ||
            read(mEngineFd, reply, sizeof(reply)) <= 0) {
            ALOGW("no reply from the audio HAL (attempt %d)", attempt);
            closeEngineSocket();
            continue;
        }
        if (reply[0] == 1) {
            ALOGI("ultrasound engine %s", enable ? "on" : "off");
            return true;
        }
        ALOGW("audio HAL refused the ultrasound %s (status %u)", enable ? "start" : "stop",
              reply[0]);
        return false;
    }
    return false;
}

bool UltrasoundProximitySubHal::setBuffer(bool enable) {
    if (mIioDir.empty()) {
        DIR* dir = opendir(kIioSysfs);
        if (dir == nullptr) return false;
        while (dirent* entry = readdir(dir)) {
            std::string name(entry->d_name);
            if (name.rfind("iio:device", 0) != 0) continue;
            std::string path = std::string(kIioSysfs) + "/" + name;
            std::string label;
            if (ReadFileToString(path + "/name", &label) && Trim(label) == kIioName) {
                mIioDir = path;
                mIioNode = "/dev/" + name;
                break;
            }
        }
        closedir(dir);
        if (mIioDir.empty()) {
            ALOGE("IIO device '%s' not found", kIioName);
            return false;
        }
    }
    // Start from a clean buffer so stale scans are not reported as new events.
    WriteStringToFile("0", mIioDir + "/buffer/enable");
    if (!enable) return true;
    bool ok = WriteStringToFile("1", mIioDir + "/scan_elements/in_proximity_en") &&
              WriteStringToFile("1", mIioDir + "/scan_elements/in_timestamp_en") &&
              WriteStringToFile("1", mIioDir + "/buffer/enable");
    if (!ok) ALOGE("cannot enable the IIO buffer in %s: %s", mIioDir.c_str(), strerror(errno));
    return ok;
}

void UltrasoundProximitySubHal::run() {
    while (!mStop) {
        {
            std::unique_lock<std::mutex> lock(mLock);
            mCv.wait(lock, [this] { return mStop || mEnabled; });
        }
        if (mStop) break;

        int iio = -1;
        if (setBuffer(true)) iio = open(mIioNode.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (iio < 0) ALOGE("cannot open %s: %s", mIioNode.c_str(), strerror(errno));
        if (!setEngine(true)) mEngineFailures++;

        bool reported = false;
        while (!mStop && mEnabled) {
            pollfd fds[2] = {{.fd = mWakeFd, .events = POLLIN}, {.fd = iio, .events = POLLIN}};
            int ready = poll(fds, iio >= 0 ? 2 : 1, reported ? -1 : kFirstEventTimeoutMs);
            if (ready < 0) {
                if (errno == EINTR) continue;
                ALOGE("poll: %s", strerror(errno));
                break;
            }
            if (ready == 0) {
                // No answer from the engine: assume nothing is near.
                ALOGW("no ultrasound event after activation, reporting far");
                post(kFar, false);
                reported = true;
                continue;
            }
            if (fds[0].revents & POLLIN) {
                uint64_t count;
                (void)!read(mWakeFd, &count, sizeof(count));
            }
            if (iio >= 0 && (fds[1].revents & POLLIN)) {
                uint8_t scans[kScanSize * 8];
                ssize_t size = read(iio, scans, sizeof(scans));
                for (ssize_t offset = 0; offset + static_cast<ssize_t>(kScanSize) <= size;
                     offset += kScanSize) {
                    uint16_t raw;
                    memcpy(&raw, scans + offset, sizeof(raw));
                    float distance = raw == 0 ? kFar : kNear;
                    if (!reported || distance != mLastDistance) {
                        ALOGI("proximity %s (raw %u)", distance == kNear ? "near" : "far", raw);
                        post(distance, false);
                        reported = true;
                    }
                }
            }
        }

        setEngine(false);
        setBuffer(false);
        if (iio >= 0) close(iio);
    }
}

}  // namespace implementation
}  // namespace subhal
}  // namespace V2_1
}  // namespace sensors
}  // namespace hardware
}  // namespace android

using ::android::hardware::sensors::V2_1::implementation::ISensorsSubHal;
using ::android::hardware::sensors::V2_1::subhal::implementation::UltrasoundProximitySubHal;

ISensorsSubHal* sensorsHalGetSubHal_2_1(uint32_t* version) {
    static UltrasoundProximitySubHal subHal;
    *version = SUB_HAL_2_1_VERSION;
    return &subHal;
}
