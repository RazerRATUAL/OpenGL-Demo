#version 410 core

layout(location=0) in vec3 vPosition;
layout(location=2) in vec2 vTexCoords;

out vec2 fTexCoords;

uniform mat4 lightSpaceTrMatrix;
uniform mat4 model;

void main()
{
    vec4 worldPos = model * vec4(vPosition, 1.0f);
    fTexCoords = vTexCoords;
    gl_Position = lightSpaceTrMatrix * worldPos;
}
