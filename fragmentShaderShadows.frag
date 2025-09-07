#version 330 core

in vec2 TexCoords;
uniform sampler2D texture1;
uniform bool useTexture;

out vec4 FragColor;

void main()
{
    vec4 texColor = vec4(1.0);

    if (useTexture) {
        texColor = texture(texture1, TexCoords);
    
        // keep only translucent or solid regions
        if (texColor.a == 0.0) {
            discard;
            return;
        }
    
        FragColor = vec4(texColor.rgb * 2, texColor.a * 1.25);
    } 
}