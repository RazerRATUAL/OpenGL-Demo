#version 410 core

out vec4 fColor;
uniform vec3 emissiveColor;
uniform float emissiveAlpha;

void main()
{
    fColor = vec4(emissiveColor, emissiveAlpha);
}
