#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform vec2 uTexelSize;
uniform float uRadius;
uniform float uIntensity;
uniform vec4 uTint;
void main()
{
    float sigma = max(uRadius * 0.5, 0.5);
    int r = int(ceil(sigma * 2.0));
    float sum = 0.0;
    vec4 acc = vec4(0.0);
    for (int i = -r; i <= r; ++i) {
        float w = exp(-float(i * i) / (2.0 * sigma * sigma));
        acc += texture(uSource, vTexCoord + vec2(float(i) * uTexelSize.x, 0.0)) * w;
        sum += w;
    }
    vec4 h = acc / sum;
    acc = vec4(0.0);
    for (int i = -r; i <= r; ++i) {
        float w = exp(-float(i * i) / (2.0 * sigma * sigma));
        acc += texture(uSource, vTexCoord + vec2(0.0, float(i) * uTexelSize.y)) * w;
        sum += w;
    }
    vec4 blurred = acc / sum;
    vec4 glowPart = blurred * uTint * clamp(uIntensity * 0.5, 0.0, 1.0);
    vec4 base = texture(uSource, vTexCoord);
    fragColor = max(glowPart, base);
}
