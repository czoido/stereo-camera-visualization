#include "stereo_pair_processor.hpp"

#include <cmath>
#include <limits>
#include <opencv2/imgproc.hpp>
#include <stdexcept>
#include <string>

namespace {
constexpr double camera_scale = 0.25;

cv::FileStorage OpenCalibration(const std::filesystem::path& path)
{
    cv::FileStorage file(path.string(), cv::FileStorage::READ);
    if (!file.isOpened())
        throw std::runtime_error("Cannot open calibration file " + path.string());
    return file;
}

cv::Mat ReadMatrix(const cv::FileStorage& file, const std::string& key)
{
    cv::Mat matrix;
    file[key] >> matrix;
    if (matrix.empty() || matrix.channels() != 1 || !cv::checkRange(matrix))
        throw std::runtime_error("Missing or invalid calibration matrix " + key);
    matrix.convertTo(matrix, CV_64F);
    return matrix;
}
} // namespace

StereoPairProcessor::StereoPairProcessor(double focal_length, double baseline)
    : focal_length_(focal_length), baseline_(baseline)
{
    if (!std::isfinite(focal_length) || !std::isfinite(baseline) || focal_length <= 0 || baseline <= 0)
        throw std::invalid_argument("Focal length and baseline must be finite and positive");
}

StereoPairProcessor::StereoPairProcessor(const std::filesystem::path& calibration_dir)
{
    try {
        auto intrinsics = OpenCalibration(calibration_dir / "intrinsics.yml");
        auto extrinsics = OpenCalibration(calibration_dir / "extrinsics.yml");
        for (int i = 0; i < 2; ++i) {
            const auto eye = std::to_string(i + 1);
            auto& camera = camera_[i];
            camera = ReadMatrix(intrinsics, "M" + eye);
            if (camera.size() != cv::Size(3, 3) || camera.at<double>(0, 0) <= 0 ||
                camera.at<double>(1, 1) <= 0 || camera.at<double>(2, 0) != 0 ||
                camera.at<double>(2, 1) != 0 || camera.at<double>(2, 2) != 1)
                throw std::runtime_error("Invalid intrinsic matrix M" + eye);
            camera.rowRange(0, 2) *= camera_scale;
            distortion_[i] = ReadMatrix(intrinsics, "D" + eye);
            const int count = distortion_[i].checkVector(1);
            if (count != 4 && count != 5 && count != 8 && count != 12 && count != 14)
                throw std::runtime_error("Invalid distortion coefficients D" + eye);
        }
        rotation_ = ReadMatrix(extrinsics, "R");
        translation_ = ReadMatrix(extrinsics, "T");
        if (rotation_.size() != cv::Size(3, 3) || std::abs(cv::determinant(rotation_) - 1) > 1e-3 ||
            cv::norm(rotation_.t() * rotation_ - cv::Mat::eye(3, 3, CV_64F)) > 1e-3)
            throw std::runtime_error("Invalid rotation matrix R");
        if (translation_.checkVector(1) != 3 || translation_.at<double>(0) >= 0)
            throw std::runtime_error("Expected a left-to-right translation vector T with negative X");
        translation_ = translation_.reshape(1, 3);
    } catch (const cv::Exception& error) {
        throw std::runtime_error("Invalid calibration in " + calibration_dir.string() + ": " + error.what());
    }
}

void StereoPairProcessor::PrepareGeometry(cv::Size size)
{
    if (prepared_size_ == size)
        return;

    if (camera_[0].empty()) {
        // With coincident principal points, Z = focal_length * baseline / disparity.
        reprojection_ = cv::Mat(cv::Matx44d(
            1, 0, 0, -(size.width - 1) * 0.5,
            0, 1, 0, -(size.height - 1) * 0.5,
            0, 0, 0, focal_length_,
            0, 0, 1 / baseline_, 0));
    } else {
        cv::Mat rectification[2], projection[2];
        cv::stereoRectify(camera_[0], distortion_[0], camera_[1], distortion_[1], size,
                          rotation_, translation_, rectification[0], rectification[1],
                          projection[0], projection[1], reprojection_, cv::CALIB_ZERO_DISPARITY);
        if (!cv::checkRange(reprojection_) || projection[1].at<double>(0, 3) >= 0)
            throw std::runtime_error("Calibration must describe a horizontal stereo pair");
        for (int i = 0; i < 2; ++i)
            cv::initUndistortRectifyMap(camera_[i], distortion_[i], rectification[i], projection[i],
                                        size, CV_32FC2, map_[i], cv::noArray());
    }
    prepared_size_ = size;
}

DepthFrame StereoPairProcessor::Process(const cv::Mat& pair, int num_disparities, int block_size)
{
    if (pair.empty() || pair.dims != 2 || pair.type() != CV_8UC3 || pair.cols % 2 != 0)
        throw std::invalid_argument("Expected a non-empty, even-width, side-by-side 8-bit BGR pair");
    if (num_disparities <= 0 || num_disparities % 16 != 0 || num_disparities > 2048)
        throw std::invalid_argument("Disparity count must be a positive multiple of 16 up to 2048");
    if (block_size <= 0 || block_size > 15 || block_size % 2 == 0)
        throw std::invalid_argument("Block size must be odd and between 1 and 15");

    const int width = pair.cols / 2;
    cv::Size size(width, pair.rows);
    if (!camera_[0].empty())
        size = cv::Size(cvRound(width * camera_scale), cvRound(pair.rows * camera_scale));
    if (size.width <= num_disparities + block_size / 2 || size.height < block_size)
        throw std::invalid_argument("Stereo images are too small for this disparity count and block size");
    PrepareGeometry(size);

    cv::Mat eyes[] = {pair.colRange(0, width), pair.colRange(width, pair.cols)};
    if (!camera_[0].empty()) {
        for (int i = 0; i < 2; ++i) {
            cv::Mat scaled;
            cv::resize(eyes[i], scaled, size, 0, 0, cv::INTER_AREA);
            cv::remap(scaled, eyes[i], map_[i], cv::noArray(), cv::INTER_LINEAR);
        }
    }

    if (!matcher_ || matcher_->getNumDisparities() != num_disparities ||
        matcher_->getBlockSize() != block_size) {
        const int area = block_size * block_size;
        matcher_ = cv::StereoSGBM::create(0, num_disparities, block_size, 8 * area, 32 * area);
        matcher_->setUniquenessRatio(5);
    }
    cv::Mat left, right, raw, disparity, intensity;
    cv::cvtColor(eyes[0], left, cv::COLOR_BGR2GRAY);
    cv::cvtColor(eyes[1], right, cv::COLOR_BGR2GRAY);
    matcher_->compute(left, right, raw);
    // StereoSGBM returns signed fixed-point values with four fractional bits.
    raw.convertTo(disparity, CV_32F, 1.0 / 16);
    const cv::Mat invalid = disparity <= 0;

    DepthFrame frame;
    frame.color = eyes[0].isContinuous() ? eyes[0] : eyes[0].clone();
    cv::reprojectImageTo3D(disparity, frame.xyz, reprojection_);
    frame.xyz.setTo(cv::Scalar::all(std::numeric_limits<float>::quiet_NaN()), invalid);
    disparity.convertTo(intensity, CV_8U, 255.0 / num_disparities);
    cv::applyColorMap(intensity, frame.preview, cv::COLORMAP_TURBO);
    frame.preview.setTo(cv::Scalar::all(0), invalid);
    return frame;
}
