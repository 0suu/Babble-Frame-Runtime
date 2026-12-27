#include <doctest/doctest.h>

#include "camera/usb/paper_tracker.h"
#include "camera/usb/uvc_camera.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <system_error>
#include <unistd.h>

using namespace babble;

TEST_CASE("PowerHub: launch and worker exceptions back off without escaping the main loop") {
    usb::Found hub;
    hub.node = "A";
    int calls = 0;
    paper::PowerHub power([&] { return hub; }, [&](const usb::Found &) {
        ++calls;
        if (calls == 1)
            throw std::system_error(std::make_error_code(std::errc::resource_unavailable_try_again));
        std::promise<bool> result;
        if (calls == 2)
            result.set_exception(std::make_exception_ptr(std::system_error(std::make_error_code(std::errc::io_error))));
        else
            result.set_value(true);
        return result.get_future();
    });
    constexpr uint64_t second = 1'000'000'000ull;
    CHECK_NOTHROW(power.wake_if_present(0));
    power.wake_if_present(4 * second);
    CHECK(calls == 1);
    power.wake_if_present(5 * second);
    CHECK_NOTHROW(power.wake_if_present(6 * second));
    power.wake_if_present(9 * second);
    CHECK(calls == 2);
    power.wake_if_present(10 * second);
    power.wake_if_present(11 * second);
    CHECK(calls == 3);
}

