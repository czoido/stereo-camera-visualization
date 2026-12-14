#include "monocular_depth.hpp"
#include "stereo_pair_processor.hpp"
#include "stereo_simulation.hpp"
#ifdef WITH_VIEWER
#include "opengl_viewer.hpp"
#endif

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/videoio.hpp>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <whereami.h>

namespace {
enum class Source { Camera, Image, Video, Stereo, Simulation };

struct Options {
    Source source = Source::Simulation;
    Scene scene = Scene::Layers;
    int device = 0;
    std::filesystem::path input;
    std::filesystem::path model;
    std::filesystem::path calibration;
    std::filesystem::path output;
    int frames = 0;
#ifdef WITH_VIEWER
    bool headless = false;
    ViewOptions view;
#else
    bool headless = true;
#endif
};

constexpr std::string_view usage = R"(Usage: stereo-camera-visualization [source] [options]

Sources (select one)
  --camera INDEX            Estimate relative depth from a regular webcam
  --image PATH              Estimate relative depth from a single photo
  --video PATH              Play a video file (Motion JPEG AVI on all platforms)
  --simulate layers|wave    Animated stereo pair (default: layers)
  --stereo INDEX            Side-by-side stereo camera, left eye first

Options
  --model PATH              Depth Anything V2 Small ONNX file for monocular input
  --calibration DIR         Directory with intrinsics.yml and extrinsics.yml for --stereo
  --headless                Run without a display (defaults to one frame)
  --frames N                Stop after N frames
  --output DIR              Save the last color.png, depth.png and cloud.ply
)"
#ifdef WITH_VIEWER
R"(  --orbit                   Move the camera automatically (Space)
  --scan                    Render luminous scan lines and drifting particles (G)
  --wind                    Blow particles off the cloud in gusts (F)
  --record DIR              Render a video to a new or empty folder of PNG frames
)"
#endif
R"(  --help                    Show this help
)";

int ParseNumber(std::string_view value, int minimum)
{
    int number = 0;
    const auto end = value.data() + value.size();
    const auto result = std::from_chars(value.data(), end, number);
    if (result.ec != std::errc{} || result.ptr != end || number < minimum)
        throw std::invalid_argument("Invalid number: " + std::string(value));
    return number;
}

Options ParseOptions(int argc, char** argv)
{
    Options options;
    int sources = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        auto value = [&]() -> std::string_view {
            if (++i >= argc || std::string_view(argv[i]).substr(0, 2) == "--")
                throw std::invalid_argument("Missing value for " + std::string(arg));
            return argv[i];
        };
        if (arg == "--simulate") {
            ++sources;
            const auto scene = value();
            if (scene == "wave")
                options.scene = Scene::Wave;
            else if (scene != "layers")
                throw std::invalid_argument("Expected --simulate layers or --simulate wave");
        } else if (arg == "--image" || arg == "--video") {
            ++sources;
            options.source = arg == "--image" ? Source::Image : Source::Video;
            options.input = value();
        } else if (arg == "--stereo" || arg == "--camera") {
            ++sources;
            options.source = arg == "--stereo" ? Source::Stereo : Source::Camera;
            options.device = ParseNumber(value(), 0);
        } else if (arg == "--model") {
            options.model = value();
        } else if (arg == "--calibration") {
            options.calibration = value();
        } else if (arg == "--headless") {
            options.headless = true;
        } else if (arg == "--frames") {
            options.frames = ParseNumber(value(), 1);
        } else if (arg == "--output") {
            options.output = value();
#ifdef WITH_VIEWER
        } else if (arg == "--orbit") {
            options.view.orbit = true;
        } else if (arg == "--scan") {
            options.view.scan = true;
        } else if (arg == "--wind") {
            options.view.wind = true;
        } else if (arg == "--record") {
            options.view.record = value();
#endif
        } else {
            throw std::invalid_argument("Unknown option: " + std::string(arg));
        }
    }
    if (sources > 1)
        throw std::invalid_argument("Choose only one input source");
    if (!options.calibration.empty() && options.source != Source::Stereo)
        throw std::invalid_argument("--calibration requires --stereo");
    if (!options.model.empty() && (options.source == Source::Simulation || options.source == Source::Stereo))
        throw std::invalid_argument("--model requires --camera, --video or --image");
#ifdef WITH_VIEWER
    if (options.headless && (options.view.orbit || options.view.scan ||
                             options.view.wind || !options.view.record.empty()))
        throw std::invalid_argument("--orbit, --scan, --wind and --record require the OpenGL viewer");
    if (!options.view.record.empty() && options.source != Source::Video)
        throw std::invalid_argument("--record requires --video");
#endif
    if (options.headless && !options.frames)
        options.frames = 1;
    return options;
}

