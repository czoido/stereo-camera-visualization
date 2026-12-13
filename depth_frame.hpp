#pragma once

#include <cmath>
#include <filesystem>
#include <opencv2/core.hpp>

// Matching pixels in the BGR source, XYZ cloud and false-color depth preview.
struct DepthFrame {
    cv::Mat color;
    cv::Mat xyz;
    cv::Mat preview;

    void Save(const std::filesystem::path& directory, const char* units) const;
};

inline bool ValidPoint(const cv::Vec3f& p)
{
    return p[2] > 0 && std::isfinite(p[0]) && std::isfinite(p[1]) && std::isfinite(p[2]);
}
