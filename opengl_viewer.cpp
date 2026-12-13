//
//  opengl_viewer.cpp
//  stereo-visualization
//
//  Created by Carlos Zoido on 09/01/2019.
//

#include "opengl_viewer.hpp"
#include "depth_frame.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <stdexcept>
#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/type_ptr.hpp>
#include <opencv2/imgcodecs.hpp>

namespace {
constexpr int capture_width = 1280;
constexpr int capture_height = 720;

OpenGLViewer& Viewer(GLFWwindow* window)
{
    return *static_cast<OpenGLViewer*>(glfwGetWindowUserPointer(window));
}
}

OpenGLViewer::Window OpenGLViewer::CreateWindow(bool stereo, bool recording)
{
    if (!glfwInit())
        throw std::runtime_error("Cannot initialize GLFW. Use --headless without a display.");

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    if (recording) {
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_SCALE_FRAMEBUFFER, GLFW_FALSE);
    }
    Window window(glfwCreateWindow(stereo ? 960 : capture_width, capture_height, "Point cloud", nullptr, nullptr),
                  [](GLFWwindow* handle) {
                      glfwDestroyWindow(handle);
                      glfwTerminate();
                  });
    if (!window) {
        glfwTerminate();
        throw std::runtime_error("Cannot create an OpenGL 3.3 window.");
    }
    glfwMakeContextCurrent(window.get());
    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK)
        throw std::runtime_error("Cannot initialize GLEW.");

    glfwSwapInterval(recording ? 0 : 1);
    glfwPollEvents();
    return window;
}

OpenGLViewer::OpenGLViewer(const std::filesystem::path& resource_dir, bool stereo, const ViewOptions& options)
    : window_(CreateWindow(stereo, !options.record.empty())),
      cam_render_shader_(resource_dir / "camera_render.vs", resource_dir / "camera_render.fs"),
      point_cloud_shader_(resource_dir / "point_cloud.vs", resource_dir / "point_cloud.fs"),
      stereo_(stereo), options_(options)
{
    if (!options_.record.empty()) {
        std::filesystem::create_directories(options_.record);
        if (!std::filesystem::is_empty(options_.record))
            throw std::runtime_error("Choose an empty recording directory: " + options_.record.string());
    }
    glfwSetWindowUserPointer(window_.get(), this);
    glfwSetMouseButtonCallback(window_.get(), [](GLFWwindow* window, int button, int action, int) {
        if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
            auto& viewer = Viewer(window);
            glfwGetCursorPos(window, &viewer.last_x_, &viewer.last_y_);
        }
    });
    glfwSetCursorPosCallback(window_.get(), [](GLFWwindow* window, double x, double y) {
        if (glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) != GLFW_PRESS)
            return;
        auto& viewer = Viewer(window);
        viewer.StopOrbit();
        viewer.camera_.ProcessMouseMovement(x - viewer.last_x_, viewer.last_y_ - y);
        viewer.last_x_ = x;
        viewer.last_y_ = y;
    });
    glfwSetScrollCallback(window_.get(), [](GLFWwindow* window, double, double y) {
        Viewer(window).StopOrbit();
        Viewer(window).camera_.ProcessMouseScroll(y);
    });
    glfwSetKeyCallback(window_.get(), [](GLFWwindow* window, int key, int, int action, int) {
        Viewer(window).HandleKey(key, action);
    });
    UpdateTitle();

    // Bottom-left preview, with texture coordinates flipped vertically for OpenCV.
    constexpr float quad[] = {
        -1.0f, -1.0f, 0.0f, 1.0f,
         1.0f, -1.0f, 1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 0.0f,
         1.0f,  1.0f, 1.0f, 0.0f,
    };
    glGenVertexArrays(1, &camera_quad_vao_);
    glGenBuffers(1, &camera_quad_vbo_);
    glBindVertexArray(camera_quad_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, camera_quad_vbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          reinterpret_cast<void*>(2 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glGenTextures(1, &cam_render_texture_);
    glBindTexture(GL_TEXTURE_2D, cam_render_texture_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    glGenVertexArrays(1, &point_cloud_vao_);
    glGenBuffers(1, &point_cloud_vbo_);
    glBindVertexArray(point_cloud_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, point_cloud_vbo_);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, color)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, sample)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, opacity)));
    glEnableVertexAttribArray(3);
    glBlendFunc(GL_ONE, GL_ONE);
    last_frame_time_ = glfwGetTime();
}

