#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform vec2 uTexelSize;
uniform float uWidth;
uniform vec4 uColor;
void main()
{
    vec4 base = texture(uSource, vTexCoord);
    float a = base.a;
    if (uWidth > 0.0) {
        float r = uWidth;
        float ring = 0.0;
        for (int y = -8; y <= 8; ++y) {
            for (int x = -8; x <= 8; ++x) {
                float d = length(vec2(float(x), float(y)));
                if (d > r || d < 0.001)
                    continue;
                ring += texture(uSource, vTexCoord + vec2(float(x), float(y)) * uTexelSize).a;
            }
        }
        ring /= 289.0;
        float outline = clamp(ring - base.a, 0.0, 1.0) * uColor.a;
        float outA = base.a + outline * (1.0 - base.a);
        vec3 rgb = base.rgb * base.a + uColor.rgb * outline * (1.0 - base.a);
        rgb /= max(outA, 0.0001);
        fragColor = vec4(rgb * outA, outA);
        return;
    }
    fragColor = base;
}
