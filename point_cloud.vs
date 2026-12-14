#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aCol;
layout (location = 2) in vec2 aPixel;
layout (location = 3) in float aOpacity;

out vec3 vertexColor;

uniform mat4 view;
uniform mat4 projection;
uniform float scanCycle;
uniform float rows;

// Anchor the noise to each sample so particles follow continuous paths.
float noise1D(float n)
{
    float p = fract(n * 0.1031);
    p *= p + 33.33;
    return fract(p * (p + p));
}

void main()
{
    vec3 position = aPos;
    vertexColor = mix(aCol, vec3(0.553, 0.992, 1.0), 0.5);
    if (scanCycle >= 0.0) {
        float phase = scanCycle * 6.2831853;
        float id = aPixel.x + aPixel.y * 512.0;
        float seed = noise1D(id);
        float stripe = noise1D(aPixel.y);
        float nearField = smoothstep(0.23, 0.55, -1.0 / aPos.z - 0.25);
        float luma = dot(aCol, vec3(0.2126, 0.7152, 0.0722));
        vec2 uv = aPos.xy / -aPos.z;

        // A traveling wave breaks the surface into streaks and stray particles.
        float wave = uv.y + 0.055 * sin(uv.x * 9.0 + phase) - 0.43 * cos(phase);
        float band = exp(-65.0 * wave * wave);
        float dust = pow(seed, 13.0) * (0.18 + 0.82 * band);
        position *= 1.35;
        position.x += (stripe - 0.5) * 0.014 * band + dust * 0.78 * sin(phase + uv.y * 5.0);
        position.yz += dust * vec2(noise1D(id + 19.0) - 0.5, noise1D(id + 37.0) - 0.5) * 0.45;

        // Keep the near surface bright. Let the floor trail off into the distance.
        float ground = smoothstep(0.64, 0.78, aPixel.y / rows) * smoothstep(0.10, 0.34, luma);
        float lines = mix(0.23, 1.0, mod(aPixel.y, 2.0)) * (0.8 + 0.4 * stripe);
        vec3 ice = mix(vec3(0.15, 0.85, 0.96), vec3(0.96, 1.0, 1.0), smoothstep(0.04, 0.48, luma));
        float light = 0.70 + 0.60 * sqrt(luma) + 0.42 * band;
        float falloff = 1.0 - smoothstep(0.32, 0.66, abs(uv.x));
        vec3 distant = vec3(0.10, 0.47, 0.72) * (0.04 + 0.24 * luma) * pow(seed, 6.0) * falloff;
        vec3 surface = mix(distant, ice * light, nearField);
        vec3 floorLight = vec3(0.04, 0.32, 0.55) * (0.12 + 0.60 * pow(stripe, 3.0));
        surface = mix(surface, floorLight * falloff, ground);
        vertexColor = surface * lines * (0.7 + seed * 0.6);
    }
    vertexColor *= aOpacity;
    gl_Position = projection * view * vec4(position, 1.0);
}
