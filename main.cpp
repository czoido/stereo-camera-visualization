#include "stereo_pair_processor.hpp"
#include "stereo_simulation.hpp"
#ifdef WITH_VIEWER
#include "opengl_viewer.hpp"
#endif

#include <charconv>
#include <filesystem>
#include <iostream>
#include <opencv2/videoio.hpp>
#include <optional>
#include <stdexcept>
#include <string_view>

namespace {
struct Options {
    Scene scene = Scene::Layers;
    std::optional<int> device;
    std::filesystem::path calibration;
    int frames = 0;
#ifdef WITH_VIEWER
    bool headless = false;
#else
    bool headless = true;
#endif
};

constexpr std::string_view usage = R"(Usage: stereo-camera-visualization [source] [options]

Sources (select one)
  --simulate layers|wave    Animated stereo pair (default: layers)
  --stereo INDEX            Side-by-side stereo camera, left eye first

Options
  --calibration DIR         Directory with intrinsics.yml and extrinsics.yml for --stereo
  --headless                Run without a display (defaults to one frame)
  --frames N                Stop after N frames
  --help                    Show this help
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
        } else if (arg == "--stereo") {
            ++sources;
            options.device = ParseNumber(value(), 0);
        } else if (arg == "--calibration") {
            options.calibration = value();
        } else if (arg == "--headless") {
            options.headless = true;
        } else if (arg == "--frames") {
            options.frames = ParseNumber(value(), 1);
        } else {
            throw std::invalid_argument("Unknown option: " + std::string(arg));
        }
    }
    if (sources > 1)
        throw std::invalid_argument("Choose only one input source");
    if (!options.calibration.empty() && !options.device)
        throw std::invalid_argument("--calibration requires --stereo");
    if (options.headless && !options.frames)
        options.frames = 1;
    return options;
}

void Run(const Options& options)
{
    std::optional<StereoSimulation> simulation;
    std::optional<StereoPairProcessor> processor;
    cv::VideoCapture camera;
    if (options.device) {
        processor.emplace(options.calibration.empty() ? std::filesystem::path(RESOURCE_DIR) : options.calibration);
        if (!camera.open(*options.device))
            throw std::runtime_error("Cannot open camera " + std::to_string(*options.device));
    } else {
        simulation.emplace(options.scene);
        processor.emplace(StereoSimulation::focal_length, StereoSimulation::baseline);
    }

#ifdef WITH_VIEWER
    std::optional<OpenGLViewer> viewer;
    if (!options.headless)
        viewer.emplace(RESOURCE_DIR, true);
#endif
    int disparities = 48, block_size = 5;
    DepthFrame frame;
    int count = 0;
    while (!options.frames || count < options.frames) {
        cv::Mat input;
        if (simulation)
            input = simulation->Frame(count);
        else if (!camera.read(input))
            throw std::runtime_error("Cannot read a frame from the camera");
        frame = processor->Process(input, disparities, block_size);
        ++count;
#ifdef WITH_VIEWER
        if (viewer) {
            viewer->RenderFrame(frame.color, frame.xyz, frame.preview);
            if (viewer->ShouldClose())
                break;
            disparities = viewer->NumDisparities();
            block_size = viewer->BlockSize();
        }
#endif
    }
    std::cout << "Processed " << count << " frame(s) at " << frame.color.cols << "x" << frame.color.rows << '\n';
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
