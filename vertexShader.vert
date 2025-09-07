#version 410 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aTexCoords;
layout (location = 2) in vec3 aNormal;

out vec2 FragTexCoords;
out vec3 FragPos;           // World space
out vec3 Normal;            // World space
out vec4 FragPosLightSpace; // Light space

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat4 lightSpaceMatrix;

void main()
{
    vec4 worldPos = model * vec4(aPos, 1.0);
    FragPos = worldPos.xyz;
    Normal = mat3(transpose(inverse(model))) * aNormal;
    FragPosLightSpace = lightSpaceMatrix * worldPos;
    FragTexCoords = aTexCoords;
    gl_Position = projection * view * worldPos;
}