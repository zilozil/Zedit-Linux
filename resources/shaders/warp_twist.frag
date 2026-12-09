#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform float uAngle;
uniform float uRadius;
void main()
{
    vec2 c = vec2(0.5);
    vec2 d = vTexCoord - c;
    float r = length(d);
    float limit = uRadius * 0.01;
    float t = clamp(1.0 - r / max(limit, 0.001), 0.0, 1.0);
    float a = radians(uAngle) * t * t;
    float ca = cos(a);
    float sa = sin(a);
    mat2 rot = mat2(ca, -sa, sa, ca);
    fragColor = texture(uSource, c + rot * d);
}
