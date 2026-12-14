"""Compatibility policy for this project's optional macOS Conan home."""

from conan.tools.build import supported_cppstd, supported_cstd


# ConanCenter publishes this part of the locked ONNX Runtime graph for Apple Clang 17.
_ONNX_PACKAGES = {
    "abseil", "boost", "cpuinfo", "libcurl", "onnx", "onnxruntime",
    "openssl", "protobuf", "re2", "zlib",
}


def compatibility(conanfile):
    settings = conanfile.settings
    compiler = settings.get_safe("compiler")
    version = settings.get_safe("compiler.version")
    if not compiler or not version:
        return []

    # Keep Conan's language standard fallbacks and respect recipe opt-outs.
    properties = getattr(conanfile, "extension_properties", {})
    variants = [[]]
    for standard, supported in (("cppstd", supported_cppstd), ("cstd", supported_cstd)):
        key = f"compiler.{standard}"
        current = settings.get_safe(key)
        if current and properties.get(f"compatibility_{standard}") is not False:
            alternatives = [s for s in supported(conanfile) or [] if s != current]
            variants += [v + [(key, s)] for v in variants for s in alternatives]
    if compiler == "msvc" and version == "194":
        variants += [v + [("compiler.version", "193")] for v in variants]

    # Do not combine a compiler fallback with a language standard change.
    if (compiler == "apple-clang" and version == "21"
            and settings.get_safe("os") == "Macos"
            and settings.get_safe("arch") == "armv8"
            and settings.get_safe("build_type") == "Release"
            and settings.get_safe("compiler.libcxx") in (None, "libc++")
            and settings.get_safe("compiler.cppstd") in (None, "gnu17")
            and conanfile.name in _ONNX_PACKAGES
            and not conanfile.options.get_safe("shared")):
        variants.append([("compiler.version", "17")])

    return [{"settings": variant} for variant in variants[1:]]
