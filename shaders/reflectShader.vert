#version 410 core

layout(location=0) in vec3 vPosition;
layout(location=1) in vec3 vNormal;

out vec3 fNormalEye;
out vec4 fPosEye;
out vec3 fPosWorld;
out vec3 fNormalWorld;
out vec4 fragPosLightSpace;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat3 normalMatrix;
uniform mat4 lightSpaceTrMatrix;

void main()
{
    vec4 worldPos = model * vec4(vPosition, 1.0f);
    fPosWorld = worldPos.xyz;
    fNormalWorld = normalize(mat3(transpose(inverse(model))) * vNormal);
    fPosEye = view * worldPos;
    fNormalEye = normalize(normalMatrix * vNormal);
    fragPosLightSpace = lightSpaceTrMatrix * worldPos;
    gl_Position = projection * fPosEye;
}
