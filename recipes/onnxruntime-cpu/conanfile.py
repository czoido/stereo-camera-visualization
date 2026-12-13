from pathlib import Path

from conan import ConanFile
from conan.errors import ConanException, ConanInvalidConfiguration
from conan.tools.files import copy, get
from conan.tools.scm import Version


class OnnxRuntimeCpu(ConanFile):
    name = "onnxruntime-cpu"
    license = "MIT"
    homepage = "https://onnxruntime.ai/"
    package_type = "shared-library"
    settings = "os", "arch"

    @property
    def _archive(self):
        platforms = self.conan_data["sources"].get(str(self.version), {})
        return platforms.get(str(self.settings.os), {}).get(str(self.settings.arch))

    def validate(self):
        if not self._archive:
            raise ConanInvalidConfiguration(
                f"No ONNX Runtime CPU {self.version} archive for {self.settings.os}/{self.settings.arch}"
            )
        if self.settings.os == "Macos":
            minimum = "14.0" if self.settings.arch == "armv8" else "13.4"
            target = self.settings.get_safe("os.version")
            if target and Version(target) < minimum:
                raise ConanInvalidConfiguration(f"ONNX Runtime {self.version} requires macOS {minimum} or later")

    def package_id(self):
        # All supported deployment targets use the same archive for each architecture.
        self.info.settings.rm_safe("os.version")
        self.info.settings.rm_safe("os.sdk_version")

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
        elif self.settings.os == "Macos":
            dylib = f"libonnxruntime.{self.version}.dylib"
            copy(self, dylib, source / "lib", package / "lib")
            (package / "lib/libonnxruntime.dylib").symlink_to(dylib)
        else:
            copy(self, "libonnxruntime*.so*", source / "lib", package / "lib")

        library = {"Macos": "libonnxruntime.dylib", "Linux": "libonnxruntime.so", "Windows": "onnxruntime.lib"}
        if not (package / "include/onnxruntime_cxx_api.h").is_file() or not (
            package / "lib" / library[str(self.settings.os)]
        ).is_file():
            raise ConanException("ONNX Runtime archive is missing headers or the link library")
        if self.settings.os == "Windows" and not (package / "bin/onnxruntime.dll").is_file():
            raise ConanException("ONNX Runtime archive is missing onnxruntime.dll")

    def package_info(self):
        self.cpp_info.libs = ["onnxruntime"]
        self.cpp_info.set_property("cmake_file_name", "onnxruntime")
        self.cpp_info.set_property("cmake_target_name", "onnxruntime::onnxruntime")
