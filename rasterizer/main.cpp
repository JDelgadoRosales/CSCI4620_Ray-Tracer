#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <compile_shader_program.h>
#include <iostream>

// Vertex shader: runs once per corner and places it on screen (divided by 2, so half size)
const char *vertexShaderSource = R"(#version 330 core

layout (location = 0) in vec3 aPos;

void main()
{
   gl_Position = vec4(aPos/2, 1.0);
}
)";

// Fragment shader: runs once per pixel and colors it teal
const char *fragmentShaderTealSource = R"(#version 330 core

out vec4 FragColor;

void main()
{
   FragColor = vec4(0.0f, 0.75f, 0.85f, 1.0f);
}
)";

// Resizes the drawing area with the window (not connected to the window yet)
void framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
    glViewport(0, 0, width, height);
}

int main()
{
    // Start GLFW, the library that makes the window
    if (!glfwInit())
    {
        std::cerr << "CRITICAL ERROR: Failed to initialize GLFW framework" << std::endl;
        return -1;
    }

    // Ask for OpenGL 4.1, the newest version macOS supports
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);

    // Open an 800 x 600 window
    GLFWwindow *window = glfwCreateWindow(800, 600, "CSCI 4620", NULL, NULL);

    if (!window)
    {
        std::cerr << "CRITICAL ERROR: Failed to create OS Window via GLFW" << std::endl;
        glfwTerminate();
        return -1;
    }

    // Make this window the one OpenGL draws into
    glfwMakeContextCurrent(window);

    // Load OpenGL's functions from the graphics driver
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "CRITICAL ERROR: GLAD failed to map system OpenGL driver pointers" << std::endl;
        return -1;
    }

    // Build the shader program from the two shaders above
    unsigned int shaderProgramTriangle = compileShaderProgram(vertexShaderSource, fragmentShaderTealSource);

    // The triangle's three corners (x, y, z)
    float triangleVertices[] = {
        -.9f, -.9f, 0.0f, // Vertex one
        .9f,  -.9f, 0.0f, // Vertex two
        .9f,  .9f,  0.0f,  // Vertex three
    };

    // Send the triangle to the GPU: the VBO holds the corners, the VAO says how to read them
    unsigned int VAO_Triangle, VBO_Triangle;
    glGenVertexArrays(1, &VAO_Triangle);
    glGenBuffers(1, &VBO_Triangle);
    glBindBuffer(GL_ARRAY_BUFFER, VBO_Triangle);
    glBufferData(GL_ARRAY_BUFFER, sizeof(triangleVertices), triangleVertices, GL_STATIC_DRAW);
    glBindVertexArray(VAO_Triangle);
    // Each corner is 3 floats, read into the shader's aPos (location 0)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void *)0);
    glEnableVertexAttribArray(0);
    

    // Render loop: runs every frame until the window is closed
    while (!glfwWindowShouldClose(window))
    {
        // Clear the screen to black
        glClearColor(0.f, 0.f, 0.f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // Draw the triangle with the shader program
        glUseProgram(shaderProgramTriangle);
        glBindVertexArray(VAO_Triangle);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        // Show the finished frame and check for input
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Free the GPU memory and close GLFW
    glDeleteVertexArrays(1, &VAO_Triangle);
    glDeleteBuffers(1, &VBO_Triangle);
    glDeleteProgram(shaderProgramTriangle);

    glfwTerminate();
    return 0;
}