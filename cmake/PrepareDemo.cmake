cmake_minimum_required(VERSION 3.24)

# Video by Olia Danilevich via Pexels, as credited in the Conan pose estimation tutorial.
# Keep the source clip and its local conversion out of the repository.
find_program(ffmpeg NAMES ffmpeg REQUIRED)
set(revision 7dde8189b55ec05694671da9eb08a15ff6d3d111)
set(hash 6cf4a56e12a0477343cfbde59297454057a1c77869b0685aaafd0f06ae05585c)
set(dir "${CMAKE_CURRENT_LIST_DIR}/../build/dance")
file(DOWNLOAD
    "https://raw.githubusercontent.com/conan-io/examples2/${revision}/examples/libraries/tensorflow-lite/pose-estimation/assets/dancing.mp4"
    "${dir}/dancing.mp4" EXPECTED_HASH "SHA256=${hash}" TLS_VERIFY ON SHOW_PROGRESS
)

# OpenCV's built-in MJPEG decoder works on all three platforms.
execute_process(COMMAND "${ffmpeg}" -loglevel error -nostdin -y -i "${dir}/dancing.mp4"
    -an -vf scale=640:360 -c:v mjpeg -q:v 4 "${dir}/dancing.avi"
    COMMAND_ERROR_IS_FATAL ANY)
message(STATUS "Prepared ${dir}/dancing.avi")
