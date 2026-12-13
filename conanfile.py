from conan import ConanFile
from conan.tools.cmake import CMake, CMakeDeps, CMakeToolchain, cmake_layout


class StereoCameraVisualization(ConanFile):
    package_type = "application"
    settings = "os", "arch", "compiler", "build_type"
    options = {"with_viewer": [True, False]}
    default_options = {
        "with_viewer": True,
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
        if self.options.with_viewer:
            self.requires("glfw/3.4")
            self.requires("glew/2.2.0")
            self.requires("glm/1.0.3")

    def layout(self):
        cmake_layout(self)

    def generate(self):
        CMakeDeps(self).generate()
        toolchain = CMakeToolchain(self)
        toolchain.cache_variables["WITH_VIEWER"] = bool(self.options.with_viewer)
        toolchain.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()
