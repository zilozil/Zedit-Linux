#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform float uIntensity;
uniform float uBlockSize;
uniform int uSeed;
uniform float uTime;
float hash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7)) + uSeed) * 43758.5453);
}
void main()
{
    vec2 uv = vTexCoord;
    float row = floor(uv.y * uBlockSize);
    float n = hash(vec2(row, floor(uTime * 12.0)));
    if (n > 1.0 - uIntensity * 0.3)
        uv.x += (hash(vec2(row, 1.7)) - 0.5) * uIntensity * 0.3;
    float shift = (hash(vec2(floor(uTime * 8.0), 3.3)) - 0.5) * uIntensity * 0.02;
    vec4 c;
    c.r = texture(uSource, uv + vec2(shift, 0.0)).r;
    c.g = texture(uSource, uv).g;
    c.b = texture(uSource, uv - vec2(shift, 0.0)).b;
    c.a = texture(uSource, uv).a;
    if (hash(vec2(row, 9.1)) > 1.0 - uIntensity * 0.1)
        c = vec4(c.g, c.b, c.r, c.a);
    fragColor = c;
}