void OpenVideo(cv::VideoCapture& capture, const std::filesystem::path& path)
{
    // The built-in MJPEG decoder also works without a system media framework.
    if (!std::filesystem::is_regular_file(path))
        throw std::runtime_error("Missing video " + path.string());
    const bool mjpeg = path.extension() == ".avi" && capture.open(path.string(), cv::CAP_OPENCV_MJPEG);
    if (!mjpeg && !capture.open(path.string()))
        throw std::runtime_error("Cannot open video " + path.string() + ". Try a Motion JPEG AVI file.");
}

std::filesystem::path ResourceDirectory()
{
    const int size = wai_getExecutablePath(nullptr, 0, nullptr);
    if (size <= 0)
        throw std::runtime_error("Cannot locate the executable");
    std::string path(size, '\0');
    if (wai_getExecutablePath(path.data(), size, nullptr) != size)
        throw std::runtime_error("Cannot read the executable path");
    return std::filesystem::u8path(path).parent_path() / "resources";
}

void Run(const Options& options)
{
    const auto resources = ResourceDirectory();
    std::optional<StereoSimulation> simulation;
    std::optional<StereoPairProcessor> stereo;
    std::optional<MonocularDepth> mono;
    cv::VideoCapture capture;
    const bool video = options.source == Source::Video;
    DepthFrame frame;
    if (options.source == Source::Simulation) {
        simulation.emplace(options.scene);
        stereo.emplace(StereoSimulation::focal_length, StereoSimulation::baseline);
    } else if (options.source == Source::Stereo) {
        stereo.emplace(options.calibration.empty() ? resources : options.calibration);
    } else {
        auto model = options.model;
#ifdef WITH_MODEL
        if (model.empty())
            model = resources / "model.onnx";
#endif
        mono.emplace(model);
        if (options.source == Source::Image) {
            const auto image = cv::imread(options.input.string(), cv::IMREAD_COLOR);
            if (image.empty())
                throw std::runtime_error("Cannot read image " + options.input.string());
            frame = mono->Process(image, false);
        } else if (video) {
            OpenVideo(capture, options.input);
        }
    }
    if ((options.source == Source::Camera || options.source == Source::Stereo) && !capture.open(options.device))
        throw std::runtime_error("Cannot open camera " + std::to_string(options.device));

#ifdef WITH_VIEWER
    std::optional<OpenGLViewer> viewer;
    if (!options.headless)
        viewer.emplace(resources, stereo.has_value(), options.view);
    const bool recording = !options.view.record.empty();
    using Seconds = std::chrono::duration<double>;
    const auto start = std::chrono::steady_clock::now();
    const auto elapsed = [&] { return Seconds(std::chrono::steady_clock::now() - start).count(); };
    int video_index = 0;
    double fps = 25.0;
    double period = 10.0;
    if (video) {
        const double rate = capture.get(cv::CAP_PROP_FPS);
        if (std::isfinite(rate) && rate >= 1 && rate <= 240)
            fps = rate;
        // Fit whole camera cycles into each pass without rushing through short clips.
        const double duration = capture.get(cv::CAP_PROP_FRAME_COUNT) / fps;
        if (std::isfinite(duration) && duration >= 5.0)
            period = duration / std::max(1.0, std::round(duration / period));
    }
#else
    constexpr bool recording = false;
#endif
    int disparities = 48, block_size = 5;
    int count = 0;
    while (!options.frames || count < options.frames) {
        if (options.source != Source::Image) {
            cv::Mat input;
            if (simulation) {
                input = simulation->Frame(count);
            } else if (!capture.read(input)) {
                if (!video)
                    throw std::runtime_error("Cannot read a frame from the camera");
                if (!count)
                    throw std::runtime_error("Video contains no decodable frames");
                if (options.frames || recording)
                    break;
                OpenVideo(capture, options.input);
                if (!capture.read(input))
                    throw std::runtime_error("Cannot restart the video");
            }
            frame = mono ? mono->Process(input, options.source == Source::Camera)
                         : stereo->Process(input, disparities, block_size);
        }
        ++count;
#ifdef WITH_VIEWER
        if (viewer) {
            const double seconds = video ? video_index++ / fps : elapsed();
            if (video && !recording)
                std::this_thread::sleep_until(start + Seconds(seconds));
            viewer->RenderFrame(frame.color, frame.xyz, frame.preview, seconds, period);
            if (viewer->ShouldClose())
                break;
            disparities = viewer->NumDisparities();
            block_size = viewer->BlockSize();
            // Only interactive playback can skip late frames. Exports keep every sample.
            if (video && !recording && !options.frames) {
                const double due = elapsed() * fps;
                while (video_index + 1 <= due && capture.grab())
                    ++video_index;
            }
        }
#endif
    }
    const auto units = mono ? "relative" : simulation ? "meters" : "calibration units";
    if (!options.output.empty())
        frame.Save(options.output, units);
    std::cout << "Processed " << (options.source == Source::Image ? 1 : count) << " frame(s) at "
              << frame.color.cols << "x" << frame.color.rows << " (" << units << ")\n";
}
} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << usage;
        return 0;
    }
    try {
        Run(ParseOptions(argc, argv));
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << "\nRun with --help for usage.\n";
        return 1;
    }
}
