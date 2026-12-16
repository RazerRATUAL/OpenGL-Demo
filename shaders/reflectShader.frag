#version 410 core

in vec3 fNormalEye;
in vec4 fPosEye;
in vec3 fPosWorld;
in vec3 fNormalWorld;
in vec4 fragPosLightSpace;

out vec4 fColor;

uniform vec3 lightDir;
uniform vec3 lightColor;
uniform vec3 cameraPos;
uniform vec3 baseTint;
uniform float reflectionFactor;
uniform int fogEnabled;
uniform vec3 fogColor;
uniform int flatShading;

uniform sampler2D shadowMap;
uniform samplerCube skybox;

float computeShadowPCF(vec3 normalEye, vec3 lightDirN)
{
    vec3 projected = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projected = projected * 0.5f + 0.5f;
    if (projected.z > 1.0f || any(lessThan(projected.xy, vec2(0.0f))) || any(greaterThan(projected.xy, vec2(1.0f))))
        return 0.0f;

    float bias = max(0.004f * (1.0f - dot(normalEye, lightDirN)), 0.0012f);
    vec2 texelSize = 1.0f / vec2(textureSize(shadowMap, 0));
    float shadow = 0.0f;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(shadowMap, projected.xy + vec2(x, y) * texelSize).r;
            shadow += (projected.z - bias > pcfDepth) ? 1.0f : 0.0f;
        }
    }
    return shadow / 9.0f;
}

void main()
{
    vec3 normalEye = (flatShading == 1)
        ? normalize(cross(dFdx(fPosEye.xyz), dFdy(fPosEye.xyz)))
        : normalize(fNormalEye);

    vec3 lightDirN = normalize(lightDir);
    vec3 viewDirN = normalize(-fPosEye.xyz);

    vec3 ambient = 0.2f * lightColor * baseTint;
    vec3 diffuse = max(dot(normalEye, lightDirN), 0.0f) * lightColor * baseTint;
    vec3 halfDir = normalize(lightDirN + viewDirN);
    vec3 specular = 0.9f * pow(max(dot(normalEye, halfDir), 0.0f), 64.0f) * lightColor;

    float shadow = computeShadowPCF(normalEye, lightDirN);
    vec3 litColor = min(ambient + (1.0f - shadow) * (diffuse + specular), 1.0f);

    vec3 I = normalize(fPosWorld - cameraPos);
    vec3 R = reflect(I, normalize(fNormalWorld));
    vec3 skyColor = texture(skybox, R).rgb * baseTint;

    vec3 color = mix(litColor, skyColor, reflectionFactor);

    if (fogEnabled == 1) {
        float dist = length(fPosEye.xyz);
        float fogFactor = clamp(exp(-pow(dist * 0.035f, 2.0f)), 0.0f, 1.0f);
        color = mix(fogColor, color, fogFactor);
    }

    fColor = vec4(color, 1.0f);
}
