//
//  opengl_viewer.hpp
//  stereo-visualization
//
//  Created by Carlos Zoido on 09/01/2019.
//

#pragma once

#include <filesystem>
#include <memory>
#include <opencv2/core.hpp>
#include <vector>

#include "opengl_camera.hpp"
#include "opengl_shader.hpp"
#include "particle_wind.hpp"

struct GLFWwindow;

struct ViewOptions {
    bool orbit = false;
    bool scan = false;
    bool wind = false;
    std::filesystem::path record;
};

class OpenGLViewer
{
public:
    OpenGLViewer(const std::filesystem::path& resource_dir, bool stereo, const ViewOptions& options);
    ~OpenGLViewer();

    void RenderFrame(const cv::Mat& camera_image, const cv::Mat& point_cloud,
                     const cv::Mat& depth_preview, double seconds, double period);
    bool ShouldClose() const;
    int BlockSize() const { return block_size_; }
    int NumDisparities() const { return num_disparities_; }

private:
    enum class Overlay { Off, Input, Depth };
    struct Vertex {
        glm::vec3 position;
        glm::vec3 color;
        glm::vec2 sample;
        float opacity;
    };
    using Window = std::unique_ptr<GLFWwindow, void (*)(GLFWwindow*)>;
    static Window CreateWindow(bool stereo, bool recording);
    void StopOrbit();
    void SaveFrame(int width, int height);
    void HandleKey(int key, int action);
    void UpdateTitle() const;
    void ProcessInput();
    void DrawOverlay(const cv::Mat& image, int width, int height);

    // Keep the context alive until both shader programs have been destroyed.
    Window window_;
    Shader cam_render_shader_;
    Shader point_cloud_shader_;
    OpenGLCamera camera_;
    ParticleWind wind_;
    std::vector<Vertex> vertices_;
    unsigned int camera_quad_vao_, camera_quad_vbo_, cam_render_texture_;
    unsigned int point_cloud_vao_, point_cloud_vbo_;
    double last_frame_time_ = 0;
    double last_x_ = 0, last_y_ = 0;
    const bool stereo_;
    ViewOptions options_;
    int saved_frames_ = 0;
    Overlay overlay_ = Overlay::Off;
    int block_size_ = 5;
    int num_disparities_ = 48;
    int max_disparities_ = 320;
};
