#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <stdexcept>
#include <cmath>

#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// ------------------------------------------------------------
// Read a shader file from disk
// ------------------------------------------------------------
std::string readShaderFile(const std::string& path)
{
    std::ifstream file(path);

    if (!file.is_open())
        throw std::runtime_error("Could not open shader: " + path);

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

// ------------------------------------------------------------
// Compile one shader and print any compilation errors
// ------------------------------------------------------------
GLuint compileShader(GLenum type, const char* source)
{
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (success != GL_TRUE)
    {
        char infoLog[1024] = {};
        glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
        std::cerr << "Shader compilation failed:\n" << infoLog << '\n';
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

// ------------------------------------------------------------
// Create and link the shader program
// ------------------------------------------------------------
GLuint createShaderProgram(const char* vertexSource, const char* fragmentSource)
{
    GLuint vertexShader = compileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, fragmentSource);

    if (vertexShader == 0 || fragmentShader == 0)
    {
        if (vertexShader != 0)
            glDeleteShader(vertexShader);
        if (fragmentShader != 0)
            glDeleteShader(fragmentShader);
        return 0;
    }

    GLuint program = glCreateProgram();
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);

    if (success != GL_TRUE)
    {
        char infoLog[1024] = {};
        glGetProgramInfoLog(program, sizeof(infoLog), nullptr, infoLog);
        std::cerr << "Shader linking failed:\n" << infoLog << '\n';
        glDeleteProgram(program);
        program = 0;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    return program;
}

// ------------------------------------------------------------
// Update the OpenGL viewport when the window is resized
// ------------------------------------------------------------
void framebufferSizeCallback(GLFWwindow*, int width, int height)
{
    glViewport(0, 0, width, height);
}

// ------------------------------------------------------------
// Draw a cube using the shared VAO and the supplied transforms
// ------------------------------------------------------------
void drawCube(
    GLuint VAO,
    GLint modelLoc,
    GLint colorLoc,
    const glm::vec3& position,
    const glm::vec3& scale,
    const glm::vec3& color)
{
    glm::mat4 model(1.0f);
    model = glm::translate(model, position);
    model = glm::scale(model, scale);

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    glUniform3fv(colorLoc, 1, glm::value_ptr(color));

    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
}

// ------------------------------------------------------------
// Build a simple car from the same reusable cube mesh
// The car's length is along the X axis.
// ------------------------------------------------------------
void drawCar(
    GLuint VAO,
    GLint modelLoc,
    GLint colorLoc,
    const glm::vec3& position,
    const glm::vec3& carColor)
{
    // Main body
    drawCube(VAO, modelLoc, colorLoc,
        position + glm::vec3(0.0f, 0.35f, 0.0f),
        glm::vec3(2.0f, 0.5f, 1.0f),
        carColor);

    // Cabin
    drawCube(VAO, modelLoc, colorLoc,
        position + glm::vec3(0.0f, 0.85f, 0.0f),
        glm::vec3(1.0f, 0.6f, 0.85f),
        glm::vec3(0.55f, 0.80f, 0.95f));

    // Four wheels
    const glm::vec3 wheelScale(0.4f, 0.4f, 0.2f);
    const glm::vec3 wheelColor(0.06f, 0.06f, 0.07f);

    drawCube(VAO, modelLoc, colorLoc,
        position + glm::vec3(0.6f, 0.2f, 0.55f),
        wheelScale, wheelColor);

    drawCube(VAO, modelLoc, colorLoc,
        position + glm::vec3(0.6f, 0.2f, -0.55f),
        wheelScale, wheelColor);

    drawCube(VAO, modelLoc, colorLoc,
        position + glm::vec3(-0.6f, 0.2f, 0.55f),
        wheelScale, wheelColor);

    drawCube(VAO, modelLoc, colorLoc,
        position + glm::vec3(-0.6f, 0.2f, -0.55f),
        wheelScale, wheelColor);
}

int main()
{
    // 1. Initialize GLFW
    if (!glfwInit())
    {
        std::cerr << "GLFW initialization failed\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // 2. Create the window
    GLFWwindow* window = glfwCreateWindow(
        1280, 720, "Smart City Traffic Simulation", nullptr, nullptr);

    if (!window)
    {
        std::cerr << "Window creation failed\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

    // 3. Load OpenGL functions through GLAD
    if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(glfwGetProcAddress)))
    {
        std::cerr << "GLAD initialization failed\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    glViewport(0, 0, framebufferWidth, framebufferHeight);

    std::cout << "OpenGL version: "
        << reinterpret_cast<const char*>(glGetString(GL_VERSION)) << '\n';

    // 4. Define the 8 corners of a unit cube
    const float vertices[] = {
        // Front face corners
        -0.5f, -0.5f,  0.5f,
         0.5f, -0.5f,  0.5f,
         0.5f,  0.5f,  0.5f,
        -0.5f,  0.5f,  0.5f,

        // Back face corners
        -0.5f, -0.5f, -0.5f,
         0.5f, -0.5f, -0.5f,
         0.5f,  0.5f, -0.5f,
        -0.5f,  0.5f, -0.5f
    };

    // 5. Define the 36 indices (two triangles per cube face)
    const unsigned int indices[] = {
        // Front
        0, 1, 2,  2, 3, 0,
        // Right
        1, 5, 6,  6, 2, 1,
        // Back
        5, 4, 7,  7, 6, 5,
        // Left
        4, 0, 3,  3, 7, 4,
        // Top
        3, 2, 6,  6, 7, 3,
        // Bottom
        4, 5, 1,  1, 0, 4
    };

    // 6. Create and configure VAO, VBO and EBO
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLuint EBO = 0;

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    glBindVertexArray(0);

    // 7. Load and compile the two shader files
    GLuint shaderProgram = 0;

    try
    {
        const std::string vertexCode = readShaderFile("shaders/vertex.glsl");
        const std::string fragmentCode = readShaderFile("shaders/fragment.glsl");

        shaderProgram = createShaderProgram(
            vertexCode.c_str(), fragmentCode.c_str());
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
    }

    if (shaderProgram == 0)
    {
        std::cerr << "Could not create the shader program.\n";
        glDeleteBuffers(1, &VBO);
        glDeleteBuffers(1, &EBO);
        glDeleteVertexArrays(1, &VAO);
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    // 8. Enable depth testing so nearer objects hide farther objects
    glEnable(GL_DEPTH_TEST);

    // 9. Get the locations of shader uniforms
    const GLint modelLoc = glGetUniformLocation(shaderProgram, "model");
    const GLint viewLoc = glGetUniformLocation(shaderProgram, "view");
    const GLint projectionLoc = glGetUniformLocation(shaderProgram, "projection");
    const GLint colorLoc = glGetUniformLocation(shaderProgram, "objectColor");

    std::cout << "\n--- Uniform locations ---\n"
        << "modelLoc: " << modelLoc << '\n'
        << "viewLoc: " << viewLoc << '\n'
        << "projectionLoc: " << projectionLoc << '\n'
        << "colorLoc: " << colorLoc << "\n\n";

    if (modelLoc < 0 || viewLoc < 0 || projectionLoc < 0 || colorLoc < 0)
    {
        std::cerr << "At least one shader uniform was not found. "
            "Check the GLSL files.\n";
    }

    // 10. Set up the camera
    const glm::vec3 cameraPos(15.0f, 14.0f, 18.0f);
    const glm::vec3 cameraTarget(0.0f, 0.0f, 0.0f);
    const glm::vec3 cameraUp(0.0f, 1.0f, 0.0f);

    const glm::mat4 view = glm::lookAt(cameraPos, cameraTarget, cameraUp);

    // 11. Main rendering loop
    while (!glfwWindowShouldClose(window))
    {
        glClearColor(0.08f, 0.12f, 0.17f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(shaderProgram);

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);

        if (height == 0)
        {
            glfwPollEvents();
            continue;
        }

        const glm::mat4 projection = glm::perspective(
            glm::radians(45.0f),
            static_cast<float>(width) / static_cast<float>(height),
            0.1f,
            100.0f);

        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

        // ----------------------------------------------------
        // CITY GROUND AND ROADS
        // ----------------------------------------------------

        // Green ground
        drawCube(VAO, modelLoc, colorLoc,
            glm::vec3(0.0f, -0.65f, 0.0f),
            glm::vec3(24.0f, 0.3f, 24.0f),
            glm::vec3(0.25f, 0.48f, 0.27f));

        // Horizontal road
        drawCube(VAO, modelLoc, colorLoc,
            glm::vec3(0.0f, -0.42f, 0.0f),
            glm::vec3(22.0f, 0.12f, 2.5f),
            glm::vec3(0.18f, 0.19f, 0.21f));

        // Vertical road
        drawCube(VAO, modelLoc, colorLoc,
            glm::vec3(0.0f, -0.42f, 0.0f),
            glm::vec3(2.5f, 0.12f, 22.0f),
            glm::vec3(0.18f, 0.19f, 0.21f));



        // ----------------------------------------------------
        // ROAD LANE MARKINGS
        // ----------------------------------------------------

        const glm::vec3 laneColor(1.0f, 0.85f, 0.1f);

        // Horizontal road markings
        for (int x = -9; x <= 9; x += 3)
        {
            if (x == 0) continue;

            drawCube(
                VAO, modelLoc, colorLoc,
                glm::vec3(static_cast<float>(x), -0.345f, 0.0f),
                glm::vec3(1.0f, 0.025f, 0.08f),
                laneColor
            );
        }

        // Vertical road markings
        for (int z = -9; z <= 9; z += 3)
        {
            if (z == 0) continue;

            drawCube(
                VAO, modelLoc, colorLoc,
                glm::vec3(0.0f, -0.345f, static_cast<float>(z)),
                glm::vec3(0.08f, 0.025f, 1.0f),
                laneColor
            );
        }


        // ----------------------------------------------------
        // FOUR BUILDINGS
        // ----------------------------------------------------

        drawCube(VAO, modelLoc, colorLoc,
            glm::vec3(-5.0f, 1.1f, -5.0f),
            glm::vec3(3.0f, 3.0f, 3.0f),
            glm::vec3(0.85f, 0.48f, 0.30f));

        drawCube(VAO, modelLoc, colorLoc,
            glm::vec3(5.0f, 1.1f, -5.0f),
            glm::vec3(3.0f, 3.0f, 3.0f),
            glm::vec3(0.35f, 0.55f, 0.85f));

        drawCube(VAO, modelLoc, colorLoc,
            glm::vec3(-5.0f, 1.1f, 5.0f),
            glm::vec3(3.0f, 3.0f, 3.0f),
            glm::vec3(0.75f, 0.72f, 0.38f));

        drawCube(VAO, modelLoc, colorLoc,
            glm::vec3(5.0f, 1.1f, 5.0f),
            glm::vec3(3.0f, 3.0f, 3.0f),
            glm::vec3(0.55f, 0.38f, 0.75f));

        // ----------------------------------------------------
        // ----------------------------------------------------
        // TIME-BASED VEHICLE ANIMATION
        // ----------------------------------------------------

        const float currentTime = static_cast<float>(glfwGetTime());

        const float speed = 2.0f;
        const float roadStart = -9.0f;
        const float roadLength = 18.0f;

        // Positive modulo keeps both cars inside [-9, 9),
        // including after the blue car moves past the negative boundary.
        const auto wrapPosition = [roadStart, roadLength](float x)
            {
                return std::fmod(
                    std::fmod(x - roadStart, roadLength) + roadLength,
                    roadLength
                ) + roadStart;
            };

        const float redX = wrapPosition(-6.0f + speed * currentTime);
        const float blueX = wrapPosition(3.0f - speed * currentTime);

        // ----------------------------------------------------
        // TWO MOVING CARS ON THE HORIZONTAL ROAD
        // ----------------------------------------------------

        // Lower the cars so their wheels sit on the road surface.
        drawCar(
            VAO, modelLoc, colorLoc,
            glm::vec3(redX, -0.55f, -0.7f),
            glm::vec3(0.9f, 0.1f, 0.1f)
        );

        drawCar(
            VAO, modelLoc, colorLoc,
            glm::vec3(blueX, -0.55f, 0.7f),
            glm::vec3(0.1f, 0.2f, 0.9f)
        );


        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 12. Release OpenGL resources
    glDeleteProgram(shaderProgram);
    glDeleteBuffers(1, &VBO);
    glDeleteBuffers(1, &EBO);
    glDeleteVertexArrays(1, &VAO);

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
