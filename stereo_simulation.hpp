#pragma once

#include <opencv2/core.hpp>

enum class Scene { Layers, Wave };

class StereoSimulation {
public:
    explicit StereoSimulation(Scene scene);

    // Rectified BGR pair, left eye first. The baseline is in metres.
    cv::Mat Frame(int frame_index) const;
    static constexpr int width = 400, height = 300;
    static constexpr double focal_length = 300.0, baseline = 0.08;

private:
    Scene scene_;
    cv::Mat texture_;
};
