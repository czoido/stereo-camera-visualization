#include "opengl_camera.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
float Difference(const glm::mat4& a, const glm::mat4& b)
{
    float result = 0;
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            const float delta = std::abs(a[col][row] - b[col][row]);
            if (!std::isfinite(delta))
                throw std::runtime_error("Orbit produced a non-finite matrix");
            result = std::max(result, delta);
        }
    }
    return result;
}
}

int main()
{
    try {
        OpenGLCamera camera;
        const auto projection = [&] { return camera.GetProjectionMatrix(1.6f, 16.f / 9.f); };
        camera.SetOrbit(0);
        const auto initialView = camera.GetViewMatrix();
        const auto initialProjection = projection();
        camera.SetOrbit(0.25);
        if (Difference(initialView, camera.GetViewMatrix()) < 0.1f ||
            Difference(initialProjection, projection()) < 0.01f)
            throw std::runtime_error("Expected both camera motion and a change of framing");

        for (int frame = 0; frame < 300; ++frame) {
            const double cycles = frame / 300.0;
            camera.SetOrbit(cycles);
            const auto view = camera.GetViewMatrix();
            const auto lens = projection();
            camera.ProcessKeyboard(Camera_Movement::LEFT, 0.1f);
            camera.ProcessMouseMovement(20, 10);
            camera.ProcessMouseScroll(1);
            camera.SetOrbit(cycles + 1);
            if (Difference(view, camera.GetViewMatrix()) > 1e-5f || Difference(lens, projection()) > 1e-5f)
                throw std::runtime_error("Orbit did not reproduce the same pose after one cycle");
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
