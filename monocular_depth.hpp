#pragma once

#include "depth_frame.hpp"

#include <filesystem>
#include <onnxruntime_cxx_api.h>

class MonocularDepth {
public:
    explicit MonocularDepth(const std::filesystem::path& model);
    DepthFrame Process(const cv::Mat& image, bool live);

private:
    Ort::Env environment_{ORT_LOGGING_LEVEL_WARNING, "depth"};
    Ort::Session session_;
};
