from pathlib import Path

from conan import ConanFile
from conan.errors import ConanException
from conan.tools.build import check_min_cppstd
from conan.tools.cmake import CMake, CMakeDeps, CMakeToolchain, cmake_layout
from conan.tools.files import copy


class StereoCameraVisualization(ConanFile):
    package_type = "application"
    settings = "os", "arch", "compiler", "build_type"
    options = {"with_viewer": [True, False], "with_model": [True, False]}
    default_options = {
        "with_viewer": True,
        "with_model": True,
        "opencv/*:dnn": False,
        "opencv/*:gapi": False,
        "opencv/*:highgui": False,
        "opencv/*:ml": False,
        "opencv/*:objdetect": False,
        "opencv/*:photo": False,
        "opencv/*:stitching": False,
        "opencv/*:video": False,
        "opencv/*:with_eigen": False,
        "opencv/*:with_ffmpeg": False,
        "opencv/*:with_jpeg2000": False,
        "opencv/*:with_openexr": False,
        "opencv/*:with_tiff": False,
        "opencv/*:with_webp": False,
        "glew/*:with_glu": "system",
    }

    def configure(self):
        if self.settings.os == "Linux":
            self.options["opencv"].with_v4l = True

    def requirements(self):
        self.requires("opencv/4.14.0")
        self.requires("whereami/cci.20220112")
        # The 1.24.4 macOS archive only covers Apple Silicon.
        intel_mac = self.settings.os == "Macos" and self.settings.arch == "x86_64"
        self.requires("onnxruntime-cpu/1.23.2" if intel_mac else "onnxruntime-cpu/1.24.4")
        if self.options.with_model:
            self.requires("depth-anything-v2-small/4472b7362082", headers=False, libs=False, run=True)
        if self.options.with_viewer:
            self.requires("glfw/3.4")
            self.requires("glew/2.2.0")
            self.requires("glm/1.0.3")

    def build_requirements(self):
        if self.conf.get("tools.cmake.cmaketoolchain:generator", default="Ninja").startswith("Ninja"):
            self.tool_requires("ninja/1.13.2")

    def validate(self):
        check_min_cppstd(self, 17)

    def layout(self):
        cmake_layout(self, generator="Ninja")

    def generate(self):
        CMakeDeps(self).generate()
        toolchain = CMakeToolchain(self, generator="Ninja")
        toolchain.cache_variables["WITH_VIEWER"] = bool(self.options.with_viewer)
        toolchain.cache_variables["WITH_MODEL"] = bool(self.options.with_model)

        destination = Path(self.build_folder) / self.cpp.build.bindirs[0]
        if self.options.with_model:
            resources = self.dependencies["depth-anything-v2-small"].cpp_info.resdirs[0]
            if not copy(self, "model.onnx", resources, destination / "resources"):
                raise ConanException("The Depth Anything package is missing model.onnx")

        # Install only files from the active graph when reusing a build directory.
        libraries = []
        licenses = []
        for requirement, dependency in self.dependencies.host.items():
            if not dependency.package_folder:
                continue
            notices = destination / "licenses" / dependency.ref.name
            if copy(self, "*", Path(dependency.package_folder) / "licenses", notices):
                licenses.append(notices.as_posix())
            if requirement.run:
                info = dependency.cpp_info.aggregated_components()
                for folder in info.bindirs:
                    libraries.extend(copy(self, "*.dll", folder, destination, keep_path=False))
                for folder in info.libdirs:
                    libraries.extend(copy(self, ["*.dylib", "*.so*"], folder, destination, keep_path=False))
        toolchain.cache_variables["RUNTIME_LIBRARIES"] = ";".join(Path(p).as_posix() for p in libraries)
        toolchain.cache_variables["DEPENDENCY_LICENSES"] = ";".join(licenses)
        toolchain.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()
