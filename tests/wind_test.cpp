#include "particle_wind.hpp"

#include <algorithm>
#include <cmath>
#include <glm/geometric.hpp>
#include <iostream>
#include <stdexcept>

int main()
{
    try {
        auto emit_grid = [](ParticleWind& wind) {
            bool dimmed = false;
            // Hold the source still within 0.1 units of the optical axis.
            for (int y = 0; y < 40; ++y) {
                for (int x = 0; x < 40; ++x) {
                    const glm::vec3 point((x - 20) * 0.005f, (y - 20) * 0.005f, -0.9f);
                    const float opacity = wind.Emit(point, glm::vec3(0.8f), glm::vec2(x, y));
                    if (!(opacity >= 0 && opacity <= 1))
                        throw std::runtime_error("Invalid source opacity");
                    dimmed = dimmed || opacity < 0.8f;
                }
            }
            return dimmed;
        };
        ParticleWind wind;
        bool dimmed = false;
        bool transported = false;
        constexpr int stop = 36;  // 1.2 seconds at 30 fps, during the first gust.
        for (int frame = 0; frame <= stop; ++frame) {
            wind.Advance(frame / 30.0);
            dimmed |= emit_grid(wind);
            for (const auto& particle : wind.Particles()) {
                if (!std::isfinite(glm::length(particle.position)) ||
                    !std::isfinite(glm::length(particle.velocity)) || !std::isfinite(particle.opacity))
                    throw std::runtime_error("Non-finite particle state");
                transported = transported || (particle.position.x > 0.4f && particle.opacity > 0.05f);
            }
        }
        if (!dimmed || !transported)
            throw std::runtime_error("Expected a dimmer source and visible particles beyond its edges");

        if (wind.Particles().empty())
            throw std::runtime_error("No particles during the gust");
        // A slow renderer must catch up without losing or duplicating emissions.
        ParticleWind slow;
        slow.Advance(0);
        slow.Advance(stop / 30.0);
        emit_grid(slow);
        if (slow.Particles().size() != wind.Particles().size())
            throw std::runtime_error("Emission count changed with frame rate");
        slow.Advance(4.8);
        emit_grid(slow);
        if (std::none_of(slow.Particles().begin(), slow.Particles().end(), [](const auto& p) {
                return p.position.x < -0.4f && p.opacity > 0.05f;
            }))
            throw std::runtime_error("The second gust did not carry particles to the left");

        const auto sample = wind.Particles().back();
        for (int frame = 1; frame <= 6; ++frame)
            wind.Advance((stop + frame) / 30.0);
        if (std::none_of(wind.Particles().begin(), wind.Particles().end(), [&](const auto& particle) {
                return particle.pixel == sample.pixel && glm::distance(particle.position, sample.position) > 0.01f;
            }))
            throw std::runtime_error("Expected detached particles to keep moving after emission stopped");

        slow.Clear();
        if (!slow.Particles().empty())
            throw std::runtime_error("Clear left particles alive");
        for (int frame = 7; frame < 90; ++frame)
            wind.Advance((stop + frame) / 30.0);
        if (!wind.Particles().empty())
            throw std::runtime_error("Particles did not expire after emission stopped");
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
