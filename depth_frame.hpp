#pragma once

#include <opencv2/core.hpp>

// Matching pixels in the BGR source, XYZ cloud and false-color depth preview.
struct DepthFrame {
    cv::Mat color;
    cv::Mat xyz;
    cv::Mat preview;
};
