#version 330 core

in vec2 vUV;

uniform vec3 uColor;
uniform float uAlpha;
uniform int uUseTexture;
uniform sampler2D uTexture;

out vec4 fragColor;

void main()
{
    if (uUseTexture != 0) {
        float coverage = texture(uTexture, vUV).r;
        fragColor = vec4(uColor, uAlpha * coverage);
    } else {
        fragColor = vec4(uColor, uAlpha);
    }
}
