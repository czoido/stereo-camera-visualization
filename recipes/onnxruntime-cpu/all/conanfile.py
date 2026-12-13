from pathlib import Path

from conan import ConanFile
from conan.errors import ConanException, ConanInvalidConfiguration
from conan.tools.files import copy, get


class OnnxRuntimeCpu(ConanFile):
    name = "onnxruntime-cpu"
    license = "MIT"
    homepage = "https://onnxruntime.ai/"
    package_type = "shared-library"
    settings = "os", "arch"

    @property
    def _archive(self):
        platforms = self.conan_data["sources"][self.version]
        return platforms.get(str(self.settings.os), {}).get(str(self.settings.arch))

    def validate(self):
        if not self._archive:
            raise ConanInvalidConfiguration(
                f"No ONNX Runtime CPU archive for {self.settings.os}/{self.settings.arch}"
            )

    def build(self):
        get(self, **self._archive)

    def package(self):
        # Some archives prefix the top-level directory with "./".
        source, = Path(self.build_folder).glob("onnxruntime-*")
        package = Path(self.package_folder)
        copy(self, "LICENSE", source, package / "licenses")
        copy(self, "ThirdPartyNotices.txt", source, package / "licenses")
        copy(self, "*.h", source / "include", package / "include")
        if self.settings.os == "Windows":
            copy(self, "*.lib", source / "lib", package / "lib")
            copy(self, "*.dll", source / "lib", package / "bin")
        else:
            copy(self, "libonnxruntime*", source / "lib", package / "lib", excludes="*.dSYM/*")

        library = {"Macos": "libonnxruntime.dylib", "Linux": "libonnxruntime.so", "Windows": "onnxruntime.lib"}
        if not (package / "include/onnxruntime_cxx_api.h").is_file() or not (
            package / "lib" / library[str(self.settings.os)]
        ).is_file():
            raise ConanException("ONNX Runtime archive is missing headers or the link library")

    def package_info(self):
        self.cpp_info.libs = ["onnxruntime"]
        self.cpp_info.set_property("cmake_file_name", "onnxruntime")
        self.cpp_info.set_property("cmake_target_name", "onnxruntime::onnxruntime")
