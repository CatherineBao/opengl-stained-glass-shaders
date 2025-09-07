#include <GL/glew.h>
#include <GL/freeglut.h>
#include <iostream>
#include <glm.hpp>
#include <gtc/matrix_transform.hpp>
#include <gtc/type_ptr.hpp>
#include <cyTriMesh.h>
#include "cyAlphaDistribution.h"
#include <cyGL.h>
#include <lodepng.h>
#include <map>

using namespace std;

struct Face {
    glm::vec3 center; 
    GLint first;      
    GLsizei count;    
};

std::vector<Face> cubeFaces;

// Object
cy::GLSLProgram program;
//cy::GLSLProgram planeProgram;
GLuint planeVAO, planeVBO;
glm::vec3 planeColor = glm::vec3(0.5, 0.65, 0.9);

GLuint windowTexture;

// Rotation
float yaw = -44;
float pitch = 59; 
const float PI = 3.1415926f;
int mouseX, mouseY;
int mouseXright, mouseYright;
float zPos = 6.5f;
bool zoom = false, rotated = false;
glm::vec3 lightPosition;

// Cubes
GLuint cubeVAO, cubeVBO;
glm::vec3 cubePosition = glm::vec3(0.0f, 0.0f, 0.0f);

// depth map
cy::GLSLProgram depthProgram;
cy::GLSLProgram depthProgram2;
GLuint depthMapFBO;
GLuint depthMapTexture;
GLuint colorMapTexture;
const GLuint SHADOW_WIDTH = 2048, SHADOW_HEIGHT = 2048;

bool normalRender = true;
bool semiTransparentShadow = false;

void render();

void changeViewPort(int w, int h)
{
    glViewport(0, 0, w, h);
}

void mouseMove(int x, int y) {
    if (zoom) {
        zPos += (y - mouseYright) * 0.05f;
        zPos = max(1.0f, min(100.0f, zPos));
        mouseXright = x;
        mouseYright = y;
    }
    else if (rotated) {
        yaw += (x - mouseX) * 0.15f;
        pitch += (y - mouseY) * 0.15f;
        pitch = max(-89.0f, min(89.0f, pitch));
        mouseX = x;
        mouseY = y;
    }
    glutPostRedisplay();
}

void mousePressed(int button, int state, int x, int y) {
    if (button == GLUT_RIGHT_BUTTON) {
        zoom = (state == GLUT_DOWN);
        mouseXright = x;
        mouseYright = y;
    }
    else if (button == GLUT_LEFT_BUTTON) {
        rotated = (state == GLUT_DOWN);
        mouseX = x;
        mouseY = y;
    }
}

void keyboard(unsigned char key, int x, int y) {
    switch (key) {
    case ' ': // Space key
        normalRender = !normalRender;
        std::cout << "Normal Render: " << (normalRender ? "ON" : "OFF") << std::endl;
        render();
        break;
    }
    glutPostRedisplay();
}

void handleArrowKeys(int key, int x, int y) {
    const float delta = 0.2f;
    switch (key) {
    case GLUT_KEY_LEFT:  planeColor.x -= delta; break;
    case GLUT_KEY_RIGHT: planeColor.x += delta; break;
    case GLUT_KEY_UP:    planeColor.z -= delta; break;
    case GLUT_KEY_DOWN:  planeColor.z += delta; break;
    case GLUT_KEY_PAGE_UP:   planeColor.y += delta; break;
    case GLUT_KEY_PAGE_DOWN: planeColor.y -= delta; break;
    }
    std::cout << "Light Position: (" << lightPosition.x << ", "
        << lightPosition.y << ", " << lightPosition.z << ")\n";
    glutPostRedisplay();
}


