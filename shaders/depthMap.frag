#version 410 core

in vec2 fTexCoords;

uniform sampler2D maskTexture;
uniform int hasAlphaMask;

void main()
{
    if (hasAlphaMask == 1) {
        if (texture(maskTexture, fTexCoords).r < 0.5f)
            discard;
    }
}
