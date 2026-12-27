#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace babble {

// A snapshot after rotation and flips, shared by the USB source and the dashboard.
struct CameraPreview {
    std::string camera;   // The usb::device_id() of the camera, or empty when no camera streams.
    int width = 0, height = 0;
    std::vector<uint8_t> gray;
    uint64_t seq = 0;   // Increases for each new preview, including when the stream stops.
    int frame_width = 0, frame_height = 0;   // Before preview downscaling.
    uint64_t generation = 0, time_ns = 0;

    bool fresh(uint64_t now) const { return !gray.empty() && now - time_ns <= 1'000'000'000ull; }
};

}
