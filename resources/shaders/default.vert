#version 330 core
in vec2 aPosition;
in vec2 aTexCoord;
out vec2 vTexCoord;
uniform mat3 uMatrix;
void main()
{
    vTexCoord = aTexCoord;
    vec3 pos = uMatrix * vec3(aPosition, 1.0);
    gl_Position = vec4(pos.xy, 0.0, 1.0);
}
