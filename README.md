# Stereo Camera Visualization

Turn video, photos or a webcam feed into an interactive 3D point cloud. [Depth Anything V2 Small](https://huggingface.co/depth-anything/Depth-Anything-V2-Small) estimates depth locally on the CPU. The OpenGL viewer combines an orbiting camera, luminous scan lines and gusts of wind in a style inspired by Radiohead's [House of Cards](https://www.youtube.com/watch?v=8nTFjVm9sTQ).

[![Gusts of wind sweep glowing cyan particles from a dancer's silhouette](media/dance.webp)](media/dance.mp4?raw=true)

**[Watch the dance demo](media/dance.mp4?raw=true)** · 7.2 seconds · 720p · 25 fps · silent

The viewer rendered all 180 frames from [Olia Danilevich's footage on Pexels](https://www.pexels.com/video/street-girl-dancing-dance-4540332/). The source footage is covered by the [Pexels License](https://www.pexels.com/license/) and [terms of service](https://www.pexels.com/terms-of-service/). The repository includes the rendered video and its animated preview. The source clip stays in your local build directory.

## Build

Start in the repository root with a C++17 compiler, CMake 3.24 or newer and Python 3.12. The interactive viewer requires OpenGL 3.3. On Windows, install the Visual Studio 2022 C++ tools. On macOS, install the Xcode Command Line Tools.

The build and CI use the stable Conan release pinned in [requirements-build.txt](requirements-build.txt). Conan provides Ninja and the dependencies listed in [conan.lock](conan.lock).

**macOS and Linux**

```sh
python3 -m venv .venv
source .venv/bin/activate
cppstd=gnu17
```

**Windows PowerShell**

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\Activate.ps1
$cppstd = "17"
```

**All platforms**

On Apple Silicon with Apple Clang 21, the [optional compatibility rule](#reuse-conancenter-binaries-on-apple-silicon) can save a source build of ONNX Runtime. Enable it before detecting the profile.

```sh
python -m pip install -r requirements-build.txt
conan profile detect --exist-ok
conan export recipes/depth-anything-v2-small
conan build . --build=missing -s:a compiler.cppstd=$cppstd
ctest --preset conan-release --output-on-failure --no-tests=error
```

The `-s:a` setting selects C++17 for both the application and its build tools. Use `gnu17` with GCC or Apple Clang and `17` with MSVC.

On Linux the viewer needs X11, OpenGL and GLU development packages. To let Conan install missing system packages, append `-c tools.system.package_manager:mode=install -c tools.system.package_manager:sudo=True` to the build command. To omit the viewer and its dependencies, append `-o "&:with_viewer=False"` instead.

The only [local recipe](recipes/depth-anything-v2-small) packages the depth model. Export it once and whenever it changes. The application links [ONNX Runtime 1.24.4 from ConanCenter](https://conan.io/center/recipes/onnxruntime) statically by default. Conan builds dependencies from source when compatible binaries are unavailable. The first build can take a while, especially for OpenCV and ONNX Runtime.

Conan also verifies and caches the [quantized ONNX model](https://huggingface.co/onnx-community/depth-anything-v2-small/tree/4472b7362082ad9968fee890ca0f1e5aca36b93d/onnx) of about 27 MB. For simulations, calibrated stereo or a local model, append `-o "&:with_model=False"` to skip this download. Pass `--model PATH` with `--image`, `--video` or `--camera` to select a compatible file at runtime. Inference works offline.

### Reuse ConanCenter binaries on Apple Silicon

The [compatibility plugin](conan/extensions/plugins/compatibility/compatibility.py) lets Apple Clang 21 use the Apple Clang 17 binaries for ONNX Runtime and nine of its dependencies. It applies only to static Release packages for macOS ARM64, with `gnu17` and libc++ for C++ code. Conan still looks for an exact match first and uses the detected compiler for source builds.

To opt in, run these commands after installing Conan and before `conan profile detect`. Use a project-local cache because installing a plugin replaces the compatibility policy in the selected Conan home.

```sh
export CONAN_HOME="$PWD/build/conan-home"
conan config install ./conan
```

In a new shell, set the same `CONAN_HOME` before running Conan. The lockfile pins zlib 1.3.2, libcurl 8.18.0, Boost 1.89.0 and the Eigen recipe revision used by the ConanCenter binary. Check binary availability when updating these dependencies.

### Run without a Conan cache

After building, install into an empty directory to collect the executable, shared libraries, resources and dependency licenses.

```sh
cmake --install build/Release --prefix build/package
./build/package/stereo-camera-visualization --headless --image media/landscape.png
```

You can move the entire `build/package` directory to a compatible system with the same OS and architecture. The application locates its model, shaders and calibration files relative to the executable. Paths supplied on the command line are relative to the working directory. On Windows, append `.exe` to the executable name.

## Run the dance demo

After building with the model, put [FFmpeg](https://ffmpeg.org/download.html) on your PATH. Run the first command once to download the [Conan clip](https://github.com/conan-io/examples2/blob/7dde8189b55ec05694671da9eb08a15ff6d3d111/examples/libraries/tensorflow-lite/pose-estimation/assets/dancing.mp4), verify its SHA-256 and convert it to Motion JPEG in `build/dance`. On Windows, append `.exe` to the executable name.

```sh
cmake -P cmake/PrepareDemo.cmake
./build/Release/stereo-camera-visualization --video build/dance/dancing.avi --scan --wind --orbit
```

Press **F** to toggle the wind, **G** to toggle the scan effect or **Space** to pause the camera and take control. These effects work independently with any input.

The wind changes direction every 3.6 seconds. Each gust peels points off the surface. They keep moving through eddies and leave short trails as they fade. The surface fills back in from the latest frame. Wind affects the view and recordings only. The exported depth map and PLY retain the measured or estimated geometry.

The built-in decoder reads Motion JPEG AVI on every platform. Other codecs depend on the local OpenCV video backend. To convert your own clip, run `ffmpeg -i input.mp4 -an -c:v mjpeg -q:v 4 build/input.avi` and pass `--video build/input.avi`.

### Record a video

Interactive playback loops and can skip frames when inference falls behind. For a complete render, use `--record` with a new or empty directory. The viewer uses a hidden OpenGL window, so it still needs a display. It writes one 1280 × 720 PNG per frame and stops at the end of the video or the requested `--frames` limit.

```sh
./build/Release/stereo-camera-visualization --video build/dance/dancing.avi --scan --wind --orbit --record build/frames
ffmpeg -framerate 25 -i build/frames/frame-%06d.png -c:v libx264 -preset slow -crf 19 -pix_fmt yuv420p -movflags +faststart build/dance.mp4
```

Use the source frame rate when encoding other videos. The camera follows video time, so slower rendering does not change the recorded motion.

## Other inputs

Try the [included landscape](media/landscape.png) and press **C** twice to see [its depth map](media/point-cloud.jpg). Monocular depth is relative. Its scale can change between frames, so avoid interpreting the coordinates as meters.

```sh
./build/Release/stereo-camera-visualization --image media/landscape.png
./build/Release/stereo-camera-visualization --camera 0
```

Choose one source. Running without arguments starts the landscape simulation without opening a camera.

| Source | Behavior |
| --- | --- |
| `--image PATH` | Estimate depth once from a JPEG or PNG and explore it interactively. |
| `--video PATH` | Reconstruct a point cloud for each video frame. |
| `--camera INDEX` | Process a single webcam stream at a reduced inference resolution. |
| `--simulate layers` | Animate a landscape with four known depths from 0.8 to 4 meters. |
| `--simulate wave` | Reconstruct an undulating surface from a textured stereo pair. |
| `--stereo INDEX` | Read a calibrated, side-by-side stereo camera with the left eye first. |

Both simulations generate a new image pair for each frame and run the same OpenCV StereoSGBM matcher as the stereo camera. Each animation loops after 240 frames.

For stereo capture, supply `--calibration DIR` with OpenCV files `intrinsics.yml` (M1, D1, M2, D2) and `extrinsics.yml` (R, T). The bundled files are from the original ELP-960P2CAM-V90 setup. Use calibration for your camera and capture resolution. Processing scales each eye to a quarter of its original width and height. Coordinates use the units of the translation vector T.

## Controls

| Input | Action |
| --- | --- |
| Left drag and scroll | Orbit the cloud and zoom |
| Space | Start or stop the automatic orbit |
| G | Toggle luminous scan lines and drifting particles |
| F | Toggle wind and particle trails |
| W/S, A/D, O/P | Move forward/back, left/right, up/down |
| C | Cycle through the input image, depth preview and no overlay |
| R, Esc | Reset the view or close the window |
| Left/right arrows | Adjust the disparity range in stereo and simulation modes |
| Up/down arrows | Adjust the stereo matching block size |

## Export without a display

```sh
./build/Release/stereo-camera-visualization --image media/landscape.png --headless --output build/demo
./build/Release/stereo-camera-visualization --simulate wave --headless --frames 60 --output build/wave
```

Headless runs process one frame by default. With a viewer, `--frames N` closes the window after N frames. On exit, `--output DIR` writes or replaces three files from the last frame.

- `color.png` contains the color samples used for the cloud.
- `depth.png` is a false-color preview. Black marks unmatched stereo pixels.
- `cloud.ply` contains finite XYZ points with positive depth, original RGB colors and a comment identifying the units. X points right, Y down and Z away from the camera.

## Development

After editing C++ sources, run `cmake --build --preset conan-release` and `ctest --preset conan-release --output-on-failure`. Rerun the Conan build after changing dependencies or build options.

[GitHub Actions](.github/workflows/ci.yml) builds on Linux, macOS and Windows. The tests cover simulated depths, calibration, invalid inputs, model inference, video decoding, camera motion and exports. The Linux job also records a synthetic clip under Xvfb with software rendering and tests a build without the viewer or the default model. Tests do not download the dance footage.
