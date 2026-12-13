#include "stereo_simulation.hpp"

#include <array>
#include <cmath>
#include <opencv2/imgproc.hpp>

namespace {
constexpr int width = StereoSimulation::width;
constexpr int height = StereoSimulation::height;
constexpr int margin = 96;

cv::Vec3b Gradient(cv::Vec3f from, cv::Vec3f to, float t)
{
    return from + (to - from) * t;
}

cv::Vec3b AddGrain(cv::Vec3b color, int grain)
{
    for (int c = 0; c < 3; ++c)
        color[c] = cv::saturate_cast<uchar>(color[c] + grain);
    return color;
}

void Landscape(cv::Mat eye, const cv::Mat& texture, double phase, int side)
{
    // Each plane translates with its own texture. Draw the nearer plane at occlusions.
    const int sky = 6 * side;
    const int sun = 12 * side - cvRound(54 * std::sin(phase));
    const int ridge = 18 * side + cvRound(22 * std::sin(phase));
    const int hill = 30 * side + cvRound(42 * std::sin(phase));
    std::array<int, width> mountains, hills;
    for (int x = 0; x < width; ++x) {
        const double u = x + ridge;
        mountains[x] = cvRound(166 + 15 * std::sin(u * 0.042) + 5 * std::sin(u * 0.119)
                               + 2 * std::sin(u * 0.35));
        hills[x] = cvRound(234 + 14 * std::sin((x + hill) * 0.023));
    }

    for (int y = 0; y < height; ++y) {
        const auto* grain = texture.ptr<signed char>(y) + margin;
        auto* row = eye.ptr<cv::Vec3b>(y);
        const auto sunset = Gradient({78, 30, 35}, {170, 142, 254}, y / 190.f);
        const auto disc = Gradient({150, 247, 251}, {64, 106, 245}, (y - 46) / 118.f);
        const auto rock = Gradient({163, 121, 55}, {92, 48, 41}, (y - 144) / 104.f);
        const auto grass = Gradient({90, 75, 30}, {45, 28, 22}, (y - 220) / 80.f);
        for (int x = 0; x < width; ++x) {
            const int dx = x + sun - 248;
            const int dy = y - 105;
            int shift = sky;
            cv::Vec3b color = sunset;
            if (y >= hills[x]) {
                color = grass;
                shift = hill;
            } else if (y >= mountains[x]) {
                color = rock;
                shift = ridge;
            } else if (dx * dx + dy * dy <= 59 * 59) {
                color = disc;
                shift = sun;
            } else if (y < 110 && grain[x + sky] == 18 && grain[x + sky + 1] == 18) {
                color = {255, 247, 225};
            }
            row[x] = AddGrain(color, grain[x + shift]);
        }
    }
}

void Wave(cv::Mat left, cv::Mat right, const cv::Mat& texture, double phase)
{
    // Extend the surface beyond the left view to cover the right edge of the other eye.
    constexpr int columns = width + 27;
    cv::Mat surface(height, columns, CV_8UC3);
    cv::Mat map(height, width, CV_32FC2);
    std::array<float, columns> horizontal;
    for (int x = 0; x < columns; ++x)
        horizontal[x] = 5 * std::cos((x - width / 2) * CV_PI / 112 - phase);

    for (int y = 0; y < height; ++y) {
        const float vertical = 5 * std::cos((y - height / 2) * CV_PI / 82 + phase);
        const auto* grain = texture.ptr<signed char>(y);
        auto* row = surface.ptr<cv::Vec3b>(y);
        auto* samples = map.ptr<cv::Vec2f>(y);
        int target = 0;
        float previous = 0;
        for (int x = 0; x < columns; ++x) {
            const float disparity = 16 + horizontal[x] + vertical;
            const auto color = Gradient({110, 40, 40}, {195, 234, 63}, (disparity - 6) / 20);
            row[x] = AddGrain(color, grain[x]);

            // x - disparity increases monotonically. Invert it at each right-eye pixel.
            const float projected = x - disparity;
            while (target < width && target <= projected) {
                samples[target] = {x - (projected - target) / (projected - previous), float(y)};
                ++target;
            }
            previous = projected;
        }
    }
    surface.colRange(0, width).copyTo(left);
    cv::remap(surface, right, map, cv::noArray(), cv::INTER_LINEAR);
}
} // namespace

StereoSimulation::StereoSimulation(Scene scene)
    : scene_(scene), texture_(height, width + 2 * margin, CV_8SC1)
{
    cv::RNG rng(2026);
    rng.fill(texture_, cv::RNG::UNIFORM, -18, 19);
}

cv::Mat StereoSimulation::Frame(int frame_index) const
{
    cv::Mat pair(height, 2 * width, CV_8UC3);
    cv::Mat left = pair.colRange(0, width);
    cv::Mat right = pair.colRange(width, 2 * width);
    const double phase = (frame_index % 240) * (2 * CV_PI / 240);
    if (scene_ == Scene::Layers) {
        Landscape(left, texture_, phase, 0);
        Landscape(right, texture_, phase, 1);
    } else {
        Wave(left, right, texture_, phase);
    }
    return pair;
}
