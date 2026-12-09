#version 330 core
in vec2 vTexCoord;
out vec4 fragColor;
uniform sampler2D uSource;
uniform vec2 uTexelSize;
uniform float uCell;
void main()
{
    vec2 cell = max(vec2(uCell), vec2(1.0));
    vec2 uv = (floor(vTexCoord * textureSize(uSource, 0) / cell) + 0.5) * cell / textureSize(uSource, 0);
    fragColor = texture(uSource, uv);
}
