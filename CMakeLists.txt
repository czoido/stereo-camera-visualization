cmake_minimum_required(VERSION 3.24)
project(StereoCameraVisualization LANGUAGES CXX)

option(WITH_VIEWER "Build the interactive OpenGL viewer" ON)
option(WITH_MODEL "Use the bundled Depth Anything V2 Small model" OFF)
set(CMAKE_CXX_EXTENSIONS OFF)
if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

find_package(OpenCV 4 CONFIG REQUIRED)
find_package(onnxruntime CONFIG REQUIRED)
find_package(whereami CONFIG REQUIRED)

add_library(depth_core depth_frame.cpp stereo_pair_processor.cpp stereo_simulation.cpp)
target_compile_features(depth_core PUBLIC cxx_std_17)
target_include_directories(depth_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(depth_core PUBLIC opencv_calib3d opencv_imgproc opencv_imgcodecs)

add_library(depth_model monocular_depth.cpp)
target_compile_features(depth_model PUBLIC cxx_std_17)
target_include_directories(depth_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(depth_model PUBLIC opencv_imgproc onnxruntime::onnxruntime)

add_executable(stereo-camera-visualization main.cpp)
target_link_libraries(stereo-camera-visualization PRIVATE depth_core depth_model opencv_videoio whereami::whereami)
if(WITH_MODEL)
    target_compile_definitions(stereo-camera-visualization PRIVATE WITH_MODEL)
endif()
set(resources intrinsics.yml extrinsics.yml)
if(WITH_VIEWER)
    find_package(glfw3 3.4 CONFIG REQUIRED)
    find_package(glew CONFIG REQUIRED)
    find_package(glm CONFIG REQUIRED)

    add_library(viewer_motion STATIC opengl_camera.cpp particle_wind.cpp)
    target_compile_features(viewer_motion PUBLIC cxx_std_17)
    target_include_directories(viewer_motion PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(viewer_motion PUBLIC glm::glm)

    target_sources(stereo-camera-visualization PRIVATE opengl_shader.cpp opengl_viewer.cpp)
    target_link_libraries(stereo-camera-visualization PRIVATE glfw GLEW::GLEW viewer_motion)
    target_compile_definitions(stereo-camera-visualization PRIVATE WITH_VIEWER)
    list(APPEND resources point_cloud.vs point_cloud.fs camera_render.vs camera_render.fs)
endif()
set(resource_dir "$<TARGET_FILE_DIR:stereo-camera-visualization>/resources")
foreach(resource IN LISTS resources)
    file(GENERATE OUTPUT "${resource_dir}/${resource}" INPUT "${resource}")
endforeach()
if(APPLE)
    set_target_properties(stereo-camera-visualization PROPERTIES
        BUILD_WITH_INSTALL_RPATH YES INSTALL_RPATH "@loader_path")
    target_link_options(stereo-camera-visualization PRIVATE
        "LINKER:-sectcreate,__TEXT,__info_plist,${CMAKE_CURRENT_SOURCE_DIR}/Info.plist")
    set_property(TARGET stereo-camera-visualization APPEND PROPERTY
        LINK_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist")
elseif(UNIX)
    set_target_properties(stereo-camera-visualization PROPERTIES
        BUILD_WITH_INSTALL_RPATH YES INSTALL_RPATH "$ORIGIN")
endif()

install(TARGETS stereo-camera-visualization RUNTIME DESTINATION .)
install(FILES ${RUNTIME_LIBRARIES} DESTINATION .)
install(DIRECTORY ${DEPENDENCY_LICENSES} DESTINATION licenses)
install(FILES ${resources} DESTINATION resources)
if(WITH_MODEL)
    install(FILES "${resource_dir}/model.onnx" DESTINATION resources)
endif()

include(CTest)
if(BUILD_TESTING)
    if(WITH_VIEWER)
        add_executable(orbit_test tests/orbit_test.cpp)
        target_link_libraries(orbit_test PRIVATE viewer_motion)
        add_test(NAME camera_orbit COMMAND orbit_test)

        add_executable(wind_test tests/wind_test.cpp)
        target_link_libraries(wind_test PRIVATE viewer_motion)
        add_test(NAME particle_wind COMMAND wind_test)

        add_test(NAME reject_headless_recording COMMAND stereo-camera-visualization
            --video simulation.avi --headless --record frames)
        set_tests_properties(reject_headless_recording PROPERTIES
            PASS_REGULAR_EXPRESSION "require the OpenGL viewer")
    endif()

    add_executable(stereo_test tests/stereo_test.cpp)
    target_link_libraries(stereo_test PRIVATE depth_core)
    target_compile_definitions(stereo_test PRIVATE RESOURCE_DIR="${resource_dir}")
    add_test(NAME stereo_geometry COMMAND stereo_test)

    add_executable(export_test tests/export_test.cpp)
    target_link_libraries(export_test PRIVATE depth_core)
    add_test(NAME export_files COMMAND export_test)

    set(sample "${CMAKE_CURRENT_SOURCE_DIR}/media/landscape.png")
    if(WITH_MODEL)
        add_executable(monocular_test tests/monocular_test.cpp)
        target_link_libraries(monocular_test PRIVATE depth_model depth_core)
        add_test(NAME monocular_depth COMMAND monocular_test "${resource_dir}/model.onnx")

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
    else()
        add_test(NAME require_explicit_model COMMAND stereo-camera-visualization --headless --image "${sample}")
        set_tests_properties(require_explicit_model PROPERTIES
            PASS_REGULAR_EXPRESSION "No default model configured. Supply --model PATH")
    endif()
    add_test(NAME simulate_layers COMMAND stereo-camera-visualization --headless --simulate layers --frames 3)
    add_test(NAME simulate_wave COMMAND stereo-camera-visualization --headless --simulate wave --frames 3)
    add_test(NAME reject_bad_frames COMMAND stereo-camera-visualization --headless --frames -1)
    add_test(NAME reject_missing_model COMMAND stereo-camera-visualization --headless --image "${sample}" --model missing.onnx)
    add_test(NAME reject_mixed_sources COMMAND stereo-camera-visualization --headless --image "${sample}" --simulate wave)
    set_tests_properties(reject_bad_frames reject_missing_model reject_mixed_sources PROPERTIES WILL_FAIL TRUE)
endif()
