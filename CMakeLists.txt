cmake_minimum_required(VERSION 3.24)
project(StereoCameraVisualization LANGUAGES CXX)

option(WITH_VIEWER "Build the interactive OpenGL viewer" ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

find_package(OpenCV CONFIG REQUIRED)
include(cmake/ONNXRuntime.cmake)
set(model "${CMAKE_CURRENT_SOURCE_DIR}/models/depth-anything-v2-small.onnx")

add_library(depth_core depth_frame.cpp stereo_pair_processor.cpp stereo_simulation.cpp)
target_compile_features(depth_core PUBLIC cxx_std_17)
target_include_directories(depth_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(depth_core PUBLIC opencv_calib3d opencv_imgproc opencv_imgcodecs)

add_library(depth_model monocular_depth.cpp)
target_compile_features(depth_model PUBLIC cxx_std_17)
target_include_directories(depth_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(depth_model PUBLIC opencv_imgproc onnxruntime::onnxruntime)

add_executable(stereo-camera-visualization main.cpp)
target_link_libraries(stereo-camera-visualization PRIVATE depth_core depth_model opencv_videoio)
target_compile_definitions(stereo-camera-visualization PRIVATE
    DEFAULT_MODEL="${model}"
    RESOURCE_DIR="${CMAKE_CURRENT_BINARY_DIR}/resources"
)
set(resources intrinsics.yml extrinsics.yml)
if(WITH_VIEWER)
    find_package(glfw3 CONFIG REQUIRED)
    find_package(GLEW REQUIRED)
    find_package(glm CONFIG REQUIRED)
    target_sources(stereo-camera-visualization PRIVATE
        opengl_camera.cpp opengl_shader.cpp opengl_viewer.cpp particle_wind.cpp)
    target_link_libraries(stereo-camera-visualization PRIVATE glfw GLEW::GLEW glm::glm)
    target_compile_definitions(stereo-camera-visualization PRIVATE WITH_VIEWER)
    list(APPEND resources point_cloud.vs point_cloud.fs camera_render.vs camera_render.fs)
endif()
foreach(resource IN LISTS resources)
    configure_file("${resource}" "resources/${resource}" COPYONLY)
endforeach()
if(APPLE)
    target_link_options(stereo-camera-visualization PRIVATE
        "LINKER:-sectcreate,__TEXT,__info_plist,${CMAKE_CURRENT_SOURCE_DIR}/Info.plist")
elseif(WIN32)
    # Both the viewer and the inference test run from the same output directory.
    add_custom_command(TARGET depth_model POST_BUILD COMMAND
        ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:onnxruntime::onnxruntime>
        $<TARGET_FILE_DIR:depth_model> VERBATIM)
endif()

include(CTest)
if(BUILD_TESTING)
    if(WITH_VIEWER)
        add_executable(orbit_test tests/orbit_test.cpp opengl_camera.cpp)
        target_include_directories(orbit_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
        target_compile_features(orbit_test PRIVATE cxx_std_17)
        target_link_libraries(orbit_test PRIVATE glm::glm)
        add_test(NAME camera_orbit COMMAND orbit_test)

        add_executable(wind_test tests/wind_test.cpp particle_wind.cpp)
        target_include_directories(wind_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
        target_compile_features(wind_test PRIVATE cxx_std_17)
        target_link_libraries(wind_test PRIVATE glm::glm)
        add_test(NAME particle_wind COMMAND wind_test)

        add_test(NAME reject_headless_recording COMMAND stereo-camera-visualization
            --video simulation.avi --headless --record frames)
        set_tests_properties(reject_headless_recording PROPERTIES
            PASS_REGULAR_EXPRESSION "require the OpenGL viewer")
    endif()

    add_executable(stereo_test tests/stereo_test.cpp)
    target_link_libraries(stereo_test PRIVATE depth_core)
    target_compile_definitions(stereo_test PRIVATE RESOURCE_DIR="${CMAKE_CURRENT_BINARY_DIR}/resources")
    add_test(NAME stereo_geometry COMMAND stereo_test)

    add_executable(export_test tests/export_test.cpp)
    target_link_libraries(export_test PRIVATE depth_core)
    add_test(NAME export_files COMMAND export_test)

    add_executable(monocular_test tests/monocular_test.cpp)
    target_link_libraries(monocular_test PRIVATE depth_model depth_core)
    add_test(NAME monocular_depth COMMAND monocular_test "${model}")
    set_tests_properties(monocular_depth PROPERTIES SKIP_RETURN_CODE 77)

    set(sample "${CMAKE_CURRENT_SOURCE_DIR}/media/landscape.png")
    if(EXISTS "${model}")
        add_test(NAME image_to_cloud COMMAND stereo-camera-visualization
            --headless --image "${sample}" --output sample-output)
        add_executable(video_fixture tests/video_fixture.cpp)
        target_link_libraries(video_fixture PRIVATE depth_core opencv_videoio)
        add_test(NAME create_video COMMAND video_fixture)
        set_tests_properties(create_video PROPERTIES FIXTURES_SETUP clip)
        add_test(NAME video_to_cloud COMMAND stereo-camera-visualization
            --headless --video simulation.avi --frames 5)
        set_tests_properties(video_to_cloud PROPERTIES FIXTURES_REQUIRED clip
            PASS_REGULAR_EXPRESSION "Processed 3 frame")
    endif()
    add_test(NAME simulate_layers COMMAND stereo-camera-visualization --headless --simulate layers --frames 3)
    add_test(NAME simulate_wave COMMAND stereo-camera-visualization --headless --simulate wave --frames 3)
    add_test(NAME reject_bad_frames COMMAND stereo-camera-visualization --headless --frames -1)
    add_test(NAME reject_missing_model COMMAND stereo-camera-visualization --headless --image "${sample}" --model missing.onnx)
    add_test(NAME reject_mixed_sources COMMAND stereo-camera-visualization --headless --image "${sample}" --simulate wave)
    set_tests_properties(reject_bad_frames reject_missing_model reject_mixed_sources PROPERTIES WILL_FAIL TRUE)
endif()
