#pragma once

#include "depth_frame.hpp"

#include <filesystem>
#include <opencv2/calib3d.hpp>

class StereoPairProcessor {
public:
    // The two-parameter constructor expects a rectified stereo pair.
    StereoPairProcessor(double focal_length, double baseline);
    explicit StereoPairProcessor(const std::filesystem::path& calibration_dir);

    DepthFrame Process(const cv::Mat& pair, int num_disparities = 48, int block_size = 5);

private:
    void PrepareGeometry(cv::Size size);

    double focal_length_ = 0, baseline_ = 0;
    cv::Mat camera_[2], distortion_[2], map_[2];
    cv::Mat rotation_, translation_, reprojection_;
    cv::Size prepared_size_;
    cv::Ptr<cv::StereoSGBM> matcher_;
};
