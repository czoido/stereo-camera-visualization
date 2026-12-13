//
//  opengl_camera.hpp
//  stereo-visualization
//
//  Created by Carlos Zoido on 09/01/2019.
//

#pragma once

#include <glm/glm.hpp>

enum class Camera_Movement { FORWARD, BACKWARD, LEFT, RIGHT, UP, DOWN };

class OpenGLCamera
{
public:
    void SetOrbit(double cycles);
    void ProcessKeyboard(Camera_Movement direction, float deltaTime);
    void ProcessMouseMovement(float xoffset, float yoffset);
    void ProcessMouseScroll(float yoffset);
    glm::mat4 GetViewMatrix() const;
    glm::mat4 GetProjectionMatrix(float viewportAspect, float imageAspect) const;

private:
    void UpdateOrientation();
    static constexpr float orbitRadius = 1.5f;
    glm::vec3 Target{0.0f, 0.0f, -orbitRadius};
    glm::vec3 Front{0.0f, 0.0f, -1.0f};
    glm::vec3 Up{0.0f, 1.0f, 0.0f};
    glm::vec3 Right{1.0f, 0.0f, 0.0f};
    float Yaw = -90.0f;
    float Pitch = 0.0f;
    float Zoom = 1.0f;
};
