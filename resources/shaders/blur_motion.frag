#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform vec2 uTexelSize;
uniform float uAngle;
uniform float uLength;
void main()
{
    vec2 dir = vec2(cos(radians(uAngle)), sin(radians(uAngle))) * uLength * uTexelSize;
    const int steps = 16;
    vec4 acc = vec4(0.0);
    for (int i = 0; i < steps; ++i) {
        float t = (float(i) / float(steps - 1) - 0.5);
        acc += texture(uSource, vTexCoord + dir * t);
    }
    fragColor = acc / float(steps);
}
