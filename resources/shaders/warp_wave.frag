#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform float uAmplitude;
uniform float uWavelength;
uniform float uSpeed;
uniform float uVertical;
uniform float uTime;
void main()
{
    vec2 uv = vTexCoord;
    float phase = uv.x * 2.0 * 3.14159265 / max(uWavelength * 0.01, 0.01) + uTime * uSpeed * 0.1;
    float off = sin(phase) * uAmplitude * 0.01;
    if (uVertical > 0.5)
        uv.x += off;
    else
        uv.y += off;
    fragColor = texture(uSource, uv);
}
