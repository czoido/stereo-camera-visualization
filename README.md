# Stereo Camera Visualization

Turn a photo or an ordinary webcam feed into an interactive 3D point cloud. [Depth Anything V2 Small](https://huggingface.co/depth-anything/Depth-Anything-V2-Small) runs locally on the CPU. The OpenGL viewer draws the points with a cyan tint inspired by Radiohead's [House of Cards](https://www.youtube.com/watch?v=8nTFjVm9sTQ).

![A tilted point cloud of a sunset over layered hills, with its relative depth map in the corner](media/point-cloud.jpg)

This view uses only [one image](media/landscape.png). Drag to orbit and press **C** twice to see the depth map. Monocular depth is relative. Its scale can change between frames, so use it for visualization and avoid interpreting the coordinates as meters.

## Build

Start in the repository root with a C++17 compiler, CMake 3.24 or newer and Python 3.12. The interactive viewer requires OpenGL 3.3. On Windows, install the Visual Studio 2022 C++ tools. On macOS, install the Xcode Command Line Tools.

The build uses Ninja and the exact Conan commit from [conan-io/conan#20609](https://github.com/conan-io/conan/pull/20609). Keep the development version's cache separate from other Conan installations.

**macOS and Linux**

```sh
python3 -m venv .venv
source .venv/bin/activate
export CONAN_HOME="$PWD/build/conan-home"
```

**Windows PowerShell**

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\Activate.ps1
$env:CONAN_HOME = "$PWD\build\conan-home"
```

**All platforms**

```sh
python -m pip install -r requirements-build.txt
conan profile detect --exist-ok
cmake -P cmake/DownloadModel.cmake
conan build . --build=missing -c tools.cmake.cmaketoolchain:generator=Ninja
ctest --preset conan-release --output-on-failure
```

On Linux the viewer needs X11, OpenGL and GLU development packages. To let Conan install missing system packages, append `-c tools.system.package_manager:mode=install -c tools.system.package_manager:sudo=True` to the build command. To omit the viewer and its dependencies, append `-o "&:with_viewer=False"` instead.

Conan uses [conan.lock](conan.lock) for OpenCV, GLFW, GLEW, GLM and their dependencies. The first build may compile OpenCV from source. CMake looks for an installed ONNX Runtime package and otherwise downloads a SHA-256 verified CPU build from [Microsoft](https://github.com/microsoft/onnxruntime/releases). The build copies the calibration and shader files into the build tree.

The model download verifies a pinned [quantized ONNX export](https://huggingface.co/onnx-community/depth-anything-v2-small/tree/4472b7362082ad9968fee890ca0f1e5aca36b93d/onnx) of about 27 MB. You can skip this step for simulations and calibrated stereo. To use a compatible local file, pass `--model PATH` with `--image` or `--camera`. Inference needs no network access.

## Run

Try the included image first, then replace the path with a photo or use your webcam. On Windows, append `.exe` to the executable name.

```sh
./build/Release/stereo-camera-visualization --image media/landscape.png
./build/Release/stereo-camera-visualization --camera 0
```

Choose one source. Running without arguments starts the landscape simulation without opening a camera.

| Source | Behavior |
| --- | --- |
| `--image PATH` | Estimate depth once from a JPEG or PNG and explore it interactively. |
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

After editing C++ sources, run `cmake --build --preset conan-release` and `ctest --preset conan-release --output-on-failure` in the activated environment. Rerun the Conan build after changing dependencies, build options or downloading the model for the first time.

[GitHub Actions](.github/workflows/ci.yml) builds on Linux, macOS and Windows. The tests cover simulated depths, calibration, invalid inputs, model inference and exports. The Linux job also runs the viewer under Xvfb with software rendering.
