#version 410 core

in vec3 fNormal;
in vec4 fPosEye;
in vec2 fTexCoords;
in vec4 fragPosLightSpace;

out vec4 fColor;

// Global directional light (Sun / Moon) in eye space
uniform int dirLightEnabled;
uniform vec3 lightDir;
uniform vec3 lightColor;

// 4 local point lights (courtyard fire braziers) in eye space
uniform int pointLightsEnabled;
uniform vec3 pointLightPositions[4];
uniform vec3 pointLightColors[4];

// Camera spotlight (flashlight) in eye space
uniform int spotLightEnabled;
uniform vec3 spotLightPos;
uniform vec3 spotLightDir;
uniform vec3 spotLightColor;

// Rendering & atmosphere controls
uniform int fogEnabled;
uniform vec3 fogColor;
uniform int flatShading;

// Material & texture maps
uniform sampler2D diffuseTexture;
uniform sampler2D specularTexture;
uniform sampler2D maskTexture;
uniform sampler2D shadowMap;

uniform int hasDiffuseMap;
uniform int hasSpecularMap;
uniform int hasAlphaMask;
uniform vec3 objectColor;
uniform float objectAlpha;

const float ambientStrength = 0.18f;
const float specularStrength = 0.55f;
const float shininess = 32.0f;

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

vec3 computeBlinnPhong(vec3 normal, vec3 lightDirN, vec3 lColor, vec3 viewDir,
                       vec3 diffColor, vec3 specColor, float attenuation, float shadowFactor, float ambScale)
{
    vec3 ambient = (ambientStrength * ambScale) * lColor * diffColor;
    float diff = max(dot(normal, lightDirN), 0.0f);
    vec3 diffuse = diff * lColor * diffColor;

    vec3 halfDir = normalize(lightDirN + viewDir);
    float spec = pow(max(dot(normal, halfDir), 0.0f), shininess);
    vec3 specular = specularStrength * spec * lColor * specColor;

    return attenuation * (ambient + (1.0f - shadowFactor) * (diffuse + specular));
}

float computeFog()
{
    float fogDensity = 0.035f;
    float dist = length(fPosEye.xyz);
    return clamp(exp(-pow(dist * fogDensity, 2.0f)), 0.0f, 1.0f);
}

void main()
{
    vec4 texColor = vec4(objectColor, objectAlpha);
    if (hasDiffuseMap == 1) {
        texColor = texture(diffuseTexture, fTexCoords);
        if (texColor.a < 0.1f)
            discard;
    }

    if (hasAlphaMask == 1) {
        float maskVal = texture(maskTexture, fTexCoords).r;
        if (maskVal < 0.5f)
            discard;
    }

    vec3 diffColor = texColor.rgb;
    vec3 specColor = (hasSpecularMap == 1) ? texture(specularTexture, fTexCoords).rgb : vec3(0.35f);

    // Smooth interpolated normal vs geometric flat face normal
    vec3 normalEye = (flatShading == 1)
        ? normalize(cross(dFdx(fPosEye.xyz), dFdy(fPosEye.xyz)))
        : normalize(fNormal);

    if (!gl_FrontFacing) {
        normalEye = -normalEye;
    }

    vec3 viewDir = normalize(-fPosEye.xyz);
    vec3 totalColor = vec3(0.03f) * diffColor; // subtle base fill

    // 1. Global Directional Light + PCF Shadows (carries scene ambient)
    if (dirLightEnabled == 1) {
        vec3 dirN = normalize(lightDir);
        float shadow = computeShadowPCF(normalEye, dirN);
        totalColor += computeBlinnPhong(normalEye, dirN, lightColor, viewDir, diffColor, specColor, 1.0f, shadow, 1.0f);
    }

    // 2. Local Point Lights (4 Courtyard Braziers - diffuse + specular only, no muddy ambient)
    if (pointLightsEnabled == 1) {
        for (int i = 0; i < 4; ++i) {
            vec3 toLight = pointLightPositions[i] - fPosEye.xyz;
            float dist = length(toLight);
            vec3 pDir = toLight / max(dist, 0.0001f);
            float att = 1.0f / (1.0f + 0.09f * dist + 0.032f * dist * dist);
            totalColor += computeBlinnPhong(normalEye, pDir, pointLightColors[i], viewDir, diffColor, specColor, att, 0.0f, 0.0f);
        }
    }

    // 3. Camera Spotlight (Flashlight - smooth cone, no ambient)
    if (spotLightEnabled == 1) {
        vec3 toSpot = spotLightPos - fPosEye.xyz;
        float dist = length(toSpot);
        vec3 sDir = toSpot / max(dist, 0.0001f);
        float theta = dot(sDir, normalize(-spotLightDir));
        float innerCutOff = cos(radians(11.0f));
        float outerCutOff = cos(radians(22.0f));
        float intensity = smoothstep(outerCutOff, innerCutOff, theta);
        float att = 1.0f / (1.0f + 0.07f * dist + 0.017f * dist * dist);
        if (intensity > 0.0f) {
            totalColor += intensity * computeBlinnPhong(normalEye, sDir, spotLightColor, viewDir, diffColor, specColor, att, 0.0f, 0.0f);
        }
    }

    totalColor = min(totalColor, vec3(1.0f));

    if (fogEnabled == 1) {
        float fogFactor = computeFog();
        totalColor = mix(fogColor, totalColor, fogFactor);
    }

    fColor = vec4(totalColor, texColor.a);
}