OpenGLViewer::~OpenGLViewer()
{
    glDeleteVertexArrays(1, &camera_quad_vao_);
    glDeleteBuffers(1, &camera_quad_vbo_);
    glDeleteTextures(1, &cam_render_texture_);
    glDeleteVertexArrays(1, &point_cloud_vao_);
    glDeleteBuffers(1, &point_cloud_vbo_);
    glUseProgram(0);
}

bool OpenGLViewer::ShouldClose() const
{
    return glfwWindowShouldClose(window_.get());
}

void OpenGLViewer::UpdateTitle() const
{
    char mode[80] = "Monocular relative depth";
    if (stereo_)
        std::snprintf(mode, sizeof(mode), "Stereo | Disparities %d | Block size %d", num_disparities_, block_size_);
    char title[160];
    const char* preview = overlay_ == Overlay::Input ? "input" :
                          overlay_ == Overlay::Depth ? "depth" : "off";
    std::snprintf(title, sizeof(title), "%s | Orbit %s (Space) | Scan %s (G) | Wind %s (F) | Preview %s (C) | Reset (R)",
                  mode, options_.orbit ? "on" : "off", options_.scan ? "on" : "off",
                  options_.wind ? "on" : "off", preview);
    glfwSetWindowTitle(window_.get(), title);
}

void OpenGLViewer::StopOrbit()
{
    if (options_.orbit) {
        options_.orbit = false;
        UpdateTitle();
    }
}

void OpenGLViewer::HandleKey(int key, int action)
{
    if (action == GLFW_RELEASE)
        return;

    switch (key) {
        case GLFW_KEY_ESCAPE:
            glfwSetWindowShouldClose(window_.get(), GLFW_TRUE);
            return;
        case GLFW_KEY_R:
            StopOrbit();
            camera_ = OpenGLCamera{};
            return;
        case GLFW_KEY_SPACE:
            if (action == GLFW_PRESS) {
                options_.orbit = !options_.orbit;
                UpdateTitle();
            }
            return;
        case GLFW_KEY_G:
            if (action == GLFW_PRESS) {
                options_.scan = !options_.scan;
                UpdateTitle();
            }
            return;
        case GLFW_KEY_F:
            if (action == GLFW_PRESS) {
                options_.wind = !options_.wind;
                wind_.Clear();
                UpdateTitle();
            }
            return;
        case GLFW_KEY_C:
            if (action == GLFW_PRESS) {
                overlay_ = overlay_ == Overlay::Off ? Overlay::Input :
                           overlay_ == Overlay::Input ? Overlay::Depth : Overlay::Off;
                UpdateTitle();
            }
            return;
    }

    if (!stereo_)
        return;
    switch (key) {
        case GLFW_KEY_UP:    block_size_ = std::min(15, block_size_ + 2); break;
        case GLFW_KEY_DOWN:  block_size_ = std::max(1, block_size_ - 2); break;
        case GLFW_KEY_LEFT:  num_disparities_ = std::max(16, num_disparities_ - 16); break;
        case GLFW_KEY_RIGHT: num_disparities_ = std::min(max_disparities_, num_disparities_ + 16); break;
        default: return;
    }
    UpdateTitle();
}

void OpenGLViewer::ProcessInput()
{
    const double now = glfwGetTime();
    const float elapsed = static_cast<float>(std::min(now - last_frame_time_, 0.1));
    last_frame_time_ = now;
    const auto move = [&](int key, Camera_Movement direction) {
        if (glfwGetKey(window_.get(), key) == GLFW_PRESS) {
            StopOrbit();
            camera_.ProcessKeyboard(direction, elapsed);
        }
    };
    move(GLFW_KEY_W, Camera_Movement::FORWARD);
    move(GLFW_KEY_S, Camera_Movement::BACKWARD);
    move(GLFW_KEY_A, Camera_Movement::LEFT);
    move(GLFW_KEY_D, Camera_Movement::RIGHT);
    move(GLFW_KEY_O, Camera_Movement::UP);
    move(GLFW_KEY_P, Camera_Movement::DOWN);
}

