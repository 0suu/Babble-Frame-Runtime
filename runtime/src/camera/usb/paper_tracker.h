#pragma once

#include "camera/usb/usb_device.h"
#include "camera/usb/uvc.h"

#include <chrono>
#include <functional>
#include <future>
#include <optional>

namespace babble::paper {

// PowerHub 2.0 FW9 exposes the mouth camera as CDC, even when the direct camera is UVC.
bool is_face(const usb::Found &device);
uvc::Info face_info();
bool start(usb::Device &dev, std::string *error);
void stop(usb::Device &dev);

// Only the USB face source calls this while it is actively waiting for a camera.
class PowerHub {
public:
    using Find = std::function<std::optional<usb::Found>()>;
    using Launch = std::function<std::future<bool>(const usb::Found &)>;

    PowerHub();
    PowerHub(Find find, Launch launch);
    void wake_if_present(uint64_t now);
    void reset_retry() { node_.clear(); }   // Do not cancel or overlap an in-flight transfer.

private:
    Find find_;
    Launch launch_;
    std::string node_;
    std::future<bool> wake_;
    uint64_t next_try_ = 0;
    unsigned attempts_ = 0;
};

class JpegStream {
public:
    static constexpr size_t max_bytes = 128 * 1024;
    void feed(const uint8_t *data, size_t size, const std::function<void(const uint8_t *, size_t)> &on_frame);
    // Only report actual decoder calls. Rate-limited frames are neither successes nor failures.
    void report_decode(bool decoded, uint64_t now_ns);
    uint64_t dropped() const { return dropped_; }
    bool stalled() const { return decode_stalled_ || std::chrono::steady_clock::now() - last_ > std::chrono::seconds(3); }

private:
    std::vector<uint8_t> image_;
    uint64_t dropped_ = 0;
    bool ff_ = false;
    std::chrono::steady_clock::time_point last_ = std::chrono::steady_clock::now();
    std::optional<uint64_t> first_bad_ns_;
    bool decode_stalled_ = false;
};

}
