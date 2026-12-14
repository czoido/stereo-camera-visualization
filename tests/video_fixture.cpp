#include "stereo_simulation.hpp"

#include <opencv2/videoio.hpp>

int main()
{
    const StereoSimulation scene(Scene::Layers);
    const cv::Size size(StereoSimulation::width, StereoSimulation::height);
    cv::VideoWriter video("simulation.avi", cv::CAP_OPENCV_MJPEG,
                          cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), 25, size);
    if (!video.isOpened())
        return 1;
    for (int i = 0; i < 3; ++i)
        video.write(scene.Frame(i * 30).colRange(0, size.width));
    return 0;
}
