from pathlib import Path

from conan import ConanFile
from conan.tools.files import copy, download


class DepthAnythingSmall(ConanFile):
    name = "depth-anything-v2-small"
    version = "4472b7362082"
    license = "Apache-2.0"
    exports_sources = "LICENSE"
    homepage = "https://huggingface.co/onnx-community/depth-anything-v2-small"

    def source(self):
        download(self, **self.conan_data["sources"][self.version], filename="model.onnx")

    def package(self):
        copy(self, "LICENSE", self.source_folder, Path(self.package_folder) / "licenses")
        copy(self, "model.onnx", self.source_folder, Path(self.package_folder) / "res")

    def package_info(self):
        self.cpp_info.set_property("cmake_find_mode", "none")
        self.cpp_info.includedirs = []
        self.cpp_info.libdirs = []
        self.cpp_info.bindirs = []
        self.cpp_info.resdirs = ["res"]
