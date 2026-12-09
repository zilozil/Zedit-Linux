#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform float uProgress;
uniform float uAngle;
uniform float uSoftness;
void main()
{
    vec4 c = texture(uSource, vTexCoord);
    vec2 dir = vec2(cos(radians(uAngle)), sin(radians(uAngle)));
    float p = dot(vTexCoord - vec2(0.5), dir) + 0.5;
    float s = max(uSoftness * 0.01, 0.001);
    float a = smoothstep(uProgress - s, uProgress + s, p);
    fragColor = vec4(c.rgb, c.a * a);
}