TEST_CASE("PowerHub: retry the same controller after three failures or power on without a camera") {
    usb::Found hub;
    hub.node = "A";
    int calls = 0;
    paper::PowerHub power([&] { return hub; }, [&](const usb::Found &) {
        std::promise<bool> result;
        result.set_value(++calls > 3);
        return result.get_future();
    });
    const auto tick = [&](uint64_t seconds) { power.wake_if_present(seconds * 1'000'000'000ull); };
    for (unsigned i = 0; i < 40; ++i)
        tick(i);
    CHECK(calls == 3);
    tick(40);
    tick(41);
    tick(70);
    CHECK(calls == 4);
    tick(71);   // Confirmed power, but the camera never arrived.
    CHECK(calls == 5);
    hub.node = "B";
    tick(72);
    CHECK(calls == 6);
    power.reset_retry();
    tick(73);
    CHECK(calls == 7);
}

TEST_CASE("PowerHub: resuming does not overlap a pending wake or inherit its cooldown") {
    usb::Found hub;
    hub.node = "A";
    std::promise<bool> first, second;
    int calls = 0;
    paper::PowerHub power([&] { return hub; }, [&](const usb::Found &) {
        return (++calls == 1 ? first : second).get_future();
    });
    power.wake_if_present(0);
    power.reset_retry();
    power.wake_if_present(60'000'000'000ull);
    CHECK(calls == 1);
    first.set_value(true);
    power.wake_if_present(61'000'000'000ull);
    CHECK(calls == 2);
}

TEST_CASE("Paper Tracker: split markers, multiple frames and metadata") {
    const std::vector<uint8_t> raw{'J','P','G','0',0xff,0xd8,1,0xff,0,2,0xff,0xd9,0,0xff,0xd8,3,0xff,0xd9,0};
    const std::vector<std::vector<uint8_t>> expected{{0xff,0xd8,1,0xff,0,2,0xff,0xd9},{0xff,0xd8,3,0xff,0xd9}};
    for (size_t split = 0; split <= raw.size(); ++split) {
        paper::JpegStream stream;
        std::vector<std::vector<uint8_t>> got;
        auto take = [&](const uint8_t *p, size_t n) { got.emplace_back(p, p + n); };
        stream.feed(raw.data(), split, take);
        stream.feed(raw.data() + split, raw.size() - split, take);
        CHECK(got == expected);
        CHECK(stream.dropped() == 0);
    }
}

TEST_CASE("Paper Tracker: framed but corrupt JPEGs time out only on repeated decode failures") {
    paper::JpegStream stream;
    const std::vector<uint8_t> bad{0xff, 0xd8, 0x00, 0xff, 0xd9};
    std::ifstream file(std::filesystem::path(BABBLE_TEST_DATA_DIR) / "babble_tracker_frame.jpg", std::ios::binary);
    const std::vector<uint8_t> good(std::istreambuf_iterator<char>(file), {});
    REQUIRE(!good.empty());
    std::vector<uint8_t> gray(640 * 480);
    auto frame = [&](const std::vector<uint8_t> &bytes, uint64_t ms, bool skip = false) {
        int frames = 0;
        stream.feed(bytes.data(), bytes.size(), [&](const uint8_t *data, size_t n) {
            ++frames;
            if (skip)
                return;
            int w, h;
            const bool ok = uvc::to_gray(uvc::FormatKind::Mjpeg, data, n, 320, 240, gray.data(), gray.size(), &w, &h);
            CHECK(ok == (bytes == good));
            stream.report_decode(ok, ms * 1'000'000);
        });
        REQUIRE(frames == 1);
    };
    frame(bad, 0);
    frame(bad, 2999);
    CHECK_FALSE(stream.stalled());
    frame(good, 3000);
    frame(bad, 4000);
    frame(bad, 8000, true);
    CHECK_FALSE(stream.stalled());
    frame(good, 9000);   // A low tracking rate alone must not trigger a restart.
    frame(bad, 10000);
    frame(bad, 12999);
    CHECK_FALSE(stream.stalled());
    frame(bad, 13000);
    CHECK(stream.stalled());
    frame(good, 13001);   // A later packet in the same transfer can still recover.
    CHECK_FALSE(stream.stalled());
}

TEST_CASE("Paper Tracker: recover after oversized and unfinished frames") {
    paper::JpegStream stream;
    std::vector<uint8_t> raw{0xff,0xd8};
    raw.resize(paper::JpegStream::max_bytes + 8);
    raw.insert(raw.end(), {0xff,0xd9,0xff,0xd8,1,0xff,0xd8,2,0xff,0xd9});
    unsigned count = 0;
    stream.feed(raw.data(), raw.size(), [&](const uint8_t *p, size_t n) {
        ++count;
        REQUIRE(n == 5);
        CHECK(p[2] == 2);
    });
    CHECK(count == 1);
    CHECK(stream.dropped() == 2);
}

TEST_CASE("Paper Tracker: fixed mouth camera mode, exclude eye and other CDC devices") {
    usb::Found d;
    d.vendor = 0x0425;
    d.product = 0x0900;
    CHECK_FALSE(paper::is_face(d));
    d.product = 0x0400;
    CHECK_FALSE(paper::is_face(d));
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("babble_usb_" + std::to_string(getpid()));
    REQUIRE(fs::create_directory(dir));
    d.sysfs = dir.string();
    d.manufacturer = "PTCAM";
    d.product_name = "Paper_Tracker Face Air 2.0";
    std::ofstream(dir / "configuration") << "PTFW1;model=PH2MOD;fw=9;";
    d.paper_face = paper::is_face(d);
    REQUIRE(d.paper_face);
    const auto info = uvc::camera_info(d);   // No UVC descriptor is available.
    REQUIRE(info);
    auto mode = uvc::pick_mode(*info, {});
    REQUIRE(mode);
    CHECK(mode->format->kind == uvc::FormatKind::Mjpeg);
    CHECK(mode->frame->width == 320);
    CHECK(mode->frame->height == 240);

    // A different camera at the same path must use its own descriptor on the next scan.
    std::ofstream(dir / "configuration") << "other";
    d.paper_face = paper::is_face(d);
    CHECK_FALSE(d.paper_face);
    CHECK_FALSE(uvc::camera_info(d));
    fs::copy_file(fs::path(BABBLE_TEST_DATA_DIR) / "babble_tracker_descriptors.bin", dir / "descriptors");
    const auto uvc_info = uvc::camera_info(d);
    REQUIRE(uvc_info);
    CHECK(uvc_info->endpoint == 0x83);
    fs::remove_all(dir);
}