void OpenGLViewer::DrawOverlay(const cv::Mat& image, int width, int height)
{
    if (image.empty())
        return;

    const float scale = 0.28f * std::min(float(width) / image.cols, float(height) / image.rows);
    glViewport(width / 64, height / 64, static_cast<int>(image.cols * scale), static_cast<int>(image.rows * scale));
    cam_render_shader_.use();
    glBindTexture(GL_TEXTURE_2D, cam_render_texture_);
    glPixelStorei(GL_UNPACK_ROW_LENGTH, static_cast<GLint>(image.step / image.elemSize()));
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, image.cols, image.rows, 0, GL_BGR, GL_UNSIGNED_BYTE, image.data);
    glBindVertexArray(camera_quad_vao_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void OpenGLViewer::SaveFrame(int width, int height)
{
    cv::Mat pixels(height, width, CV_8UC3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_BGR, GL_UNSIGNED_BYTE, pixels.data);
    cv::flip(pixels, pixels, 0);
    char name[32];
    std::snprintf(name, sizeof(name), "frame-%06d.png", saved_frames_++);
    if (!cv::imwrite((options_.record / name).string(), pixels))
        throw std::runtime_error("Cannot write frame " + std::string(name));
}

void OpenGLViewer::RenderFrame(const cv::Mat& camera_image, const cv::Mat& point_cloud,
                               const cv::Mat& depth_preview, double seconds, double period)
{
    const double cycle = std::fmod(seconds / period, 1.0);
    if (stereo_) {
        max_disparities_ = std::clamp((camera_image.cols - 16) / 16 * 16, 16, 320);
        if (num_disparities_ > max_disparities_) {
            num_disparities_ = max_disparities_;
            UpdateTitle();
        }
    }
    ProcessInput();
    if (options_.orbit)
        camera_.SetOrbit(cycle);
    int width, height;
    glfwGetFramebufferSize(window_.get(), &width, &height);
    if (!options_.record.empty()) {
        // A Retina framebuffer can change scale between creation and the first swap.
        // Draw and read back the same physical rectangle throughout the recording.
        if (width < capture_width || height < capture_height)
            throw std::runtime_error("Recording requires a 1280x720 framebuffer");
        width = capture_width;
        height = capture_height;
    } else if (width == 0 || height == 0) {
        glfwWaitEventsTimeout(0.1);
        return;
    }

    if (options_.wind)
        wind_.Advance(seconds);
    vertices_.clear();
    vertices_.reserve(point_cloud.total());
    for (int y = 0; y < point_cloud.rows; ++y) {
        const auto* points = point_cloud.ptr<cv::Vec3f>(y);
        const auto* colors = camera_image.ptr<cv::Vec3b>(y);
        for (int x = 0; x < point_cloud.cols; ++x) {
            const auto& p = points[x];
            if (!ValidPoint(p))
                continue;

            const auto& bgr = colors[x];
            const glm::vec3 position(p[0], -p[1], -p[2]);
            const glm::vec3 color(bgr[2] / 255.f, bgr[1] / 255.f, bgr[0] / 255.f);
            const glm::vec2 pixel(x, y);
            const float opacity = options_.wind ? wind_.Emit(position, color, pixel) : 1.0f;
            if (opacity > 0)
                vertices_.push_back({position, color, pixel, opacity});
        }
    }
    for (const auto& p : wind_.Particles()) {
        vertices_.push_back({p.position, p.color, p.pixel, p.opacity});
        // Approximate a short exposure with a fading trail along the velocity.
        for (int i = 1; i <= 3; ++i) {
            const float offset = 0.005f * i;
            if (offset > p.age)
                break;
            vertices_.push_back({p.position - p.velocity * offset, p.color, p.pixel,
                                 p.opacity * (4 - i) * 0.18f});
        }
    }

    glViewport(0, 0, width, height);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    point_cloud_shader_.use();
    const auto projection = camera_.GetProjectionMatrix(float(width) / height, float(camera_image.cols) / camera_image.rows);
    point_cloud_shader_.setMat4f("projection", glm::value_ptr(projection));
    point_cloud_shader_.setMat4f("view", glm::value_ptr(camera_.GetViewMatrix()));
    point_cloud_shader_.setFloat("scanCycle", options_.scan ? static_cast<float>(cycle) : -1.0f);
    point_cloud_shader_.setFloat("rows", static_cast<float>(camera_image.rows));
    glBindVertexArray(point_cloud_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, point_cloud_vbo_);
    glBufferData(GL_ARRAY_BUFFER, vertices_.size() * sizeof(Vertex), vertices_.data(), GL_STREAM_DRAW);
    const float scale = std::min(float(width) / camera_image.cols, float(height) / camera_image.rows);
    glPointSize(std::max(1.0f, scale * (options_.scan ? 1.65f : 0.75f)));
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(vertices_.size()));
    glDisable(GL_BLEND);
    if (overlay_ != Overlay::Off)
        DrawOverlay(overlay_ == Overlay::Input ? camera_image : depth_preview, width, height);

    if (!options_.record.empty())
        SaveFrame(width, height);
    glfwSwapBuffers(window_.get());
    glfwPollEvents();
}
