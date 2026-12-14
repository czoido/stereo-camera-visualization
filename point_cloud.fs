#version 330 core

out vec4 FragColor;
in vec3 vertexColor;
uniform float scanCycle;

void main()
{
    float intensity = 1.0;
    if (scanCycle >= 0.0) {
        vec2 delta = 2.0 * gl_PointCoord - 1.0;
        intensity = exp(-3.2 * dot(delta, delta));
    }
    FragColor = vec4(vertexColor * intensity, 1.0);
}