void renderShadowMap(glm::vec3 cameraPosition, glm::mat4 model, glm::mat4 lightSpaceMatrix) {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (normalRender) {
        /*shadowMap.Bind();*/
        glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
        glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
    }

    //glDisable(GL_ALPHA_TEST);
    glEnable(GL_ALPHA_TEST);

    glDisable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);

    GLfloat clearColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glClearBufferfv(GL_COLOR, 0, clearColor);
    glEnable(GL_DEPTH_TEST);

    glClear(GL_DEPTH_BUFFER_BIT);

    depthProgram.Bind();
    
    glUniformMatrix4fv(glGetUniformLocation(depthProgram.GetID(), "lightSpaceMatrix"),
        1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));

    glUniformMatrix4fv(glGetUniformLocation(depthProgram.GetID(), "model"),
        1, GL_FALSE, glm::value_ptr(model));

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, windowTexture);
    glUniform1i(glGetUniformLocation(depthProgram.GetID(), "texture1"), 0);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); 

    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_TRUE);


    glBindVertexArray(cubeVAO);

    glUniform1i(glGetUniformLocation(depthProgram.GetID(), "useTexture"), 1);

    // draw
    // sort
    std::map<float, Face> sortedFaces;
    for (const auto& face : cubeFaces) {
        glm::vec3 worldCenter = glm::vec3(model * glm::vec4(face.center, 1.0f));
        float distance = glm::length(cameraPosition - worldCenter);
        sortedFaces[distance] = face;
    }

    // draw
    glBindVertexArray(cubeVAO);
    for (auto face = sortedFaces.rbegin(); face != sortedFaces.rend(); ++face) {
        glDrawArrays(GL_TRIANGLES, face->second.first, face->second.count);
    }

    glUniform1i(glGetUniformLocation(depthProgram.GetID(), "useTexture"), 0);

    // glDisable(GL_BLEND);

    glBindVertexArray(planeVAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    if (normalRender) {
        /*shadowMap.Unbind();*/
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

}

void render() {
    float x = zPos * sin(yaw * (PI / 180)) * cos(pitch * (PI / 180));
    float y = zPos * sin(pitch * (PI / 180));
    float z = zPos * cos(yaw * (PI / 180)) * cos(pitch * (PI / 180));
    glm::vec3 cameraPosition(x, y, z);
    std::cout << "Yaw: ("
        << yaw << " Pitch: "
        << pitch << ")" << std::endl;


    glm::mat4 projection = glm::perspective(glm::radians(45.0f), 1.0f, 0.1f, 100.0f);
    glm::mat4 view = glm::lookAt(cameraPosition, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, cubePosition);

    //glm::mat4 lightProjection = glm::perspective(glm::radians(90.0f), 1.0f, 1.0f, 100.0f);
    //glm::mat4 lightView = glm::lookAt(
    //    glm::vec3(5.0f, 10.0f, 5.0f),
    //    glm::vec3(0.0f, 0.0f, 0.0f),
    //    glm::vec3(0.0f, 1.0f, 0.0f)
    //);
    //glm::mat4 lightSpaceMatrix = lightProjection * lightView;


    float near_plane = 1.0f, far_plane = 100.0f;
    glm::mat4 lightProjection = glm::ortho(-4.5f, 4.5f, -4.5f, 4.5f, near_plane, far_plane);
    // lightPosition = glm::vec3(2.0f, 2.5f, 1.0f);

    // Light’s view matrix
    glm::mat4 lightView = glm::lookAt(lightPosition,
        glm::vec3(0.0f, 0.0f, 0.0f),
        glm::vec3(0.0f, 1.0f, 0.0f));  

    glm::mat4 lightSpaceMatrix = lightProjection * lightView;

    renderShadowMap(cameraPosition, model, lightSpaceMatrix);

    if (normalRender) {
        glViewport(0, 0, 1024, 1024);

        program.Bind();
        glUniformMatrix4fv(glGetUniformLocation(program.GetID(), "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        glUniformMatrix4fv(glGetUniformLocation(program.GetID(), "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(program.GetID(), "model"), 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(program.GetID(), "lightSpaceMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceMatrix)); // Add this

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, windowTexture);
        glUniform1i(glGetUniformLocation(program.GetID(), "texture1"), 0);

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, depthMapTexture);
        glUniform1i(glGetUniformLocation(program.GetID(), "shadowMap"), 1);

        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, colorMapTexture);
        glUniform1i(glGetUniformLocation(program.GetID(), "shadowMapColor"), 2);

        glUniform3fv(glGetUniformLocation(program.GetID(), "planeColor"), 1, glm::value_ptr(planeColor));
        glUniform3fv(glGetUniformLocation(program.GetID(), "cameraPos"), 1, glm::value_ptr(cameraPosition));
        
        glUniform1i(glGetUniformLocation(program.GetID(), "useTexture"), 0);

        glBindVertexArray(planeVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        //glBindVertexArray(0);
        
        // sort
        std::map<float, Face> sortedFaces;
        for (const auto& face : cubeFaces) {
            glm::vec3 worldCenter = glm::vec3(model * glm::vec4(face.center, 1.0f));
            float distance = glm::length(cameraPosition - worldCenter);
            sortedFaces[distance] = face;
        }

        glEnable(GL_BLEND);
        glDepthMask(GL_FALSE);

        glUniform1i(glGetUniformLocation(program.GetID(), "useTexture"), 1);

        // draw
        glBindVertexArray(cubeVAO);
        for (auto face = sortedFaces.rbegin(); face != sortedFaces.rend(); ++face) {
            glDrawArrays(GL_TRIANGLES, face->second.first, face->second.count);
        }

        glBindVertexArray(0);

        //planeProgram.Bind();
        // plane
        //glUseProgram(planeProgram.GetID());
        //glUniformMatrix4fv(glGetUniformLocation(planeProgram.GetID(), "model"), 1, GL_FALSE, glm::value_ptr(model));
        //glUniformMatrix4fv(glGetUniformLocation(planeProgram.GetID(), "view"), 1, GL_FALSE, glm::value_ptr(view));
        //glUniformMatrix4fv(glGetUniformLocation(planeProgram.GetID(), "projection"), 1, GL_FALSE, glm::value_ptr(projection));
        //glUniformMatrix4fv(glGetUniformLocation(planeProgram.GetID(), "lightSpaceMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceMatrix));

        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, depthMapTexture);
        glUniform1i(glGetUniformLocation(program.GetID(), "shadowMap"), 1);

        glDepthMask(GL_TRUE);  
        glDisable(GL_BLEND);
    }

    glutSwapBuffers();
}

bool initializeBuffers(char* argv[]) {
    // Load transparent texture
    std::vector<unsigned char> image;
    unsigned width, height;
    unsigned error = lodepng::decode(image, width, height, argv[1]);
    if (error) {
        std::cerr << "Texture load error " << error << ": " << lodepng_error_text(error) << std::endl;
        return false;
    }

    //cyAlphaDistribution::FixAlphaRGBA(
    //    cyAlphaDistribution::METHOD_ERROR_DIF,  
    //    image.data(),
    //    width,
    //    height,
    //    1  
    //);

    //glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    //glGenerateMipmap(GL_TEXTURE_2D);
    //cyAlphaDistribution::FixTextureAlpha(cyAlphaDistribution::METHOD_ERROR_DIF, windowTexture, 1); 
    // 

    // alpha distribution

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int idx = y * width + x;
            int i = idx * 4;
            float oldAlpha = image[i + 3] / 255.0f;
            float newAlpha = oldAlpha < 0.5f ? 0.0f : 1.0f;
            float error = oldAlpha - newAlpha;

            image[i + 3] = static_cast<unsigned char>(newAlpha * 255.0f);

            // Error diffusion
            auto applyError = [&](int nx, int ny, float factor) {
                if (nx >= 0 && nx < width && ny >= 0 && ny < height) {
                    int ni = (ny * width + nx) * 4 + 3;
                    float a = image[ni] / 255.0f + error * factor;
                    a = std::min(std::max(a, 0.0f), 1.0f);
                    image[ni] = static_cast<unsigned char>(a * 255.0f);
                }
                };

            applyError(x + 1, y, 7.0f / 16.0f);
            applyError(x - 1, y + 1, 3.0f / 16.0f);
            applyError(x, y + 1, 5.0f / 16.0f);
            applyError(x + 1, y + 1, 1.0f / 16.0f);
        }
    }

    //for (size_t i = 0; i < image.size(); i += 4) {
    //    unsigned char& alpha = image[i + 3];
    //    if (alpha < 255 && alpha > 0) {
    //        alpha = 160 + rand() % 121;
    //    }
    //}

    glGenTextures(1, &windowTexture);
    glBindTexture(GL_TEXTURE_2D, windowTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);


    // Plane (opaque)
    float planeVertices[] = {
        // positions         // texture coords  // normals
         2.01f, -0.501f,  2.01f,  2.0f, 0.0f,    0.0f, 1.0f, 0.0f,
        -2.01f, -0.501f,  2.01f,  0.0f, 0.0f,    0.0f, 1.0f, 0.0f,
        -2.01f, -0.501f, -2.01f,  0.0f, 2.0f,    0.0f, 1.0f, 0.0f,
         2.01f, -0.501f,  2.01f,  2.0f, 0.0f,    0.0f, 1.0f, 0.0f,
        -2.01f, -0.501f, -2.01f,  0.0f, 2.0f,    0.0f, 1.0f, 0.0f,
         2.01f, -0.501f, -2.01f,  2.0f, 2.0f,    0.0f, 1.0f, 0.0f
    };

    glGenVertexArrays(1, &planeVAO);
    glGenBuffers(1, &planeVBO);
    glBindVertexArray(planeVAO);
    glBindBuffer(GL_ARRAY_BUFFER, planeVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(planeVertices), planeVertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2); 
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(5 * sizeof(float)));

    float cubeVertices[] = {
        // Front 
        -0.5f,  0.5f,  0.5f,   0.0f, 0.0f,   0.0f, 0.0f, 1.0f,
        -0.5f, -0.5f,  0.5f,   0.0f, 1.0f,   0.0f, 0.0f, 1.0f,
         0.5f, -0.5f,  0.5f,   1.0f, 1.0f,   0.0f, 0.0f, 1.0f,
        -0.5f,  0.5f,  0.5f,   0.0f, 0.0f,   0.0f, 0.0f, 1.0f,
         0.5f, -0.5f,  0.5f,   1.0f, 1.0f,   0.0f, 0.0f, 1.0f,
         0.5f,  0.5f,  0.5f,   1.0f, 0.0f,   0.0f, 0.0f, 1.0f,

         // Back 
          0.5f,  0.5f, -0.5f,   0.0f, 0.0f,   0.0f, 0.0f, -1.0f,
          0.5f, -0.5f, -0.5f,   0.0f, 1.0f,   0.0f, 0.0f, -1.0f,
         -0.5f, -0.5f, -0.5f,   1.0f, 1.0f,   0.0f, 0.0f, -1.0f,
          0.5f,  0.5f, -0.5f,   0.0f, 0.0f,   0.0f, 0.0f, -1.0f,
         -0.5f, -0.5f, -0.5f,   1.0f, 1.0f,   0.0f, 0.0f, -1.0f,
         -0.5f,  0.5f, -0.5f,   1.0f, 0.0f,   0.0f, 0.0f, -1.0f,

         // Left 
         -0.5f,  0.5f, -0.5f,   0.0f, 0.0f,  -1.0f, 0.0f, 0.0f,
         -0.5f, -0.5f, -0.5f,   0.0f, 1.0f,  -1.0f, 0.0f, 0.0f,
         -0.5f, -0.5f,  0.5f,   1.0f, 1.0f,  -1.0f, 0.0f, 0.0f,
         -0.5f,  0.5f, -0.5f,   0.0f, 0.0f,  -1.0f, 0.0f, 0.0f,
         -0.5f, -0.5f,  0.5f,   1.0f, 1.0f,  -1.0f, 0.0f, 0.0f,
         -0.5f,  0.5f,  0.5f,   1.0f, 0.0f,  -1.0f, 0.0f, 0.0f,

         // Right
          0.5f,  0.5f,  0.5f,   0.0f, 0.0f,   1.0f, 0.0f, 0.0f,
          0.5f, -0.5f,  0.5f,   0.0f, 1.0f,   1.0f, 0.0f, 0.0f,
          0.5f, -0.5f, -0.5f,   1.0f, 1.0f,   1.0f, 0.0f, 0.0f,
          0.5f,  0.5f,  0.5f,   0.0f, 0.0f,   1.0f, 0.0f, 0.0f,
          0.5f, -0.5f, -0.5f,   1.0f, 1.0f,   1.0f, 0.0f, 0.0f,
          0.5f,  0.5f, -0.5f,   1.0f, 0.0f,   1.0f, 0.0f, 0.0f,

          // Bottom 
          -0.5f, -0.5f,  0.5f,   0.0f, 0.0f,   0.0f, -1.0f, 0.0f,
          -0.5f, -0.5f, -0.5f,   0.0f, 1.0f,   0.0f, -1.0f, 0.0f,
           0.5f, -0.5f, -0.5f,   1.0f, 1.0f,   0.0f, -1.0f, 0.0f,
          -0.5f, -0.5f,  0.5f,   0.0f, 0.0f,   0.0f, -1.0f, 0.0f,
           0.5f, -0.5f, -0.5f,   1.0f, 1.0f,   0.0f, -1.0f, 0.0f,
           0.5f, -0.5f,  0.5f,   1.0f, 0.0f,   0.0f, -1.0f, 0.0f,

           // Top 
           -0.5f,  0.5f, -0.5f,   0.0f, 0.0f,   0.0f, 1.0f, 0.0f,
           -0.5f,  0.5f,  0.5f,   0.0f, 1.0f,   0.0f, 1.0f, 0.0f,
            0.5f,  0.5f,  0.5f,   1.0f, 1.0f,   0.0f, 1.0f, 0.0f,
           -0.5f,  0.5f, -0.5f,   0.0f, 0.0f,   0.0f, 1.0f, 0.0f,
            0.5f,  0.5f,  0.5f,   1.0f, 1.0f,   0.0f, 1.0f, 0.0f,
            0.5f,  0.5f, -0.5f,   1.0f, 0.0f,   0.0f, 1.0f, 0.0f
    };


    glGenVertexArrays(1, &cubeVAO);
    glBindVertexArray(cubeVAO);
    glGenBuffers(1, &cubeVBO);
    glBindBuffer(GL_ARRAY_BUFFER, cubeVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(cubeVertices), cubeVertices, GL_STATIC_DRAW);
    // position
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);

    // texcoord
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));

    // normal
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(5 * sizeof(float)));


    // face centers
    cubeFaces = {
        {glm::vec3(0.0f, 0.0f,  0.5f),  0, 6}, // Front
        {glm::vec3(0.0f, 0.0f, -0.5f),  6, 6}, // Back
        {glm::vec3(-0.5f, 0.0f, 0.0f), 12, 6}, // Left
        {glm::vec3(0.5f, 0.0f, 0.0f), 18, 6}, // Right
        {glm::vec3(0.0f, -0.5f, 0.0f), 24, 6}, // Bottom
        {glm::vec3(0.0f,  0.5f, 0.0f), 30, 6}  // Top
    };

    glBindVertexArray(0);

    // Create depth map texture
    glGenTextures(1, &depthMapTexture);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0,
        GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColor[] = { 1.0, 1.0, 1.0, 1.0 };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    // Create color texture for shadow map
    glGenTextures(1, &colorMapTexture);
    glBindTexture(GL_TEXTURE_2D, colorMapTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    float borderColorColor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColorColor);

    // Create framebuffer
    glGenFramebuffers(1, &depthMapFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, depthMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapTexture, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, colorMapTexture, 0);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    glReadBuffer(GL_NONE);              
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "Framebuffer not complete!" << std::endl;
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);


    return true;
}


