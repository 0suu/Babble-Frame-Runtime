#include "camera/usb/paper_tracker.h"
#include "core/log.h"

#include <array>
#include <exception>
#include <fstream>
#include <linux/usbdevice_fs.h>
#include <sys/ioctl.h>
#include <utility>

namespace babble::paper {
namespace {

const log::Logger LOG("paper");

bool configuration(const usb::Found &d, const char *prefix) {
    std::ifstream file(d.sysfs + "/configuration");
    std::string value;
    return std::getline(file, value) && value.starts_with(prefix);
}

using Packet = std::array<uint8_t, 64>;

uint8_t checksum(const Packet &p) {
    uint8_t value = 0;
    for (size_t i = 0; i + 1 < p.size(); ++i)
        value ^= p[i];
    return value;
}

bool transfer(usb::Device &dev, unsigned ep, Packet &p) {
    usbdevfs_bulktransfer t{ep, unsigned(p.size()), 300, p.data()};
    return ioctl(dev.fd(), USBDEVFS_BULK, &t) == int(p.size());
}

// PH2CTRL standby commands only. Never change the PD contract or camera firmware.
int power(usb::Device &dev, uint8_t command, uint8_t seq, uint8_t on = 0) {
    Packet out{'C', 'T', 1, command, seq, on}, in{};
    out.back() = checksum(out);
    if (!transfer(dev, 0x02, out) || !transfer(dev, 0x82, in) ||
        in[0] != 'C' || in[1] != 'T' || in[2] != 1 || in[3] != (command | 0x80) ||
        in[4] != seq || in[5] != 0 || in[6] > 1 || in.back() != checksum(in))
        return -1;
    return in[6];
}

bool wake(usb::Found hub) {
    usb::Device dev;
    if (!dev.open(hub, nullptr) || !configuration(hub, "PTFW1;model=PH2CTRL;fw=9;"))
        return false;
    const auto cfg = dev.config_descriptor();
    // One vendor interface with 64-byte bulk IN 82 and OUT 02 and an interrupt endpoint.
    if (cfg.size() != 39 || cfg[4] != 1 || cfg[11] != 0 || cfg[14] != 0xff ||
        cfg[20] != 0x82 || cfg[21] != 2 || cfg[22] != 64 || cfg[23] ||
        cfg[27] != 0x02 || cfg[28] != 2 || cfg[29] != 64 || cfg[30] || !dev.claim(0, nullptr))
        return false;
    const int state = power(dev, 2, 1);
    if (state != 0)
        return state == 1;
    if (power(dev, 1, 2, 1) != 1 || power(dev, 2, 3) != 1)
        return false;
    LOG.info("PowerHub 2.0: verified downstream power on");
    return true;
}

std::optional<usb::Found> find_hub() {
    const auto hubs = usb::find(0x0425, 0x1000);
    if (hubs.size() != 1 || !configuration(hubs.front(), "PTFW1;model=PH2CTRL;fw=9;"))
        return std::nullopt;
    return hubs.front();
}

}

PowerHub::PowerHub()
    : PowerHub(find_hub, [](const usb::Found &hub) { return std::async(std::launch::async, wake, hub); }) {}

PowerHub::PowerHub(Find find, Launch launch) : find_(std::move(find)), launch_(std::move(launch)) {}

void PowerHub::wake_if_present(uint64_t now) {
    constexpr uint64_t slow_retry_ns = 30'000'000'000ull;
    try {
        if (wake_.valid()) {
            if (wake_.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
                return;
            if (wake_.get()) {
                // Power can drop again before the camera ever enumerates.
                attempts_ = 3;
                next_try_ = now + slow_retry_ns;
            } else {
                LOG.info("PowerHub 2.0: could not confirm downstream power");
            }
        }
        const auto hub = find_();
        if (!hub) {
            reset_retry();
            return;
        }
        if (hub->node != node_) {
            node_ = hub->node;
            attempts_ = 0;
            next_try_ = 0;
        }
        if (now < next_try_)
            return;
        // Arm the retry before launching so a thread creation failure also backs off.
        if (attempts_ < 3)
            ++attempts_;
        next_try_ = now + (attempts_ < 3 ? 5'000'000'000ull : slow_retry_ns);
        wake_ = launch_(*hub);
    } catch (const std::exception &e) {
        LOG.warn("PowerHub 2.0: wake failed: %s", e.what());
    } catch (...) {
        LOG.warn("PowerHub 2.0: wake failed with an unknown exception");
    }
}

bool is_face(const usb::Found &d) {
    return d.vendor == 0x0425 && d.product == 0x0400 && d.manufacturer == "PTCAM" &&
           d.product_name == "Paper_Tracker Face Air 2.0" && configuration(d, "PTFW1;model=PH2MOD;fw=9;");
}

uvc::Info face_info() {
    uvc::Info info;
    info.control_iface = 0;
    info.stream_iface = 1;
    info.endpoint = 0x81;
    info.bulk = true;
    info.endpoint_max_packet = 64;
    // Only one fixed stream. The independent face inference limiter remains in effect.
    uvc::FrameSize frame{1, 320, 240, 83333, JpegStream::max_bytes, {83333}, false};
    info.formats.push_back({1, uvc::FormatKind::Mjpeg, 0, {frame}});
    return info;
}

bool start(usb::Device &dev, std::string *error) {
    if (!dev.claim(0, error) || !dev.claim(1, error))
        return false;
    uint8_t line[] = {0, 16, 14, 0, 0, 0, 8};   // CDC 921600 8N1, then assert DTR.
    if (dev.control(0x21, 0x20, 0, 0, line, sizeof(line), 500) != int(sizeof(line)) ||
        dev.control(0x21, 0x22, 1, 0, nullptr, 0, 500) != 0) {
        if (error)
            *error = "PowerHub face: cannot start CDC stream";
        return false;
    }
    return true;
}

void stop(usb::Device &dev) {
    dev.control(0x21, 0x22, 0, 0, nullptr, 0, 300);
}

void JpegStream::report_decode(bool decoded, uint64_t now_ns) {
    if (decoded)
        first_bad_ns_.reset();
    else if (!first_bad_ns_)
        first_bad_ns_ = now_ns;
    // Check on another failed decode, never just because the next attempt is not due yet.
    decode_stalled_ = first_bad_ns_ && now_ns - *first_bad_ns_ >= 3'000'000'000ull;
}

void JpegStream::feed(const uint8_t *data, size_t size,
                      const std::function<void(const uint8_t *, size_t)> &on_frame) {
    // Transfers may contain several frames or split either marker. Skip the hub's metadata.
    for (size_t i = 0; i < size; ++i) {
        const uint8_t b = data[i];
        if (ff_ && b == 0xd8) {
            if (!image_.empty())
                ++dropped_;
            image_.assign({0xff, 0xd8});
        } else if (!image_.empty()) {
            if (image_.size() >= max_bytes) {
                ++dropped_;
                image_.clear();
            } else {
                image_.push_back(b);
                if (ff_ && b == 0xd9) {
                    on_frame(image_.data(), image_.size());
                    last_ = std::chrono::steady_clock::now();
                    image_.clear();
                }
            }
        }
        ff_ = b == 0xff;
    }
}

}
