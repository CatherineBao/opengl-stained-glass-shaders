#version 410 core
out vec4 FragColor;

in vec2 FragTexCoords;
in vec3 FragPos;           // World space
in vec3 Normal;            // World space
in vec4 FragPosLightSpace; // Light space

uniform sampler2D texture1;
uniform sampler2D shadowMap;
uniform sampler2D shadowMapColor;

uniform int useTexture;
uniform mat4 model;
uniform mat4 view;
uniform mat4 lightSpaceMatrix;
uniform bool semiTrans;
uniform vec3 cameraPos;
uniform vec3 planeColor;

vec3 lightPos = vec3(5.0f, 10.0f, 5.0f);
vec3 diffuse = vec3(0.6); 
vec3 specular = vec3(1.0); 
vec3 ambient = vec3(0.3, 0.3, 0.3); 
float power = 10.0; 

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

float valueNoise(vec2 uv) {
    vec2 i = floor(uv);
    vec2 f = fract(uv);
    float a = hash(i);
    float b = hash(i + vec2(1.0, 0.0));
    float c = hash(i + vec2(0.0, 1.0));
    float d = hash(i + vec2(1.0, 1.0));
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

vec3 perturbNormal(vec2 uv, float strength) {
    float dx = valueNoise(uv + vec2(0.01, 0.0)) - valueNoise(uv - vec2(0.01, 0.0));
    float dy = valueNoise(uv + vec2(0.0, 0.01)) - valueNoise(uv - vec2(0.0, 0.01));
    return normalize(vec3(-dx * strength, -dy * strength, 1.0));
}

float halftone(vec2 uv, float scale) {
    vec2 grid = fract(uv * scale);
    float dist = length(grid - 0.5);
    float tone = smoothstep(0.45, 0.2, dist);
    return 0.6 + 0.4 * tone; 
}

vec4 ShadowCalculation(vec4 fragPosLightSpace, vec3 N, vec3 L) {
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;
    if (projCoords.z > 1.0) return vec4(0.0);

    float currentDepth = projCoords.z;
    float bias = max(0.0007 * (1.0 - dot(N, L)), 0.0005);
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);

    vec3 sumColor = vec3(0.0);
    int samples = 0;

    vec2 offsetR = vec2(-0.0007, 0.0);
    vec2 offsetG = vec2(0.0, 0.0);
    vec2 offsetB = vec2(0.0007, 0.0);

    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            vec2 offset = vec2(x, y) * texelSize;

            float closestDepth = texture(shadowMap, projCoords.xy + offset).r;
            if (currentDepth - bias > closestDepth) {
                float r = texture(shadowMapColor, projCoords.xy + offset + offsetR).r;
                float g = texture(shadowMapColor, projCoords.xy + offset + offsetG).g;
                float b = texture(shadowMapColor, projCoords.xy + offset + offsetB).b;
                sumColor += vec3(r, g, b);
            } else {
                sumColor += vec3(1.0);
            }
            samples++;
        }
    }

    vec3 finalColor = sumColor / float(samples);
    return vec4(finalColor, 1.0); 
}


void main() {
    vec3 P = FragPos;
    vec3 N = normalize(Normal);
    vec3 L = normalize(lightPos - P);
    vec3 V = normalize(cameraPos - P);
    vec3 H = normalize(L + V);

    vec4 shadowFactor = ShadowCalculation(FragPosLightSpace, N, L);
    float effectiveAlpha = shadowFactor.a * (useTexture == 1 ? 0.5 : 0.8);
    vec3 lighting = ambient;

    vec3 diffuseComp  = max(dot(N, L), 0.0) * diffuse;
    vec3 specularComp = pow(max(dot(N, H), 0.0), power) * specular;
    lighting += diffuseComp + specularComp;

    if (shadowFactor.rgb != vec3(1.0)) {
        lighting *= mix(vec3(1.0), shadowFactor.rgb, effectiveAlpha);
    }

    if (useTexture == 1) {
        vec4 texColor = texture(texture1, FragTexCoords);
        float alpha = texColor.a;

        vec3 planeColor = vec3(0.2, 0.5, 0.8);
        vec3 glowColor = texColor.rgb;
        float glowBoost = 2;  // Increase for stronger glow

        if (alpha < 1.0) {
            float bumpFreq = 200.0;
            float bumpAmp = 1.5;
            vec3 perturbedNormal = perturbNormal(FragTexCoords * bumpFreq, bumpAmp);
            float fresnel = pow(1.0 - abs(perturbedNormal.z), 4.0);

            vec2 offsetBase = perturbedNormal.xy * 0.001;
            vec3 aberratedColor = vec3(
                texture(texture1, FragTexCoords + offsetBase * 100.0).r,
                texture(texture1, FragTexCoords).g,
                texture(texture1, FragTexCoords - offsetBase * 100.0).b
            );

            aberratedColor = mix(aberratedColor, planeColor, 0.15 * fresnel);
            aberratedColor *= halftone(FragTexCoords, 150.0);

            glowColor = aberratedColor;
        }

        // Apply shadow tint
        glowColor *= mix(vec3(1.0), shadowFactor.rgb, effectiveAlpha);

        // Add glow
        glowColor += glowColor * glowBoost * 0.5;  // Brighten highlights

        FragColor = vec4(glowColor, texColor.a);
    } else {
        // vec3 baseColor = vec3(0.5, 0.65, 0.9);
        FragColor = vec4(planeColor * lighting, 1.0);
    }
}