int main(int argc, char* argv[])
{
    if (argc < 2) {
        cerr << "Usage: " << argv[0] << " <path_to_png_file_with_alpha>" << endl;
        return 1;
    }

    lightPosition = glm::vec3(1.8f, 2.5f, 2.0f);

    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
    glutInitWindowSize(1024, 1024);
    glutCreateWindow("Transparent Blocks Demo");

    GLenum err = glewInit();
    if (err != GLEW_OK) {
        cerr << "Failed to initialize GLEW: " << glewGetErrorString(err) << endl;
        return 1;
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glDisable(GL_CULL_FACE);


    // glEnable(GL_ALPHA_TEST);
    // glAlphaFunc(GL_GREATER, 0.5f);

    if (!initializeBuffers(argv)) {
        return 1;
    }

    if (!program.BuildFiles("vertexShader.vert", "fragmentShader.frag")) {
        cerr << "Failed to build shader program" << endl;
        return 1;
    }

    if (!depthProgram.BuildFiles("vertexShaderShadows.vert", "fragmentShaderShadows.frag")) {
        cerr << "Failed to build shader shadow program" << endl;
        return 1;
    }

    glutReshapeFunc(changeViewPort);
    glutDisplayFunc(render);
    glutMouseFunc(mousePressed);
    glutMotionFunc(mouseMove);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(handleArrowKeys);

    glClearColor(0.2f, 0.2f, 0.2f, 1.0f);
    glutMainLoop();
    return 0;
}