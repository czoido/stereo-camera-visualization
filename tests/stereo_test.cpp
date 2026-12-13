#include "stereo_pair_processor.hpp"
#include "stereo_simulation.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
void Require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void CheckDepth(const DepthFrame& frame, cv::Rect area, double expected)
{
    const cv::Mat patch = frame.xyz(area);
    int matched = 0;
    for (const auto& point : cv::Mat_<cv::Vec3f>(patch)) {
        if (std::abs(point[2] - expected) < expected * 0.05)
            ++matched;
    }
    Require(matched > area.area() * 0.9, "Too few points within 5% of expected depth");
}

void CheckStereo()
{
    StereoPairProcessor processor(StereoSimulation::focal_length, StereoSimulation::baseline);
    StereoSimulation layers(Scene::Layers);
    const auto pair = layers.Frame(0);
    const auto frame = processor.Process(pair);
    CheckDepth(frame, {80, 30, 70, 50}, 4.0);
    CheckDepth(frame, {220, 84, 54, 42}, 2.0);
    CheckDepth(frame, {90, 194, 228, 16}, 4.0 / 3);
    CheckDepth(frame, {90, 260, 230, 25}, 0.8);
    Require(std::isnan(frame.xyz.at<cv::Vec3f>(30, 0)[2]), "Unmatched pixels must have invalid depth");
    Require(frame.preview.at<cv::Vec3b>(30, 0) == cv::Vec3b(0, 0, 0), "Expected black invalid pixels");

    // A wider search range should move the unmatched edge, even on a reused matcher.
    const auto wider = processor.Process(pair, 96, 7);
    Require(std::isfinite(frame.xyz.at<cv::Vec3f>(40, 80)[2]) &&
            std::isnan(wider.xyz.at<cv::Vec3f>(40, 80)[2]), "New matcher settings ignored");

    StereoSimulation wave(Scene::Wave);
    CheckDepth(processor.Process(wave.Frame(0)), {192, 142, 16, 16}, 24.0 / 26);
    CheckDepth(processor.Process(wave.Frame(120)), {192, 142, 16, 16}, 4.0);
    for (const auto& bad : {cv::Mat{}, pair.colRange(0, 799), pair.colRange(0, 32)}) {
        try {
            processor.Process(bad);
            throw std::runtime_error("Invalid stereo pair accepted");
        } catch (const std::invalid_argument&) {
        }
    }

    StereoPairProcessor calibrated(RESOURCE_DIR);
    const auto rectified = calibrated.Process(pair);
    Require(rectified.xyz.size() == cv::Size(100, 75), "Unexpected calibrated image size");
}
} // namespace

int main()
{
    try {
        CheckStereo();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
