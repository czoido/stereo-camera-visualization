#include "monocular_depth.hpp"
#include "stereo_simulation.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

int main(int argc, char** argv)
{
    if (argc != 2 || !std::filesystem::is_regular_file(argv[1])) {
        std::cout << "Download the model with cmake -P cmake/DownloadModel.cmake to test inference.\n";
        return 77;
    }
    try {
        MonocularDepth model(argv[1]);
        const auto landscape = StereoSimulation(Scene::Layers).Frame(0).colRange(0, StereoSimulation::width);
        for (bool live : {false, true}) {
            const auto frame = model.Process(landscape, live);
            if (frame.color.size() != frame.xyz.size() || frame.preview.size() != frame.xyz.size() ||
                frame.xyz.type() != CV_32FC3 || !cv::checkRange(frame.xyz))
                throw std::runtime_error("Expected aligned, finite XYZ and preview images");

            cv::Mat z;
            cv::extractChannel(frame.xyz, z, 2);
            double nearest, farthest;
            cv::minMaxLoc(z, &nearest, &farthest);
            if (nearest <= 0 || farthest - nearest < 0.1)
                throw std::runtime_error("Expected nonconstant positive depth");
            const auto center = frame.xyz.at<cv::Vec3f>(z.rows / 2, z.cols / 2);
            if (std::abs(center[0]) > 0.01 || std::abs(center[1]) > 0.01)
                throw std::runtime_error("Cloud is off the optical axis");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
