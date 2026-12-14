#include "monocular_depth.hpp"

#include <algorithm>
#include <array>
#include <opencv2/imgproc.hpp>
#include <stdexcept>
#include <vector>

namespace {
cv::Size Fit(cv::Size source, int long_edge, int multiple)
{
    const double scale = double(long_edge) / std::max(source.width, source.height);
    const auto fit = [&](int size) { return multiple * std::max(1, cvRound(size * scale / multiple)); };
    return {fit(source.width), fit(source.height)};
}

std::vector<float> PrepareInput(const cv::Mat& image, cv::Size size)
{
    cv::Mat resized;
    cv::resize(image, resized, size, 0, 0, cv::INTER_CUBIC);
    // Depth Anything V2 takes ImageNet-normalized RGB in planar order.
    constexpr float mean[] = {0.485f, 0.456f, 0.406f};
    constexpr float deviation[] = {0.229f, 0.224f, 0.225f};
    std::vector<float> input(3 * size.area());
    for (int y = 0; y < size.height; ++y) {
        const auto* row = resized.ptr<cv::Vec3b>(y);
        for (int x = 0; x < size.width; ++x) {
            for (int c = 0; c < 3; ++c) {
                input[c * size.area() + y * size.width + x] =
                    (row[x][2 - c] / 255.f - mean[c]) / deviation[c];
            }
        }
    }
    return input;
}
} // namespace

MonocularDepth::MonocularDepth(const std::filesystem::path& model)
    : session_(nullptr)
{
    if (model.empty())
        throw std::runtime_error("No default model configured. Supply --model PATH.");
    if (!std::filesystem::is_regular_file(model))
        throw std::runtime_error("Missing model " + model.string() + ". Supply --model PATH.");
    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(4);
    session_ = Ort::Session(environment_, model.c_str(), options);
}

DepthFrame MonocularDepth::Process(const cv::Mat& image, bool live)
{
    if (image.empty() || image.type() != CV_8UC3)
        throw std::invalid_argument("Expected a non-empty 8-bit BGR image");

    // Keep the aspect ratio up to the backbone's 14-pixel patch grid.
    const auto size = Fit(image.size(), live ? 294 : 518, 14);
    auto input = PrepareInput(image, size);
    const std::array<int64_t, 4> shape{1, 3, size.height, size.width};
    const auto memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    auto tensor = Ort::Value::CreateTensor<float>(memory, input.data(), input.size(), shape.data(), shape.size());
    const char* inputs[] = {"pixel_values"};
    const char* outputs[] = {"predicted_depth"};
    auto result = session_.Run(Ort::RunOptions{nullptr}, inputs, &tensor, 1, outputs, 1);
    const auto info = result[0].GetTensorTypeAndShapeInfo();
    const auto dims = info.GetShape();
    if (info.GetElementType() != ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT || dims.size() != 3 ||
        dims[0] != 1 || dims[1] != size.height || dims[2] != size.width)
        throw std::runtime_error("Expected a Depth Anything V2 depth map matching the input resolution");

    const cv::Mat prediction(size, CV_32F, result[0].GetTensorMutableData<float>());
    if (!cv::checkRange(prediction))
        throw std::runtime_error("Model produced a non-finite depth map");

    DepthFrame frame;
    cv::resize(image, frame.color, Fit(image.size(), 420, 1), 0, 0, cv::INTER_AREA);
    cv::Mat inverse, intensity;
    cv::resize(prediction, inverse, frame.color.size(), 0, 0, cv::INTER_LINEAR);
    cv::normalize(inverse, inverse, 0, 1, cv::NORM_MINMAX);
    inverse.convertTo(intensity, CV_8U, 255);
    cv::applyColorMap(intensity, frame.preview, cv::COLORMAP_TURBO);

    // Relative inverse depth has no metric scale. Use a virtual pinhole camera
    // and bound the visible surface to 0.8..4 scene units for orbiting.
    const float focal = 0.75f * std::max(inverse.cols, inverse.rows);
    frame.xyz.create(inverse.size(), CV_32FC3);
    for (int y = 0; y < inverse.rows; ++y) {
        const float* row = inverse.ptr<float>(y);
        auto* points = frame.xyz.ptr<cv::Vec3f>(y);
        for (int x = 0; x < inverse.cols; ++x) {
            const float z = 1.f / (0.25f + row[x]);
            points[x] = {(x - (inverse.cols - 1) * 0.5f) * z / focal,
                         (y - (inverse.rows - 1) * 0.5f) * z / focal, z};
        }
    }
    return frame;
}
