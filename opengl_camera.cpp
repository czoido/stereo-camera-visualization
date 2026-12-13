//
//  opengl_camera.cpp
//  stereo-visualization
//
//  Created by Carlos Zoido on 09/01/2019.
//

#include "opengl_camera.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

glm::mat4 OpenGLCamera::GetViewMatrix() const
{
    return glm::lookAt(Target - Front * orbitRadius, Target, Up);
}

glm::mat4 OpenGLCamera::GetProjectionMatrix(float viewportAspect, float imageAspect) const
{
    // Fit the image at the simulation and monocular focal length, with room to orbit.
    const float focal = 0.75f * std::max(imageAspect, 1.0f);
    const float fit = 0.92f * std::min(viewportAspect / imageAspect, 1.0f);
    const float fov = 2.0f * std::atan(0.5f / (focal * fit * Zoom));
    return glm::perspective(fov, viewportAspect, 0.01f, 1000.0f);
}

void OpenGLCamera::ProcessKeyboard(Camera_Movement direction, float deltaTime)
{
    const float velocity = 0.5f * deltaTime;
    switch (direction) {
        case Camera_Movement::FORWARD:  Target += Front * velocity; break;
        case Camera_Movement::BACKWARD: Target -= Front * velocity; break;
        case Camera_Movement::LEFT:     Target -= Right * velocity; break;
        case Camera_Movement::RIGHT:    Target += Right * velocity; break;
        case Camera_Movement::UP:       Target += Up * velocity; break;
        case Camera_Movement::DOWN:     Target -= Up * velocity; break;
    }
}

void OpenGLCamera::ProcessMouseMovement(float xoffset, float yoffset)
{
    constexpr float sensitivity = 0.2f;
    Yaw += xoffset * sensitivity;
    Pitch = std::clamp(Pitch + yoffset * sensitivity, -89.0f, 89.0f);
    const float yaw = glm::radians(Yaw);
    const float pitch = glm::radians(Pitch);
    Front = {std::cos(yaw) * std::cos(pitch), std::sin(pitch), std::sin(yaw) * std::cos(pitch)};
    Right = glm::normalize(glm::cross(Front, glm::vec3(0.0f, 1.0f, 0.0f)));
    Up = glm::cross(Right, Front);
}

void OpenGLCamera::ProcessMouseScroll(float yoffset)
{
    Zoom = std::clamp(Zoom * std::pow(1.1f, yoffset), 0.25f, 10.0f);
}
