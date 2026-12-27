#pragma once

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace babble {

// Pixel coordinates in the USB image after rotation and flips. An empty ROI means the whole frame.
struct FaceRoi {
    static constexpr int max_side = 1024;   // The existing mono model's preprocessing limit.
    uint32_t x = 0, y = 0, w = 0, h = 0;
    bool operator==(const FaceRoi &) const = default;

    static std::optional<FaceRoi> parse(const nlohmann::json &v) {
        if (!v.is_array())
            return std::nullopt;
        if (v.empty())
            return FaceRoi{};
        if (v.size() != 4)
            return std::nullopt;
        for (const auto &n : v)
            if (!n.is_number() || n < 0 || n > UINT16_MAX || std::trunc(n.get<double>()) != n.get<double>())
                return std::nullopt;
        FaceRoi r{v[0].get<uint32_t>(), v[1].get<uint32_t>(), v[2].get<uint32_t>(), v[3].get<uint32_t>()};
        if (!r.w || !r.h)
            return std::nullopt;
        return r;
    }

    FaceRoi resolved(uint32_t width, uint32_t height) const {
        FaceRoi r = *this;
        if (!w || !h || w > width || h > height || x > width - w || y > height - h)
            r = {0, 0, width, height};
        r.w = std::min<uint32_t>(r.w, max_side);
        r.h = std::min<uint32_t>(r.h, max_side);
        return r;
    }

    nlohmann::json json() const {
        return w ? nlohmann::json::array({x, y, w, h}) : nlohmann::json::array();
    }
};

}
