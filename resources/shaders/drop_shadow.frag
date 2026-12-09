#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform vec2 uTexelSize;
uniform vec2 uOffset;
uniform float uRadius;
uniform float uStrength;
uniform vec4 uColor;
void main()
{
    float sigma = max(uRadius * 0.5, 0.5);
    int r = int(ceil(sigma * 2.0));
    float sum = 0.0;
    float acc = 0.0;
    for (int i = -r; i <= r; ++i) {
        float w = exp(-float(i * i) / (2.0 * sigma * sigma));
        acc += texture(uSource, vTexCoord + vec2(float(i) * uTexelSize.x, 0.0)).a * w;
        sum += w;
    }
    float ha = acc / sum;
    acc = 0.0;
    for (int i = -r; i <= r; ++i) {
        float w = exp(-float(i * i) / (2.0 * sigma * sigma));
        acc += texture(uSource, vTexCoord + vec2(0.0, float(i) * uTexelSize.y)).a * w;
        sum += w;
    }
    float shadowA = ((acc / sum) * ha) * uStrength * uColor.a;
    vec4 shadow = vec4(uColor.rgb * shadowA, shadowA);
    vec2 off = uOffset * uTexelSize;
    vec4 base = texture(uSource, vTexCoord - off);
    float outA = shadow.a + base.a * (1.0 - shadow.a);
    vec3 outRgb = (shadow.rgb * shadow.a + base.rgb * base.a * (1.0 - shadow.a)) / max(outA, 0.0001);
    fragColor = vec4(outRgb * outA, outA);
}
