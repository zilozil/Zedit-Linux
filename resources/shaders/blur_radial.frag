#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform float uAmount;
uniform vec2 uCenter;
void main()
{
    const int steps = 16;
    vec2 dir = (vTexCoord - uCenter) * uAmount * 0.01;
    vec4 acc = vec4(0.0);
    for (int i = 0; i < steps; ++i) {
        float t = float(i) / float(steps - 1) - 0.5;
        acc += texture(uSource, vTexCoord - dir * t);
    }
    fragColor = acc / float(steps);
}
