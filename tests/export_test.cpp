#include "depth_frame.hpp"

#include <fstream>
#include <iostream>
#include <limits>
#include <opencv2/imgcodecs.hpp>
#include <stdexcept>
#include <string>

int main()
{
    try {
        DepthFrame frame;
        frame.color = cv::Mat(1, 3, CV_8UC3, cv::Scalar(10, 20, 30));
        frame.preview = cv::Mat(1, 3, CV_8UC3, cv::Scalar(33, 44, 55));
        frame.xyz.create(1, 3, CV_32FC3);
        frame.xyz.at<cv::Vec3f>(0, 0) = {1, 2, 3};
        frame.xyz.at<cv::Vec3f>(0, 1) = {0, 0, -1};
        frame.xyz.at<cv::Vec3f>(0, 2) = {std::numeric_limits<float>::quiet_NaN(), 0, 1};
        frame.Save("export-test", "relative");

        std::ifstream file("export-test/cloud.ply");
        std::string line;
        bool one_point = false, relative = false;
        while (std::getline(file, line) && line != "end_header") {
            one_point |= line == "element vertex 1";
            relative |= line == "comment units relative";
        }
        if (!one_point || !relative || !std::getline(file, line) || line != "1 2 3 30 20 10" ||
            std::getline(file, line))
            throw std::runtime_error("PLY must preserve units and write only valid points in RGB order");
        if (cv::norm(cv::imread("export-test/color.png"), frame.color) != 0 ||
            cv::norm(cv::imread("export-test/depth.png"), frame.preview) != 0)
            throw std::runtime_error("Exported PNG pixels do not match the source images");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
