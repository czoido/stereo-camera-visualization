#include "depth_frame.hpp"

#include <algorithm>
#include <fstream>
#include <locale>
#include <opencv2/imgcodecs.hpp>
#include <stdexcept>

void DepthFrame::Save(const std::filesystem::path& directory, const char* units) const
{
    std::filesystem::create_directories(directory);
    if (!cv::imwrite((directory / "color.png").string(), color) ||
        !cv::imwrite((directory / "depth.png").string(), preview))
        throw std::runtime_error("Cannot write PNG files in " + directory.string());

    const auto count = std::count_if(xyz.begin<cv::Vec3f>(), xyz.end<cv::Vec3f>(), ValidPoint);
    const auto path = directory / "cloud.ply";
    std::ofstream out(path);
    if (!out)
        throw std::runtime_error("Cannot create " + path.string());
    out.imbue(std::locale::classic());
    out << "ply\nformat ascii 1.0\ncomment units " << units << "\nelement vertex " << count
        << "\nproperty float x\nproperty float y\nproperty float z\n"
           "property uchar red\nproperty uchar green\nproperty uchar blue\nend_header\n";
    for (int y = 0; y < xyz.rows; ++y) {
        const auto* points = xyz.ptr<cv::Vec3f>(y);
        const auto* colors = color.ptr<cv::Vec3b>(y);
        for (int x = 0; x < xyz.cols; ++x) {
            const auto& p = points[x];
            if (!ValidPoint(p))
                continue;
            const auto& bgr = colors[x];
            out << p[0] << ' ' << p[1] << ' ' << p[2] << ' '
                << int(bgr[2]) << ' ' << int(bgr[1]) << ' ' << int(bgr[0]) << '\n';
        }
    }
    out.close();
    if (!out)
        throw std::runtime_error("Failed to finish writing " + path.string());
}
