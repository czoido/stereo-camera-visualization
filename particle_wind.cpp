#include "particle_wind.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <glm/common.hpp>

namespace {
constexpr double interval = 3.6;

float Random(std::uint32_t key)
{
    key ^= key >> 16;
    key *= 0x7feb352du;
    key ^= key >> 15;
    key *= 0x846ca68bu;
    key ^= key >> 16;
    return float(key >> 8) / 16777216.0f;
}

void Integrate(ParticleWind::Particle& p, float seconds)
{
    // Linear drag pulls particles towards the local air velocity. Small steps
    // resolve the eddies even when video inference skips presentation frames.
    const int steps = std::max(1, int(std::ceil(seconds * 100.0f)));
    const float dt = seconds / steps;
    for (int i = 0; i < steps; ++i) {
        const auto q = p.position / p.depth;
        const float swirl = std::sin(16.0f * q.y + 2.3f * p.age);
        const float lift = std::cos(15.0f * q.x - 4.0f * p.drift * p.age);
        const glm::vec3 flow(p.drift + 0.25f * swirl,
                             0.085f + 0.27f * lift,
                             0.13f * std::sin(8.0f * q.y - 5.0f * q.x));
        p.velocity += (flow * p.depth - p.velocity) * (p.drag * dt);
        p.position += p.velocity * dt;
        p.age += dt;
    }
    p.opacity = 1.0f - glm::smoothstep(0.42f, 1.0f, p.age / p.lifetime);
}
}

void ParticleWind::Clear()
{
    particles_.clear();
    start_ = -1;
    previous_ = time_ = 0;
}

void ParticleWind::Advance(double seconds)
{
    if (seconds < start_ + time_)
        Clear();
    if (start_ < 0)
        start_ = seconds;
    previous_ = time_;
    time_ = seconds - start_;
    const float delta = static_cast<float>(time_ - previous_);
    particles_.erase(std::remove_if(particles_.begin(), particles_.end(), [delta](const Particle& p) {
        return p.age + delta >= p.lifetime;
    }), particles_.end());
    for (auto& p : particles_)
        Integrate(p, delta);
}

float ParticleWind::Emit(glm::vec3 position, glm::vec3 color, glm::vec2 pixel)
{
    const auto gust = static_cast<std::uint32_t>(time_ / interval);
    const float direction = gust % 2 == 0 ? 1.0f : -1.0f;
    const auto key = std::uint32_t(pixel.x) + 65537u * std::uint32_t(pixel.y) + 0x9e3779b9u * gust;
    const float depth = -position.z;
    const auto uv = position / depth;
    const float near_field = glm::smoothstep(0.18f, 0.55f, 1.0f / depth - 0.25f);
    const float exposure = 1.0f - glm::smoothstep(0.20f, 0.36f, -uv.y);
    if (Random(key) > (0.08f + 0.76f * near_field) * exposure)
        return 1.0f;

    // A curved front crosses the image. Use a fixed birth time for each pixel
    // instead of rolling a new emission probability on every frame.
    const float delay = Random(key ^ 17u);
    const float arrival = 0.48f + direction * uv.x - 0.95f * uv.y
                          + 0.14f * std::sin(13.0f * uv.y) + 0.94f * delay * delay;
    const double birth = gust * interval + std::clamp(arrival, 0.04f, 1.60f);
    const float age = static_cast<float>(time_ - birth);
    if (age < 0)
        return 1.0f;

    if (previous_ < birth) {
        const float lifetime = 1.25f + 0.70f * Random(key ^ 31u);
        if (age < lifetime) {
            const float drift = direction * (0.33f + 0.39f * Random(key ^ 43u));
            const float drag = 2.0f + 4.0f * Random(key ^ 67u);
            const glm::vec3 kick(0.12f * direction, 0.22f * (Random(key ^ 83u) - 0.5f),
                                0.19f * (Random(key ^ 97u) - 0.5f));
            particles_.push_back({position, kick * depth, color, pixel, 1, 0, lifetime, drag, drift, depth});
            Integrate(particles_.back(), age);
        }
    }
    return glm::smoothstep(0.12f, 0.68f, age);
}
