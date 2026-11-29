#version 330 core
out vec4 FragColor;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;

uniform vec3 viewPos;
uniform vec3 lightPos[4];
uniform vec3 lightColor[4];
uniform int lightCount;

uniform int materialType; // 0Ç½ 1µØÌº 2Ìì»¨°å 3µÆÕÖ
uniform float time;

// ¹şÏ£ÓëÔëÉù
float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

vec3 proceduralTexture(vec2 uv) {
    if (materialType == 0) {
        // Ç½Ö½£ºµ­»Æµ×É« + ÊúÏòÌõÎÆ + ÎÛ×ÕÔëÉù
        vec3 base = vec3(0.85, 0.80, 0.55);
        float stripe = step(0.5, fract(uv.x * 20.0)) * 0.05;
        float stain = noise(uv * 8.0) * 0.15;
        return base - stripe - stain;
    } else if (materialType == 1) {
        // µØÌº£º»Ò»Æ + Ï¸ÃÜÔëÉù
        vec3 base = vec3(0.55, 0.50, 0.35);
        float n = noise(uv * 80.0) * 0.15;
        return base + n;
    } else if (materialType == 2) {
        // Ìì»¨°å£ºÇ³É« + Íø¸ñ
        vec3 base = vec3(0.75, 0.75, 0.70);
        float grid = max(step(0.96, fract(uv.x * 10.0)), step(0.96, fract(uv.y * 10.0)));
        return base - grid * 0.15;
    } else {
        // µÆÕÖ£ºÁÁ°× + ÇáÎ¢ÉÁË¸
        float flicker = 0.9 + 0.1 * sin(time * 20.0 + uv.x * 10.0);
        return vec3(1.0, 1.0, 0.9) * flicker;
    }
}

void main() {
    vec3 baseColor = proceduralTexture(TexCoord);

    // »·¾³¹â
    vec3 ambient = 0.15 * baseColor;

    vec3 norm = normalize(Normal);
    vec3 result = ambient;
    for (int i = 0; i < lightCount; ++i) {
        vec3 lightDir = normalize(lightPos[i] - FragPos);
        float distance = length(lightPos[i] - FragPos);
        float attenuation = 1.0 / (1.0 + 0.09 * distance + 0.032 * distance * distance);

        float diff = max(dot(norm, lightDir), 0.0);
        vec3 diffuse = diff * lightColor[i] * baseColor;
        result += (diffuse + 0.2 * lightColor[i] * baseColor) * attenuation;
    }

    // Îí
    float fogStart = 3.0;
    float fogEnd = 22.0;
    float fogFactor = clamp((fogEnd - length(viewPos - FragPos)) / (fogEnd - fogStart), 0.0, 1.0);
    vec3 fogColor = vec3(0.45, 0.42, 0.30);
    result = mix(fogColor, result, fogFactor);

    FragColor = vec4(result, 1.0);
}