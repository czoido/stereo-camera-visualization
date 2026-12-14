#pragma once

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <vector>

class ParticleWind {
public:
    struct Particle {
        glm::vec3 position;
        glm::vec3 velocity;
        glm::vec3 color;
        glm::vec2 pixel;
        float opacity;
        float age;
        float lifetime;
        float drag;
        float drift;
        float depth;
    };

    // Use presentation time so recording speed does not affect the motion.
    void Advance(double seconds);
    // Emit at most once per sample per gust and return the remaining surface opacity.
    float Emit(glm::vec3 position, glm::vec3 color, glm::vec2 pixel);
    const std::vector<Particle>& Particles() const { return particles_; }
    void Clear();

private:
    std::vector<Particle> particles_;
    double start_ = -1;
    double previous_ = 0;
    double time_ = 0;
};
