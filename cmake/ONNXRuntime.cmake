# Use the official CPU builds to avoid compiling ONNX Runtime and its toolchain.
find_package(onnxruntime CONFIG QUIET)
if(TARGET onnxruntime::onnxruntime)
    return()
endif()

include(FetchContent)
set(ort_version 1.24.4)
set(ort_extension tgz)
if(APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
    set(ort_version 1.23.2)
    set(ort_platform osx-x86_64)
    set(ort_sha256 d10359e16347b57d9959f7e80a225a5b4a66ed7d7e007274a15cae86836485a6)
elseif(APPLE AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")
    set(ort_platform osx-arm64)
    set(ort_sha256 93787795f47e1eee369182e43ed51b9e5da0878ab0346aecf4258979b8bba989)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64)$")
    set(ort_platform linux-x64)
    set(ort_sha256 3a211fbea252c1e66290658f1b735b772056149f28321e71c308942cdb54b747)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64)$")
    set(ort_platform linux-aarch64)
    set(ort_sha256 866109a9248d057671a039b9d725be4bd86888e3754140e6701ec621be9d4d7e)
elseif(WIN32 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(ARM64|arm64|aarch64)$")
    set(ort_platform win-arm64)
    set(ort_extension zip)
    set(ort_sha256 47dc80aa39da792271af10be5993919536a4dab0965ec1e6043ef37f1df7a693)
elseif(WIN32 AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(AMD64|amd64|x86_64)$")
    set(ort_platform win-x64)
    set(ort_extension zip)
    set(ort_sha256 d2319fddfb6ea4db99ccc4b60c85c517bcd855721f5daa6a06d40d7cb2ee2357)
else()
    message(FATAL_ERROR "Install ONNX Runtime and set onnxruntime_DIR to its CMake package directory.")
endif()

FetchContent_Declare(ort
    URL "https://github.com/microsoft/onnxruntime/releases/download/v${ort_version}/onnxruntime-${ort_platform}-${ort_version}.${ort_extension}"
    URL_HASH "SHA256=${ort_sha256}"
)
FetchContent_MakeAvailable(ort)
add_library(onnxruntime::onnxruntime SHARED IMPORTED)
set_target_properties(onnxruntime::onnxruntime PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${ort_SOURCE_DIR}/include"
    IMPORTED_LOCATION "${ort_SOURCE_DIR}/lib/${CMAKE_SHARED_LIBRARY_PREFIX}onnxruntime${CMAKE_SHARED_LIBRARY_SUFFIX}"
)
if(WIN32)
    set_target_properties(onnxruntime::onnxruntime PROPERTIES IMPORTED_IMPLIB "${ort_SOURCE_DIR}/lib/onnxruntime.lib")
endif()
