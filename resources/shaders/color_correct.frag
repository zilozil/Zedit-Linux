#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform float uExposure;
uniform float uContrast;
uniform float uSaturation;
uniform float uVibrance;
uniform float uTemperature;
uniform float uTint;
uniform float uGamma;
vec3 rgb2hsv(vec3 c)
{
    vec4 K = vec4(0.0, -1.0 / 3.0, 2.0 / 3.0, -1.0);
    vec4 p = mix(vec4(c.bg, K.wz), vec4(c.gb, K.xy), step(c.b, c.g));
    vec4 q = mix(vec4(p.xyw, c.r), vec4(c.r, p.yzx), step(p.x, c.r));
    float d = q.x - min(q.w, q.y);
    return vec3(abs(q.z + (q.w - q.y) / (6.0 * d + 1e-10)), d / (q.x + 1e-10), q.x);
}
vec3 hsv2rgb(vec3 c)
{
    vec3 p = abs(fract(c.xxx + vec3(1.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}
void main()
{
    vec4 c = texture(uSource, vTexCoord);
    vec3 rgb = c.rgb;
    rgb *= pow(2.0, uExposure);
    rgb += vec3(uTemperature * 0.1, 0.0, -uTemperature * 0.1);
    rgb += vec3(0.0, uTint * 0.1, 0.0);
    rgb = (rgb - 0.5) * (1.0 + uContrast) + 0.5;
    vec3 hsv = rgb2hsv(max(rgb, 0.0));
    hsv.y *= (1.0 + uSaturation);
    hsv.y += uVibrance * (1.0 - hsv.y) * hsv.y;
    rgb = hsv2rgb(hsv);
    rgb = pow(max(rgb, 0.0), vec3(1.0 / max(uGamma, 0.01)));
    fragColor = vec4(clamp(rgb, 0.0, 1.0) * c.a, c.a);
}
