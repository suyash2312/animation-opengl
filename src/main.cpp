#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <cstddef>
#include <vector>

#include "VehicleModel.h"

#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

// Shared shader uniform location used by the cube renderer.
GLint normalMatrixLoc = -1;

// Shadow-caster transforms collected during the visible scene pass.
// The depth map is refreshed at the end of each frame and consumed next frame.
std::vector<glm::mat4> shadowCubeModels;
bool collectShadowCasters = true;

// Camera controls: mouse wheel zoom, left-drag rotate, right-drag pan.
float cameraDistance = 33.7f;
float cameraYaw = 0.713f;
float cameraPitch = 0.397f;
glm::vec3 cameraTarget(0.0f);
bool cameraRotating = false;
bool cameraPanning = false;
double lastMouseX = 0.0;
double lastMouseY = 0.0;

void scrollCallback(GLFWwindow*, double, double yOffset)
{
    cameraDistance = std::clamp(
        cameraDistance - static_cast<float>(yOffset) * 1.8f,
        12.0f, 55.0f);
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int)
{
    if (button == GLFW_MOUSE_BUTTON_LEFT)
        cameraRotating = (action == GLFW_PRESS);
    if (button == GLFW_MOUSE_BUTTON_RIGHT)
        cameraPanning = (action == GLFW_PRESS);
    if (action == GLFW_PRESS)
        glfwGetCursorPos(window, &lastMouseX, &lastMouseY);
}

void cursorPositionCallback(GLFWwindow*, double x, double y)
{
    const double dx = x - lastMouseX;
    const double dy = y - lastMouseY;
    lastMouseX = x;
    lastMouseY = y;

    if (cameraRotating)
    {
        cameraYaw -= static_cast<float>(dx) * 0.005f;
        cameraPitch = std::clamp(
            cameraPitch + static_cast<float>(dy) * 0.005f, 0.12f, 1.20f);
    }
    else if (cameraPanning)
    {
        const float panSpeed = cameraDistance * 0.0015f;
        const glm::vec3 horizontalRight(std::cos(cameraYaw), 0.0f,
            -std::sin(cameraYaw));
        const glm::vec3 horizontalForward(-std::sin(cameraYaw), 0.0f,
            -std::cos(cameraYaw));
        cameraTarget += horizontalRight * static_cast<float>(-dx) * panSpeed;
        cameraTarget += horizontalForward * static_cast<float>(dy) * panSpeed;
    }
}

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
        if (vertexShader != 0) glDeleteShader(vertexShader);
        if (fragmentShader != 0) glDeleteShader(fragmentShader);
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
    const glm::vec3& color,
    float rotationY = 0.0f)
{
    glm::mat4 model(1.0f);

    model = glm::translate(model, position);
    model = glm::rotate(model, rotationY, glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::scale(model, scale);

    if (collectShadowCasters)
        shadowCubeModels.push_back(model);

    // Calculate the normal matrix
    glm::mat3 normalMatrix =
        glm::transpose(glm::inverse(glm::mat3(model)));

    // Send matrices and color to the shader
    glUniformMatrix4fv(
        modelLoc, 1, GL_FALSE, glm::value_ptr(model));

    glUniformMatrix3fv(
        normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normalMatrix));

    glUniform3fv(colorLoc, 1, glm::value_ptr(color));

    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
}


// ------------------------------------------------------------
// Draw a traffic signal beside the intersection.
// signalState: 0 = RED, 1 = YELLOW, 2 = GREEN
// ------------------------------------------------------------
void drawTrafficLight(
    GLuint VAO, GLint modelLoc, GLint colorLoc, int signalState,
    const glm::vec3& basePosition, float rotationY)
{
    const glm::vec3 poleColor(0.22f, 0.23f, 0.25f);
    const glm::vec3 housingColor(0.08f, 0.08f, 0.09f);
    const glm::vec3 redOn(1.0f, 0.02f, 0.02f);
    const glm::vec3 yellowOn(1.0f, 0.65f, 0.0f);
    const glm::vec3 greenOn(0.02f, 0.9f, 0.08f);
    const glm::vec3 lightOff(0.16f, 0.16f, 0.16f);

    const glm::mat4 rotation =
        glm::rotate(glm::mat4(1.0f), rotationY, glm::vec3(0.0f, 1.0f, 0.0f));

    auto signalPart = [&](const glm::vec3& localPosition,
        const glm::vec3& scale, const glm::vec3& color)
        {
            const glm::vec3 rotatedOffset =
                glm::vec3(rotation * glm::vec4(localPosition, 1.0f));
            drawCube(VAO, modelLoc, colorLoc, basePosition + rotatedOffset,
                scale, color, rotationY);
        };

    signalPart({ 0.0f, 0.55f, 0.0f }, { 0.12f, 1.9f, 0.12f }, poleColor);
    signalPart({ 0.0f, 1.65f, 0.0f }, { 0.42f, 1.05f, 0.32f }, housingColor);

    for (float faceZ : {0.18f, -0.18f})
    {
        signalPart({ 0.0f, 1.98f, faceZ }, { 0.25f, 0.25f, 0.08f },
            signalState == 0 ? redOn : lightOff);
        signalPart({ 0.0f, 1.65f, faceZ }, { 0.25f, 0.25f, 0.08f },
            signalState == 1 ? yellowOn : lightOff);
        signalPart({ 0.0f, 1.32f, faceZ }, { 0.25f, 0.25f, 0.08f },
            signalState == 2 ? greenOn : lightOff);
    }
}

void drawPedestrian(
    GLuint VAO, GLint modelLoc, GLint colorLoc,
    const glm::vec3& groundPosition,
    const glm::vec3& clothingColor,
    float rotationY,
    float walkCycle)
{
    const glm::mat4 rotation =
        glm::rotate(glm::mat4(1.0f), rotationY, glm::vec3(0.0f, 1.0f, 0.0f));

    auto part = [&](const glm::vec3& localPosition,
        const glm::vec3& scale, const glm::vec3& color)
        {
            const glm::vec3 offset =
                glm::vec3(rotation * glm::vec4(localPosition, 1.0f));
            drawCube(VAO, modelLoc, colorLoc, groundPosition + offset,
                scale, color, rotationY);
        };

    const glm::vec3 skinColor(0.82f, 0.62f, 0.45f);
    const glm::vec3 trouserColor(0.12f, 0.16f, 0.25f);
    const float stride = 0.10f * std::sin(walkCycle);
    const float armSwing = 0.08f * std::sin(walkCycle + 3.14159265f);
    part({ 0.0f, 0.48f, 0.0f }, { 0.28f, 0.48f, 0.20f }, clothingColor);
    part({ 0.0f, 0.86f, 0.0f }, { 0.22f, 0.22f, 0.22f }, skinColor);
    part({ -0.09f, 0.16f, stride }, { 0.09f, 0.30f, 0.11f }, trouserColor);
    part({ 0.09f, 0.16f, -stride }, { 0.09f, 0.30f, 0.11f }, trouserColor);
    part({ -0.19f, 0.51f, armSwing }, { 0.09f, 0.34f, 0.11f }, clothingColor);
    part({ 0.19f, 0.51f, -armSwing }, { 0.09f, 0.34f, 0.11f }, clothingColor);
}

void drawPedestrianSignal(
    GLuint VAO, GLint modelLoc, GLint colorLoc,
    bool walk, const glm::vec3& basePosition)
{
    const glm::vec3 poleColor(0.22f, 0.23f, 0.25f);
    const glm::vec3 housingColor(0.07f, 0.07f, 0.08f);
    const glm::vec3 redColor(1.0f, 0.03f, 0.03f);
    const glm::vec3 greenColor(0.03f, 0.95f, 0.12f);
    const glm::vec3 offColor(0.13f, 0.13f, 0.13f);

    drawCube(VAO, modelLoc, colorLoc,
        basePosition + glm::vec3(0.0f, 0.55f, 0.0f),
        { 0.10f, 1.5f, 0.10f }, poleColor);
    drawCube(VAO, modelLoc, colorLoc,
        basePosition + glm::vec3(0.0f, 1.45f, 0.0f),
        { 0.38f, 0.65f, 0.28f }, housingColor);
    drawCube(VAO, modelLoc, colorLoc,
        basePosition + glm::vec3(0.0f, 1.60f, 0.16f),
        { 0.22f, 0.20f, 0.06f }, walk ? offColor : redColor);
    drawCube(VAO, modelLoc, colorLoc,
        basePosition + glm::vec3(0.0f, 1.30f, 0.16f),
        { 0.22f, 0.20f, 0.06f }, walk ? greenColor : offColor);
}

struct TrafficVehicle
{
    float position;
    VehicleModel* model;
    glm::vec3 tint;
    float waitingTime = 0.0f; // Accumulated time stopped by a signal or queue.
};

// A vehicle in this list is physically following a semicircular U-turn.
// axis == 0: turn at the east/west road ends (X-Z plane).
// axis == 1: turn at the north/south road ends (Z-X plane).
struct TurningVehicle
{
    TrafficVehicle vehicle;
    int axis;
    float center;
    float angle;
    float startAngle;
    int targetLane; // 0 east, 1 west, 2 north, 3 south
};

void updateQueue(
    std::vector<TrafficVehicle>& vehicles,
    std::vector<TurningVehicle>& turningVehicles,
    int axis,
    int targetLane,
    float direction,
    bool green,
    float stopLine,
    float deltaTime,
    float speed,
    float minimumGap,
    float roadLimit,
    float turnRadius)
{
    for (std::size_t i = 0; i < vehicles.size(); ++i)
    {
        const float currentPosition = vehicles[i].position;
        float desiredPosition = currentPosition + direction * speed * deltaTime;

        const bool hasNotCrossedStopLine = direction > 0.0f
            ? currentPosition <= stopLine
            : currentPosition >= stopLine;

        if (!green && hasNotCrossedStopLine)
        {
            if (direction > 0.0f)
                desiredPosition = std::min(desiredPosition, stopLine);
            else
                desiredPosition = std::max(desiredPosition, stopLine);
        }

        if (i > 0)
        {
            const float carAhead = vehicles[i - 1].position;
            if (direction > 0.0f)
                desiredPosition = std::min(desiredPosition, carAhead - minimumGap);
            else
                desiredPosition = std::max(desiredPosition, carAhead + minimumGap);
        }

        const float intendedMovement = speed * deltaTime;
        const float actualMovement = std::abs(desiredPosition - currentPosition);

        if (actualMovement + 0.0001f < intendedMovement)
            vehicles[i].waitingTime += deltaTime;

        vehicles[i].position = desiredPosition;
    }

    // Start the U-turn before the road edge. The semicircle fits between
    // the two lane centerlines and stays within the existing road boundary.
    const float turnStart = direction > 0.0f
        ? roadLimit - turnRadius
        : -roadLimit + turnRadius;

    while (!vehicles.empty())
    {
        const bool reachedTurn = direction > 0.0f
            ? vehicles.front().position >= turnStart
            : vehicles.front().position <= turnStart;

        if (!reachedTurn)
            break;

        TrafficVehicle vehicle = vehicles.front();
        vehicles.erase(vehicles.begin());

        const float startAngle = axis == 0
            ? (direction > 0.0f ? -1.57079632679f : 1.57079632679f)
            : (direction > 0.0f ? 0.0f : 3.14159265359f);

        turningVehicles.push_back({
            vehicle,
            axis,
            turnStart,
            startAngle,
            startAngle,
            targetLane
            });
    }
}

void updateTurningVehicles(
    std::vector<TurningVehicle>& turningVehicles,
    std::vector<TrafficVehicle>& eastboundVehicles,
    std::vector<TrafficVehicle>& westboundVehicles,
    std::vector<TrafficVehicle>& northboundVehicles,
    std::vector<TrafficVehicle>& southboundVehicles,
    float deltaTime,
    float speed,
    float turnRadius,
    float minimumGap,
    int& completedVehicles,
    float& totalCompletedWaitTime)
{
    std::vector<TrafficVehicle>* lanes[] = {
        &eastboundVehicles,
        &westboundVehicles,
        &northboundVehicles,
        &southboundVehicles
    };

    for (std::size_t i = 0; i < turningVehicles.size();)
    {
        TurningVehicle& turning = turningVehicles[i];
        const float endAngle = turning.startAngle + 3.14159265359f;
        turning.angle = std::min(
            turning.angle + (speed / turnRadius) * deltaTime,
            endAngle);

        if (turning.angle < endAngle - 0.0001f)
        {
            ++i;
            continue;
        }

        std::vector<TrafficVehicle>& target = *lanes[turning.targetLane];
        const float targetDirection =
            (turning.targetLane == 0 || turning.targetLane == 2) ? 1.0f : -1.0f;
        const float exitPosition = turning.center;

        bool enoughSpace = target.empty();
        if (!target.empty())
        {
            const float lastPosition = target.back().position;
            enoughSpace = targetDirection > 0.0f
                ? (lastPosition - exitPosition >= minimumGap)
                : (exitPosition - lastPosition >= minimumGap);
        }

        // Wait at the end of the turn until the opposing lane has room.
        if (!enoughSpace)
        {
            ++i;
            continue;
        }

        TrafficVehicle vehicle = turning.vehicle;
        vehicle.position = exitPosition;

        // Count a completed intersection traversal and retain its accumulated delay.
        ++completedVehicles;
        totalCompletedWaitTime += vehicle.waitingTime;
        vehicle.waitingTime = 0.0f;

        target.push_back(vehicle);
        turningVehicles.erase(turningVehicles.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

bool axisIntersectionIsClear(
    const std::vector<TrafficVehicle>& positiveDirectionVehicles,
    const std::vector<TrafficVehicle>& negativeDirectionVehicles,
    float conflictHalfLength)
{
    auto queueIsClear = [&](const std::vector<TrafficVehicle>& vehicles)
        {
            for (const TrafficVehicle& vehicle : vehicles)
            {
                if (std::abs(vehicle.position) <= conflictHalfLength)
                    return false;
            }

            return true;
        };

    return queueIsClear(positiveDirectionVehicles) &&
        queueIsClear(negativeDirectionVehicles);
}

int countWaitingCars(
    const std::vector<TrafficVehicle>& vehicles,
    float direction,
    float stopLine,
    float detectionDistance)
{
    int count = 0;

    for (const TrafficVehicle& vehicle : vehicles)
    {
        const float position = vehicle.position;

        const bool inApproachZone = direction > 0.0f
            ? (position <= stopLine &&
                position >= stopLine - detectionDistance)
            : (position >= stopLine &&
                position <= stopLine + detectionDistance);

        if (inApproachZone)
            ++count;
    }

    return count;
}

int main()
{
    if (!glfwInit())
    {
        std::cerr << "GLFW initialization failed\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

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
    glfwSetScrollCallback(window, scrollCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetCursorPosCallback(window, cursorPositionCallback);

    if (!gladLoadGL(reinterpret_cast<GLADloadfunc>(glfwGetProcAddress)))
    {
        std::cerr << "GLAD initialization failed\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    int framebufferWidth = 0, framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    glViewport(0, 0, framebufferWidth, framebufferHeight);

    std::cout << "OpenGL version: "
        << reinterpret_cast<const char*>(glGetString(GL_VERSION)) << '\n';


    // Each vertex contains:
    // Position (3 floats) + Normal (3 floats) + UV (2 floats)
    const float vertices[] = {
        // FRONT FACE (+Z)
        -0.5f,-0.5f, 0.5f,  0,0,1,  0,0,
         0.5f,-0.5f, 0.5f,  0,0,1,  1,0,
         0.5f, 0.5f, 0.5f,  0,0,1,  1,1,
        -0.5f, 0.5f, 0.5f,  0,0,1,  0,1,

        // BACK FACE (-Z)
         0.5f,-0.5f,-0.5f,  0,0,-1,  0,0,
        -0.5f,-0.5f,-0.5f,  0,0,-1,  1,0,
        -0.5f, 0.5f,-0.5f,  0,0,-1,  1,1,
         0.5f, 0.5f,-0.5f,  0,0,-1,  0,1,

         // RIGHT FACE (+X)
          0.5f,-0.5f, 0.5f,  1,0,0,  0,0,
          0.5f,-0.5f,-0.5f,  1,0,0,  1,0,
          0.5f, 0.5f,-0.5f,  1,0,0,  1,1,
          0.5f, 0.5f, 0.5f,  1,0,0,  0,1,

          // LEFT FACE (-X)
          -0.5f,-0.5f,-0.5f, -1,0,0,  0,0,
          -0.5f,-0.5f, 0.5f, -1,0,0,  1,0,
          -0.5f, 0.5f, 0.5f, -1,0,0,  1,1,
          -0.5f, 0.5f,-0.5f, -1,0,0,  0,1,

          // TOP FACE (+Y)
          -0.5f, 0.5f, 0.5f,  0,1,0,  0,0,
           0.5f, 0.5f, 0.5f,  0,1,0,  1,0,
           0.5f, 0.5f,-0.5f,  0,1,0,  1,1,
          -0.5f, 0.5f,-0.5f,  0,1,0,  0,1,

          // BOTTOM FACE (-Y)
          -0.5f,-0.5f,-0.5f,  0,-1,0,  0,0,
           0.5f,-0.5f,-0.5f,  0,-1,0,  1,0,
           0.5f,-0.5f, 0.5f,  0,-1,0,  1,1,
          -0.5f,-0.5f, 0.5f,  0,-1,0,  0,1
    };

    // Every face has four independent vertices.
    // Two triangles per face.
    const unsigned int indices[] = {
         0, 1, 2,  2, 3, 0,
         4, 5, 6,  6, 7, 4,
         8, 9,10, 10,11, 8,
        12,13,14, 14,15,12,
        16,17,18, 18,19,16,
        20,21,22, 22,23,20
    };


    GLuint VAO = 0, VBO = 0, EBO = 0;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);

    const GLsizei stride = 8 * sizeof(float);

    // Attribute 0: Position
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        stride, (void*)0
    );
    glEnableVertexAttribArray(0);

    // Attribute 1: Normal
    glVertexAttribPointer(
        1, 3, GL_FLOAT, GL_FALSE,
        stride, (void*)(3 * sizeof(float))
    );
    glEnableVertexAttribArray(1);

    // Attribute 2: Texture coordinates
    glVertexAttribPointer(
        2, 2, GL_FLOAT, GL_FALSE,
        stride, (void*)(6 * sizeof(float))
    );
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);

    GLuint shaderProgram = 0;
    try
    {
        const std::string vertexCode = readShaderFile("shaders/vertex.glsl");
        const std::string fragmentCode = readShaderFile("shaders/fragment.glsl");
        shaderProgram = createShaderProgram(vertexCode.c_str(), fragmentCode.c_str());
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
    }

    if (!shaderProgram)
    {
        glDeleteBuffers(1, &VBO);
        glDeleteBuffers(1, &EBO);
        glDeleteVertexArrays(1, &VAO);
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

    // Directional shadow map (OpenGL 3.3 compatible).
    constexpr GLsizei shadowResolution = 2048;
    GLuint shadowFramebuffer = 0;
    GLuint shadowDepthTexture = 0;
    glGenFramebuffers(1, &shadowFramebuffer);
    glGenTextures(1, &shadowDepthTexture);
    glBindTexture(GL_TEXTURE_2D, shadowDepthTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24,
        shadowResolution, shadowResolution, 0,
        GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float shadowBorder[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, shadowBorder);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
        GL_TEXTURE_2D, shadowDepthTexture, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const bool shadowFramebufferComplete =
        glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // One point-shadow cubemap for each of the four streetlights.
    constexpr GLsizei pointShadowResolution = 1024;
    constexpr float pointShadowNearPlane = 0.1f;
    constexpr float pointShadowFarPlane = 40.0f;
    constexpr int pointShadowLightCount = 4;

    GLuint pointShadowFramebuffer = 0;
    GLuint pointShadowCubemaps[pointShadowLightCount] = {};
    glGenFramebuffers(1, &pointShadowFramebuffer);
    glGenTextures(pointShadowLightCount, pointShadowCubemaps);

    for (int light = 0; light < pointShadowLightCount; ++light)
    {
        glBindTexture(GL_TEXTURE_CUBE_MAP, pointShadowCubemaps[light]);
        for (unsigned int face = 0; face < 6; ++face)
        {
            glTexImage2D(
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0,
                GL_DEPTH_COMPONENT24,
                pointShadowResolution, pointShadowResolution, 0,
                GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        }
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, pointShadowFramebuffer);
    glFramebufferTexture2D(
        GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
        GL_TEXTURE_CUBE_MAP_POSITIVE_X, pointShadowCubemaps[0], 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const bool pointShadowFramebufferComplete =
        glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    GLuint shadowShaderProgram = 0;
    try
    {
        const std::string shadowVertex = readShaderFile("shaders/shadow_vertex.glsl");
        const std::string shadowFragment = readShaderFile("shaders/shadow_fragment.glsl");
        shadowShaderProgram = createShaderProgram(
            shadowVertex.c_str(), shadowFragment.c_str());
    }
    catch (const std::exception& error)
    {
        std::cerr << "Shadow shader unavailable: " << error.what() << '\n';
    }

    GLuint pointShadowShaderProgram = 0;
    try
    {
        const std::string pointShadowVertex =
            readShaderFile("shaders/point_shadow_vertex.glsl");
        const std::string pointShadowFragment =
            readShaderFile("shaders/point_shadow_fragment.glsl");
        pointShadowShaderProgram = createShaderProgram(
            pointShadowVertex.c_str(), pointShadowFragment.c_str());
    }
    catch (const std::exception& error)
    {
        std::cerr << "Point-light shadow shader unavailable: "
            << error.what() << '\n';
    }

    const glm::vec3 shadowLightDirection =
        glm::normalize(glm::vec3(-0.5f, 1.0f, 0.7f));
    const glm::mat4 lightView = glm::lookAt(
        shadowLightDirection * 38.0f, glm::vec3(0.0f),
        glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::mat4 lightProjection = glm::ortho(
        -23.0f, 23.0f, -23.0f, 23.0f, 1.0f, 85.0f);
    const glm::mat4 lightSpaceMatrix = lightProjection * lightView;

    if (!shadowFramebufferComplete || !shadowShaderProgram)
        std::cerr << "Warning: shadow mapping disabled (FBO/shader initialization failed).\\n";

    const GLint modelLoc = glGetUniformLocation(shaderProgram, "model");
    const GLint viewLoc = glGetUniformLocation(shaderProgram, "view");
    const GLint projectionLoc = glGetUniformLocation(shaderProgram, "projection");
    const GLint colorLoc = glGetUniformLocation(shaderProgram, "objectColor");
    normalMatrixLoc = glGetUniformLocation(shaderProgram, "normalMatrix");
    const GLint viewPositionLoc = glGetUniformLocation(shaderProgram, "viewPosition");
    const GLint nightModeLoc = glGetUniformLocation(shaderProgram, "nightMode");

    GLint streetLightPositionLoc[4] = {
        glGetUniformLocation(shaderProgram, "streetLightPositions[0]"),
        glGetUniformLocation(shaderProgram, "streetLightPositions[1]"),
        glGetUniformLocation(shaderProgram, "streetLightPositions[2]"),
        glGetUniformLocation(shaderProgram, "streetLightPositions[3]")
    };

    const GLint lightSpaceMatrixLoc =
        glGetUniformLocation(shaderProgram, "lightSpaceMatrix");
    const GLint shadowMapLoc =
        glGetUniformLocation(shaderProgram, "shadowMap");
    const GLint shadowsEnabledLoc =
        glGetUniformLocation(shaderProgram, "shadowsEnabled");
    const GLint pointShadowMapLocs[4] = {
        glGetUniformLocation(shaderProgram, "pointShadowMap0"),
        glGetUniformLocation(shaderProgram, "pointShadowMap1"),
        glGetUniformLocation(shaderProgram, "pointShadowMap2"),
        glGetUniformLocation(shaderProgram, "pointShadowMap3")
    };
    const GLint pointShadowLightPositionsLoc =
        glGetUniformLocation(shaderProgram, "pointShadowLightPositions[0]");
    const GLint pointShadowFarPlaneLoc =
        glGetUniformLocation(shaderProgram, "pointShadowFarPlane");
    const GLint pointShadowsEnabledLoc =
        glGetUniformLocation(shaderProgram, "pointShadowsEnabled");

    if (modelLoc < 0 || viewLoc < 0 || projectionLoc < 0 ||
        colorLoc < 0 || normalMatrixLoc < 0 || viewPositionLoc < 0 ||
        nightModeLoc < 0)
    {
        std::cerr << "At least one shader uniform was not found. Check GLSL files.\n";
    }

    const glm::vec3 cameraUp(0.0f, 1.0f, 0.0f);
    cameraYaw = std::atan2(19.0f, 22.0f);
    cameraPitch = std::asin(17.0f / glm::length(glm::vec3(19.0f, 17.0f, 22.0f)));
    cameraDistance = glm::length(glm::vec3(19.0f, 17.0f, 22.0f));

    // Load the imported sedan after a valid OpenGL context and GLAD are ready.
    VehicleModel sedan;
    VehicleModel suv;
    VehicleModel taxi;
    VehicleModel ambulance;
    const std::string modelDirectory =
        "assets/models/cars/Models/GLB format/";

    if (!sedan.load(modelDirectory + "sedan.glb"))
    {
        std::cerr << "Failed to load sedan\n";
        return -1;
    }

    if (!suv.load(modelDirectory + "suv.glb"))
    {
        std::cerr << "Failed to load SUV\n";
        return -1;
    }

    if (!taxi.load(modelDirectory + "taxi.glb"))
    {
        std::cerr << "Failed to load taxi\n";
        return -1;
    }

    if (!ambulance.load(modelDirectory + "ambulance.glb"))
    {
        std::cerr << "Failed to load ambulance\n";
        return -1;
    }

    // Each vehicle keeps its model pointer and tint through lane changes and U-turns.
    std::vector<TrafficVehicle> eastboundVehicles = {
        { -6.5f,  &sedan,{ 1.0f, 1.0f, 1.0f } },
        { -9.5f,  &suv,{ 1.0f, 1.0f, 1.0f } },
        { -12.5f, &taxi,{ 1.0f, 1.0f, 1.0f } }
    };

    std::vector<TrafficVehicle> westboundVehicles = {
        { 6.5f,  &ambulance,{ 1.0f, 1.0f, 1.0f } },
        { 9.5f,  &sedan,{ 1.0f, 1.0f, 1.0f } },
        { 12.5f, &suv,{ 1.0f, 1.0f, 1.0f } }
    };

    std::vector<TrafficVehicle> northboundVehicles = {
        { -6.5f,  &taxi,{ 1.0f, 1.0f, 1.0f } },
        { -9.5f,  &ambulance,{ 1.0f, 1.0f, 1.0f } },
        { -12.5f, &sedan,{ 1.0f, 1.0f, 1.0f } }
    };

    std::vector<TrafficVehicle> southboundVehicles = {
        { 6.5f,  &suv,{ 1.0f, 1.0f, 1.0f } },
        { 9.5f,  &taxi,{ 1.0f, 1.0f, 1.0f } },
        { 12.5f, &ambulance,{ 1.0f, 1.0f, 1.0f } }
    };
    std::vector<TurningVehicle> turningVehicles;

    float previousFrameTime = static_cast<float>(glfwGetTime());

    constexpr float minimumGreenDuration = 5.0f;
    constexpr float maximumGreenDuration = 14.0f;
    constexpr float baseGreenDuration = 5.0f;
    constexpr float secondsPerWaitingVehicle = 1.5f;
    constexpr float detectionDistance = 8.0f;
    constexpr float yellowDuration = 2.0f;
    constexpr float allRedDuration = 1.0f;
    constexpr float pedestrianWalkDuration = 6.0f;
    constexpr float pedestrianClearanceDuration = 2.0f;

    int phase = 0;
    float phaseElapsed = 0.0f;
    float activeGreenDuration = minimumGreenDuration;
    float pedestrianProgress = 0.0f;

    // Live simulation analytics.
    int completedVehicles = 0;
    float totalCompletedWaitTime = 0.0f;
    float totalObservedQueueDelay = 0.0f;
    float titleRefreshElapsed = 0.0f;

    float vehicleSpeed = 2.6f;
    int trafficDensity = 1; // 1..5: baseline to rush-hour traffic.
    bool densityControlEnabled = false; // Keep the original traffic count until the user selects a level.
    float spawnElapsed = 0.0f;
    bool densityKeyWasDown[5] = {};
    constexpr float roadLimit = 13.5f;
    constexpr float turnRadius = 0.7f;
    constexpr float minimumGap = 2.8f;
    constexpr float eastStopLine = -6.25f;
    constexpr float westStopLine = 6.25f;
    constexpr float northStopLine = -6.25f;
    constexpr float southStopLine = 6.25f;

    const int initialHorizontalDemand =
        countWaitingCars(eastboundVehicles, +1.0f, eastStopLine, detectionDistance) +
        countWaitingCars(westboundVehicles, -1.0f, westStopLine, detectionDistance);
    activeGreenDuration = std::clamp(
        baseGreenDuration + secondsPerWaitingVehicle *
        static_cast<float>(initialHorizontalDemand),
        minimumGreenDuration, maximumGreenDuration);

    bool nightMode = false;
    bool nightKeyWasDown = false;

    // Approximate world-space positions of the four streetlight bulbs.
    const glm::vec3 streetLightPositions[4] = {
        { -8.0f, 2.30f, -1.44f },
        { 8.0f, 2.30f,  1.44f },
        { -1.44f, 2.30f, 8.0f },
        { 1.44f, 2.30f, -8.0f }
    };

    const glm::mat4 pointShadowProjection = glm::perspective(
        glm::radians(90.0f), 1.0f,
        pointShadowNearPlane, pointShadowFarPlane);

    const glm::vec3 pointShadowDirections[6] = {
        { 1.0f,  0.0f,  0.0f },
        { -1.0f,  0.0f,  0.0f },
        { 0.0f,  1.0f,  0.0f },
        { 0.0f, -1.0f,  0.0f },
        { 0.0f,  0.0f,  1.0f },
        { 0.0f,  0.0f, -1.0f }
    };

    const glm::vec3 pointShadowUps[6] = {
        { 0.0f, -1.0f,  0.0f },
        { 0.0f, -1.0f,  0.0f },
        { 0.0f,  0.0f,  1.0f },
        { 0.0f,  0.0f, -1.0f },
        { 0.0f, -1.0f,  0.0f },
        { 0.0f, -1.0f,  0.0f }
    };

    glm::mat4 pointShadowMatrices[pointShadowLightCount][6];
    for (int light = 0; light < pointShadowLightCount; ++light)
    {
        for (int face = 0; face < 6; ++face)
        {
            const glm::vec3& lightPosition = streetLightPositions[light];
            const glm::mat4 pointShadowView = glm::lookAt(
                lightPosition,
                lightPosition + pointShadowDirections[face],
                pointShadowUps[face]);
            pointShadowMatrices[light][face] =
                pointShadowProjection * pointShadowView;
        }
    }

    if (!pointShadowFramebufferComplete || !pointShadowShaderProgram)
    {
        std::cerr << "Warning: point-light shadows disabled "
            "(cubemap framebuffer/shader initialization failed).\\n";
    }

    bool pointShadowMapValid = false;

    int frameCount = 0;
    float currentFPS = 0.0f;
    double fpsLastTime = glfwGetTime();

    while (!glfwWindowShouldClose(window))
    {
        const bool nightKeyDown = glfwGetKey(window, GLFW_KEY_N) == GLFW_PRESS;
        if (nightKeyDown && !nightKeyWasDown)
            nightMode = !nightMode;
        nightKeyWasDown = nightKeyDown;

        if (nightMode)
            glClearColor(0.015f, 0.025f, 0.065f, 1.0f);
        else
            glClearColor(0.08f, 0.12f, 0.17f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(shaderProgram);

        int width = 0, height = 0;
        glfwGetFramebufferSize(window, &width, &height);

        const float currentFrameTime = static_cast<float>(glfwGetTime());
        const float deltaTime = std::min(
            currentFrameTime - previousFrameTime, 0.05f);
        previousFrameTime = currentFrameTime;

        static bool increaseKeyWasDown = false;
        static bool decreaseKeyWasDown = false;
        const bool increaseKeyDown =
            glfwGetKey(window, GLFW_KEY_EQUAL) == GLFW_PRESS ||
            glfwGetKey(window, GLFW_KEY_KP_ADD) == GLFW_PRESS;
        const bool decreaseKeyDown =
            glfwGetKey(window, GLFW_KEY_MINUS) == GLFW_PRESS ||
            glfwGetKey(window, GLFW_KEY_KP_SUBTRACT) == GLFW_PRESS;

        if (increaseKeyDown && !increaseKeyWasDown)
            vehicleSpeed = std::min(vehicleSpeed + 0.2f, 5.0f);
        if (decreaseKeyDown && !decreaseKeyWasDown)
            vehicleSpeed = std::max(vehicleSpeed - 0.2f, 1.0f);
        increaseKeyWasDown = increaseKeyDown;
        decreaseKeyWasDown = decreaseKeyDown;

        for (int level = 1; level <= 5; ++level)
        {
            const int key = GLFW_KEY_1 + (level - 1);
            const bool down = glfwGetKey(window, key) == GLFW_PRESS;
            if (down && !densityKeyWasDown[level - 1])
            {
                trafficDensity = level;
                densityControlEnabled = true;
            }
            densityKeyWasDown[level - 1] = down;
        }

        // Preserve the original three vehicles per approach until a density level is selected.
        // Higher levels then add vehicles gradually rather than changing the initial scene.
        spawnElapsed += deltaTime;
        if (densityControlEnabled && spawnElapsed >= 1.4f)
        {
            spawnElapsed = 0.0f;
            const std::size_t targetCount = static_cast<std::size_t>(2 + trafficDensity);
            VehicleModel* models[] = { &sedan, &suv, &taxi, &ambulance };
            auto addVehicle = [&](std::vector<TrafficVehicle>& lane, bool positiveDirection, int laneIndex)
                {
                    if (lane.size() >= targetCount) return;
                    float position = positiveDirection ? -roadLimit - minimumGap : roadLimit + minimumGap;
                    if (!lane.empty())
                        position = positiveDirection ? lane.back().position - minimumGap
                        : lane.back().position + minimumGap;
                    lane.push_back({ position, models[(lane.size() + laneIndex) % 4],
                                     { 1.0f, 1.0f, 1.0f } });
                };
            addVehicle(eastboundVehicles, true, 0);
            addVehicle(westboundVehicles, false, 1);
            addVehicle(northboundVehicles, true, 2);
            addVehicle(southboundVehicles, false, 3);
        }

        const int horizontalDemand =
            countWaitingCars(eastboundVehicles, +1.0f, eastStopLine, detectionDistance) +
            countWaitingCars(westboundVehicles, -1.0f, westStopLine, detectionDistance);

        const int verticalDemand =
            countWaitingCars(northboundVehicles, +1.0f, northStopLine, detectionDistance) +
            countWaitingCars(southboundVehicles, -1.0f, southStopLine, detectionDistance);

        // Vehicle-seconds spent in the monitored approach zones.
        totalObservedQueueDelay +=
            static_cast<float>(horizontalDemand + verticalDemand) * deltaTime;

        constexpr float conflictHalfLength = 2.25f;

        const bool horizontalIntersectionClear =
            axisIntersectionIsClear(
                eastboundVehicles, westboundVehicles, conflictHalfLength);

        const bool verticalIntersectionClear =
            axisIntersectionIsClear(
                northboundVehicles, southboundVehicles, conflictHalfLength);

        auto calculateGreenDuration = [&](int waitingVehicles)
            {
                const float duration = baseGreenDuration +
                    secondsPerWaitingVehicle * static_cast<float>(waitingVehicles);
                return std::clamp(duration, minimumGreenDuration, maximumGreenDuration);
            };



        phaseElapsed += deltaTime;
        float currentPhaseDuration = 0.0f;
        if (phase == 0 || phase == 3) currentPhaseDuration = activeGreenDuration;
        else if (phase == 1 || phase == 4) currentPhaseDuration = yellowDuration;
        else if (phase == 2 || phase == 5) currentPhaseDuration = allRedDuration;
        else if (phase == 6) currentPhaseDuration = pedestrianWalkDuration;
        else currentPhaseDuration = pedestrianClearanceDuration;

        bool mayAdvancePhase = phaseElapsed >= currentPhaseDuration;
        if (phase == 2 && !horizontalIntersectionClear) mayAdvancePhase = false;
        if (phase == 5 && !verticalIntersectionClear) mayAdvancePhase = false;
        if (phase == 6 && (!horizontalIntersectionClear || !verticalIntersectionClear))
            mayAdvancePhase = false;

        if (mayAdvancePhase)
        {
            phaseElapsed = 0.0f;
            phase = (phase + 1) % 8;
            if (phase == 6) pedestrianProgress = 0.0f;
            if (phase == 0) activeGreenDuration = calculateGreenDuration(horizontalDemand);
            else if (phase == 3) activeGreenDuration = calculateGreenDuration(verticalDemand);
        }

        int horizontalSignal = 0;
        int verticalSignal = 0;
        if (phase == 0) horizontalSignal = 2;
        else if (phase == 1) horizontalSignal = 1;
        else if (phase == 3) verticalSignal = 2;
        else if (phase == 4) verticalSignal = 1;

        const bool pedestrianWalk = (phase == 6);
        if (pedestrianWalk)
            pedestrianProgress = std::min(1.0f, pedestrianProgress + deltaTime / 5.0f);

        if (height == 0)
        {
            glfwPollEvents();
            continue;
        }

        const glm::mat4 projection = glm::perspective(
            glm::radians(45.0f), static_cast<float>(width) / static_cast<float>(height),
            0.1f, 100.0f);

        const glm::vec3 cameraDirection(
            std::cos(cameraPitch) * std::sin(cameraYaw),
            std::sin(cameraPitch),
            std::cos(cameraPitch) * std::cos(cameraYaw));
        const glm::vec3 cameraPos = cameraTarget + cameraDirection * cameraDistance;
        const glm::mat4 view = glm::lookAt(cameraPos, cameraTarget, cameraUp);

        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3fv(viewPositionLoc, 1, glm::value_ptr(cameraPos));
        glUniform1i(nightModeLoc, nightMode ? 1 : 0);
        if (lightSpaceMatrixLoc >= 0)
            glUniformMatrix4fv(lightSpaceMatrixLoc, 1, GL_FALSE,
                glm::value_ptr(lightSpaceMatrix));
        if (shadowMapLoc >= 0)
            glUniform1i(shadowMapLoc, 1);
        if (shadowsEnabledLoc >= 0)
            glUniform1i(shadowsEnabledLoc,
                (shadowFramebufferComplete && shadowShaderProgram) ? 1 : 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, shadowDepthTexture);

        // Each streetlight has its own cubemap (texture units 2 through 5).
        for (int light = 0; light < pointShadowLightCount; ++light)
        {
            glActiveTexture(GL_TEXTURE2 + light);
            glBindTexture(GL_TEXTURE_CUBE_MAP, pointShadowCubemaps[light]);
            if (pointShadowMapLocs[light] >= 0)
                glUniform1i(pointShadowMapLocs[light], 2 + light);
        }
        if (pointShadowLightPositionsLoc >= 0)
            glUniform3fv(pointShadowLightPositionsLoc, pointShadowLightCount,
                glm::value_ptr(streetLightPositions[0]));
        if (pointShadowFarPlaneLoc >= 0)
            glUniform1f(pointShadowFarPlaneLoc, pointShadowFarPlane);
        if (pointShadowsEnabledLoc >= 0)
            glUniform1i(pointShadowsEnabledLoc,
                (nightMode && pointShadowMapValid &&
                    pointShadowFramebufferComplete &&
                    pointShadowShaderProgram) ? 1 : 0);
        glActiveTexture(GL_TEXTURE0);

        shadowCubeModels.clear();

        for (int i = 0; i < 4; ++i)
        {
            if (streetLightPositionLoc[i] >= 0)
            {
                glUniform3fv(
                    streetLightPositionLoc[i], 1,
                    glm::value_ptr(streetLightPositions[i]));
            }
        }

        // CITY GROUND AND ROADS
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.65f, 0.0f },
            { 34.0f, 0.3f, 34.0f }, { 0.10f, 0.30f, 0.11f });
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.42f, 0.0f },
            { 30.0f, 0.12f, 2.5f }, { 0.18f, 0.19f, 0.21f });
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.42f, 0.0f },
            { 2.5f, 0.12f, 30.0f }, { 0.18f, 0.19f, 0.21f });

        // SIDEWALKS AND CURBS
        // Sidewalk strips run alongside both roads, outside the vehicle lanes.
        const glm::vec3 sidewalkColor(0.48f, 0.49f, 0.46f);
        const glm::vec3 curbColor(0.72f, 0.73f, 0.68f);

        // Sidewalks alongside the east-west road.
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.405f, -1.68f },
            { 30.0f, 0.19f, 0.72f }, sidewalkColor);
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.405f, 1.68f },
            { 30.0f, 0.19f, 0.72f }, sidewalkColor);

        // Sidewalks alongside the north-south road.
        drawCube(VAO, modelLoc, colorLoc, { -1.68f, -0.405f, 0.0f },
            { 0.72f, 0.19f, 30.0f }, sidewalkColor);
        drawCube(VAO, modelLoc, colorLoc, { 1.68f, -0.405f, 0.0f },
            { 0.72f, 0.19f, 30.0f }, sidewalkColor);

        // Raised curbs separate the asphalt from the sidewalks.
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.365f, -1.285f },
            { 30.0f, 0.12f, 0.07f }, curbColor);
        drawCube(VAO, modelLoc, colorLoc, { 0.0f, -0.365f, 1.285f },
            { 30.0f, 0.12f, 0.07f }, curbColor);
        drawCube(VAO, modelLoc, colorLoc, { -1.285f, -0.365f, 0.0f },
            { 0.07f, 0.12f, 30.0f }, curbColor);
        drawCube(VAO, modelLoc, colorLoc, { 1.285f, -0.365f, 0.0f },
            { 0.07f, 0.12f, 30.0f }, curbColor);

        // ROAD LANE MARKINGS
        const glm::vec3 laneColor(1.0f, 0.85f, 0.1f);
        for (int x = -13; x <= 13; x += 3)
        {
            if (x == 0) continue;
            drawCube(VAO, modelLoc, colorLoc,
                { static_cast<float>(x), -0.345f, 0.0f },
                { 1.0f, 0.025f, 0.08f }, laneColor);
        }
        for (int z = -13; z <= 13; z += 3)
        {
            if (z == 0) continue;
            drawCube(VAO, modelLoc, colorLoc,
                { 0.0f, -0.345f, static_cast<float>(z) },
                { 0.08f, 0.025f, 1.0f }, laneColor);
        }

        const glm::vec3 stopLineColor(0.92f, 0.92f, 0.88f);
        drawCube(VAO, modelLoc, colorLoc, { -5.25f, -0.335f, -0.7f },
            { 0.10f, 0.025f, 1.05f }, stopLineColor);
        drawCube(VAO, modelLoc, colorLoc, { 5.25f, -0.335f, 0.7f },
            { 0.10f, 0.025f, 1.05f }, stopLineColor);
        drawCube(VAO, modelLoc, colorLoc, { 0.7f, -0.335f, -5.25f },
            { 1.05f, 0.025f, 0.10f }, stopLineColor);
        drawCube(VAO, modelLoc, colorLoc, { -0.7f, -0.335f, 5.25f },
            { 1.05f, 0.025f, 0.10f }, stopLineColor);

        const glm::vec3 crosswalkColor(0.92f, 0.92f, 0.88f);
        for (int stripe = -4; stripe <= 4; ++stripe)
        {
            const float offset = static_cast<float>(stripe) * 0.22f;
            drawCube(VAO, modelLoc, colorLoc, { -4.25f, -0.335f, offset },
                { 0.12f, 0.025f, 0.16f }, crosswalkColor);
            drawCube(VAO, modelLoc, colorLoc, { 4.25f, -0.335f, offset },
                { 0.12f, 0.025f, 0.16f }, crosswalkColor);
            drawCube(VAO, modelLoc, colorLoc, { offset, -0.335f, -4.25f },
                { 0.16f, 0.025f, 0.12f }, crosswalkColor);
            drawCube(VAO, modelLoc, colorLoc, { offset, -0.335f, 4.25f },
                { 0.16f, 0.025f, 0.12f }, crosswalkColor);
        }

        // ROADSIDE TREES
        // Each tree is built from a brown trunk and three green foliage layers.
        auto drawTree = [&](const glm::vec3& base)
            {
                const glm::vec3 trunkColor(0.30f, 0.17f, 0.08f);
                const glm::vec3 lowerLeaves(0.10f, 0.34f, 0.12f);
                const glm::vec3 middleLeaves(0.13f, 0.42f, 0.14f);
                const glm::vec3 upperLeaves(0.17f, 0.48f, 0.16f);

                drawCube(VAO, modelLoc, colorLoc,
                    base + glm::vec3(0.0f, 0.65f, 0.0f),
                    { 0.22f, 1.3f, 0.22f }, trunkColor);

                drawCube(VAO, modelLoc, colorLoc,
                    base + glm::vec3(0.0f, 1.35f, 0.0f),
                    { 1.15f, 0.85f, 1.15f }, lowerLeaves);

                drawCube(VAO, modelLoc, colorLoc,
                    base + glm::vec3(0.0f, 1.85f, 0.0f),
                    { 0.90f, 0.85f, 0.90f }, middleLeaves);

                drawCube(VAO, modelLoc, colorLoc,
                    base + glm::vec3(0.0f, 2.30f, 0.0f),
                    { 0.62f, 0.70f, 0.62f }, upperLeaves);
            };

        drawTree({ -10.0f, -0.50f, -3.0f });
        drawTree({ 10.0f, -0.50f, 3.0f });
        drawTree({ -3.0f, -0.50f, 10.0f });
        drawTree({ 3.0f, -0.50f, -10.0f });

        // STREETLIGHTS
        // Each streetlight has a dark metal pole, a short arm, and a warm lamp head.
        // These are visual lamp fixtures; they do not alter the traffic-light system.
        auto drawStreetlight = [&](const glm::vec3& base, float rotationY)
            {
                const glm::mat4 rotation = glm::rotate(
                    glm::mat4(1.0f), rotationY, glm::vec3(0.0f, 1.0f, 0.0f));

                auto lampPart = [&](const glm::vec3& localPosition,
                    const glm::vec3& scale, const glm::vec3& color)
                    {
                        const glm::vec3 offset =
                            glm::vec3(rotation * glm::vec4(localPosition, 1.0f));

                        drawCube(VAO, modelLoc, colorLoc, base + offset,
                            scale, color, rotationY);
                    };

                const glm::vec3 poleColor(0.13f, 0.15f, 0.17f);
                const glm::vec3 armColor(0.18f, 0.19f, 0.20f);
                const glm::vec3 lampHousingColor(0.20f, 0.21f, 0.18f);
                const glm::vec3 lampGlowColor(1.0f, 0.82f, 0.42f);

                lampPart({ 0.0f, 1.55f, 0.0f },
                    { 0.13f, 3.1f, 0.13f }, poleColor);
                lampPart({ 0.0f, 3.0f, 0.48f },
                    { 0.12f, 0.12f, 1.0f }, armColor);
                lampPart({ 0.0f, 2.91f, 0.91f },
                    { 0.42f, 0.16f, 0.48f }, lampHousingColor);
                lampPart({ 0.0f, 2.80f, 0.91f },
                    { 0.34f, 0.055f, 0.37f }, lampGlowColor);
            };

        // Two streetlights beside each road, kept outside the vehicle lanes.
        drawStreetlight({ -8.0f, -0.50f, -2.35f }, 0.0f);                 // Faces +Z, toward road
        drawStreetlight({ 8.0f, -0.50f,  2.35f }, 3.14159265359f);         // Faces -Z, toward road
        drawStreetlight({ -2.35f, -0.50f,  8.0f }, 1.57079632679f);       // Faces +X, toward road
        drawStreetlight({ 2.35f, -0.50f, -8.0f }, -1.57079632679f);       // Faces -X, toward road

        // FOUR BUILDINGS
        drawCube(VAO, modelLoc, colorLoc, { -5.0f, 1.1f, -5.0f },
            { 3.0f, 3.0f, 3.0f }, { 0.85f, 0.48f, 0.30f });
        drawCube(VAO, modelLoc, colorLoc, { 5.0f, 1.1f, -5.0f },
            { 3.0f, 3.0f, 3.0f }, { 0.35f, 0.55f, 0.85f });
        drawCube(VAO, modelLoc, colorLoc, { -5.0f, 1.1f, 5.0f },
            { 3.0f, 3.0f, 3.0f }, { 0.75f, 0.72f, 0.38f });

        // Purple building: reduce it to one floor to improve signal visibility.
        // Its base remains at the same ground level as the other buildings.
        drawCube(VAO, modelLoc, colorLoc, { 5.0f, 0.45f, 5.0f },
            { 3.0f, 1.7f, 3.0f }, { 0.55f, 0.38f, 0.75f });

        // BUILDING ARCHITECTURE: WINDOWS AND ENTRANCE DOORS
        // The buildings remain in their original positions and retain their original base colours.
        // Details are placed on the +Z and +X faces, which are visible from the current camera.

        const glm::vec3 windowFrameColor(0.12f, 0.17f, 0.21f);
        const glm::vec3 windowGlassColor(0.30f, 0.62f, 0.78f);
        const glm::vec3 doorColor(0.20f, 0.13f, 0.09f);
        const glm::vec3 doorHandleColor(0.85f, 0.68f, 0.25f);

        const glm::vec3 buildingCenters[] = {
            { -5.0f, 1.1f, -5.0f },
            { 5.0f, 1.1f, -5.0f },
            { -5.0f, 1.1f,  5.0f },
            { 5.0f, 0.45f, 5.0f } // Shortened purple building
        };

        for (const glm::vec3& building : buildingCenters)
        {
            // The purple building has one window row; the others retain two.
            const bool isPurpleBuilding =
                (building.x > 4.0f && building.z > 4.0f);
            const std::vector<float> windowRows = isPurpleBuilding
                ? std::vector<float>{ 0.55f }
            : std::vector<float>{ 1.25f, 2.15f };

            // Windows on the +Z-facing wall.
            for (float windowY : windowRows)
            {
                for (float windowX : { -0.78f, 0.78f })
                {
                    const glm::vec3 windowPosition(
                        building.x + windowX, windowY, building.z + 1.515f);

                    drawCube(VAO, modelLoc, colorLoc, windowPosition,
                        { 0.58f, 0.48f, 0.035f }, windowFrameColor);
                    drawCube(VAO, modelLoc, colorLoc,
                        windowPosition + glm::vec3(0.0f, 0.0f, 0.025f),
                        { 0.48f, 0.38f, 0.018f }, windowGlassColor);
                }
            }

            // Windows on the +X-facing wall.
            for (float windowY : windowRows)
            {
                for (float windowZ : { -0.78f, 0.78f })
                {
                    const glm::vec3 windowPosition(
                        building.x + 1.515f, windowY, building.z + windowZ);

                    drawCube(VAO, modelLoc, colorLoc, windowPosition,
                        { 0.035f, 0.48f, 0.58f }, windowFrameColor);
                    drawCube(VAO, modelLoc, colorLoc,
                        windowPosition + glm::vec3(0.025f, 0.0f, 0.0f),
                        { 0.018f, 0.38f, 0.48f }, windowGlassColor);
                }
            }

            // Main entrance on the +Z-facing wall.
            const glm::vec3 doorPosition(
                building.x, 0.30f, building.z + 1.525f);

            drawCube(VAO, modelLoc, colorLoc, doorPosition,
                { 0.62f, 1.35f, 0.06f }, doorColor);

            drawCube(VAO, modelLoc, colorLoc,
                doorPosition + glm::vec3(0.20f, 0.0f, 0.04f),
                { 0.045f, 0.045f, 0.025f }, doorHandleColor);
        }

        // FOUR-DIRECTION TRAFFIC SIMULATION
        updateQueue(eastboundVehicles, turningVehicles,
            0, 1, +1.0f, horizontalSignal == 2, eastStopLine,
            deltaTime, vehicleSpeed, minimumGap, roadLimit, turnRadius);

        updateQueue(westboundVehicles, turningVehicles,
            0, 0, -1.0f, horizontalSignal == 2, westStopLine,
            deltaTime, vehicleSpeed, minimumGap, roadLimit, turnRadius);

        updateQueue(northboundVehicles, turningVehicles,
            1, 3, +1.0f, verticalSignal == 2, northStopLine,
            deltaTime, vehicleSpeed, minimumGap, roadLimit, turnRadius);

        updateQueue(southboundVehicles, turningVehicles,
            1, 2, -1.0f, verticalSignal == 2, southStopLine,
            deltaTime, vehicleSpeed, minimumGap, roadLimit, turnRadius);

        updateTurningVehicles(
            turningVehicles,
            eastboundVehicles,
            westboundVehicles,
            northboundVehicles,
            southboundVehicles,
            deltaTime,
            vehicleSpeed,
            turnRadius,
            minimumGap,
            completedVehicles,
            totalCompletedWaitTime);

        // These signal positions are intentionally preserved exactly.
        constexpr float pi = 3.14159265359f;
        drawTrafficLight(VAO, modelLoc, colorLoc, horizontalSignal,
            { -6.35f, 0.0f, -1.75f }, -0.5f * pi);
        drawTrafficLight(VAO, modelLoc, colorLoc, horizontalSignal,
            { 6.35f, 0.0f, 1.75f }, 0.5f * pi);
        drawTrafficLight(VAO, modelLoc, colorLoc, verticalSignal,
            { 1.75f, 0.0f, -6.35f }, pi);
        drawTrafficLight(VAO, modelLoc, colorLoc, verticalSignal,
            { -1.75f, 0.0f, 6.35f }, 0.0f);

        drawPedestrianSignal(VAO, modelLoc, colorLoc, pedestrianWalk,
            { -4.65f, 0.0f, -2.35f });
        drawPedestrianSignal(VAO, modelLoc, colorLoc, pedestrianWalk,
            { 4.65f, 0.0f, 2.35f });
        drawPedestrianSignal(VAO, modelLoc, colorLoc, pedestrianWalk,
            { 2.35f, 0.0f, -4.65f });
        drawPedestrianSignal(VAO, modelLoc, colorLoc, pedestrianWalk,
            { -2.35f, 0.0f, 4.65f });

        if (pedestrianWalk && pedestrianProgress < 1.0f)
        {
            const float crossPosition = -1.1f + 2.2f * pedestrianProgress;
            const float walkCycle = static_cast<float>(glfwGetTime()) * 8.0f;
            drawPedestrian(VAO, modelLoc, colorLoc,
                { -4.25f, -0.50f, crossPosition }, { 0.85f, 0.25f, 0.18f }, 0.0f, walkCycle);
            drawPedestrian(VAO, modelLoc, colorLoc,
                { 4.25f, -0.50f, -crossPosition }, { 0.18f, 0.45f, 0.85f }, 0.0f, walkCycle + 1.2f);
            drawPedestrian(VAO, modelLoc, colorLoc,
                { crossPosition, -0.50f, -4.25f }, { 0.20f, 0.72f, 0.35f },
                1.57079632679f, walkCycle + 2.4f);
            drawPedestrian(VAO, modelLoc, colorLoc,
                { -crossPosition, -0.50f, 4.25f }, { 0.75f, 0.55f, 0.15f },
                1.57079632679f, walkCycle + 3.6f);
        }

        struct ShadowVehiclePose
        {
            VehicleModel* model;
            glm::vec3 position;
            float rotationY;
        };
        std::vector<ShadowVehiclePose> shadowVehiclePoses;
        auto drawVehicle = [&](VehicleModel* model,
            const glm::vec3& position, float rotationY,
            const glm::vec3& tint)
            {
                shadowVehiclePoses.push_back({ model, position, rotationY });
                model->draw(
                    position,
                    rotationY,
                    view,
                    projection,
                    tint,
                    nightMode,
                    streetLightPositions,
                    pointShadowCubemaps,
                    pointShadowFarPlane,
                    pointShadowMapValid &&
                    pointShadowFramebufferComplete &&
                    pointShadowShaderProgram != 0
                );
            };

        for (const TrafficVehicle& vehicle : eastboundVehicles)
        {
            drawVehicle(vehicle.model,
                { vehicle.position, -0.36f, -0.7f },
                glm::radians(90.0f), vehicle.tint);
        }

        for (const TrafficVehicle& vehicle : westboundVehicles)
        {
            drawVehicle(vehicle.model,
                { vehicle.position, -0.36f, 0.7f },
                glm::radians(-90.0f), vehicle.tint);
        }

        for (const TrafficVehicle& vehicle : northboundVehicles)
        {
            drawVehicle(vehicle.model,
                { 0.7f, -0.36f, vehicle.position },
                0.0f, vehicle.tint);
        }

        for (const TrafficVehicle& vehicle : southboundVehicles)
        {
            drawVehicle(vehicle.model,
                { -0.7f, -0.36f, vehicle.position },
                glm::radians(180.0f), vehicle.tint);
        }

        // Render vehicles while they follow their 180-degree U-turn arcs.
        for (const TurningVehicle& turning : turningVehicles)
        {
            glm::vec3 position;
            float rotationY;

            if (turning.axis == 0)
            {
                position = {
                    turning.center + turnRadius * std::cos(turning.angle),
                    -0.36f,
                    turnRadius * std::sin(turning.angle)
                };
                rotationY = -turning.angle;
            }
            else
            {
                position = {
                    turnRadius * std::cos(turning.angle),
                    -0.36f,
                    turning.center + turnRadius * std::sin(turning.angle)
                };
                rotationY = -turning.angle;
            }

            drawVehicle(turning.vehicle.model,
                position, rotationY, turning.vehicle.tint);
        }

        // Refresh the directional depth map after the visible pass.
        // It is sampled by the next frame; no traffic state is advanced here.
        if (shadowFramebufferComplete && shadowShaderProgram)
        {
            collectShadowCasters = false;
            glViewport(0, 0, shadowResolution, shadowResolution);
            glBindFramebuffer(GL_FRAMEBUFFER, shadowFramebuffer);
            glClear(GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);
            glUseProgram(shadowShaderProgram);
            const GLint depthModelLoc =
                glGetUniformLocation(shadowShaderProgram, "model");
            const GLint depthLightSpaceLoc =
                glGetUniformLocation(shadowShaderProgram, "lightSpaceMatrix");
            glUniformMatrix4fv(depthLightSpaceLoc, 1, GL_FALSE,
                glm::value_ptr(lightSpaceMatrix));

            glBindVertexArray(VAO);
            for (const glm::mat4& casterModel : shadowCubeModels)
            {
                glUniformMatrix4fv(depthModelLoc, 1, GL_FALSE,
                    glm::value_ptr(casterModel));
                glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
            }
            glBindVertexArray(0);

            for (const ShadowVehiclePose& pose : shadowVehiclePoses)
                pose.model->drawShadow(lightSpaceMatrix,
                    pose.position, pose.rotationY);

            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, width, height);
            glUseProgram(shaderProgram);
            collectShadowCasters = true;
        }

        // Render six cubemap faces for each of the four streetlights.
        if (nightMode && pointShadowFramebufferComplete &&
            pointShadowShaderProgram)
        {
            // Avoid leaving a cubemap bound for sampling while it is attached
            // to the depth framebuffer.
            for (int light = 0; light < pointShadowLightCount; ++light)
            {
                glActiveTexture(GL_TEXTURE2 + light);
                glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
            }
            glActiveTexture(GL_TEXTURE0);

            glViewport(0, 0, pointShadowResolution, pointShadowResolution);
            glBindFramebuffer(GL_FRAMEBUFFER, pointShadowFramebuffer);
            glEnable(GL_DEPTH_TEST);
            glUseProgram(pointShadowShaderProgram);

            const GLint pointDepthModelLoc =
                glGetUniformLocation(pointShadowShaderProgram, "model");
            const GLint pointDepthViewProjectionLoc =
                glGetUniformLocation(pointShadowShaderProgram, "shadowViewProjection");
            const GLint pointDepthLightPositionLoc =
                glGetUniformLocation(pointShadowShaderProgram, "lightPosition");
            const GLint pointDepthFarPlaneLoc =
                glGetUniformLocation(pointShadowShaderProgram, "farPlane");

            glUniform1f(pointDepthFarPlaneLoc, pointShadowFarPlane);
            glBindVertexArray(VAO);

            for (int light = 0; light < pointShadowLightCount; ++light)
            {
                const glm::vec3& lightPosition = streetLightPositions[light];
                glUniform3fv(pointDepthLightPositionLoc, 1,
                    glm::value_ptr(lightPosition));

                for (int face = 0; face < 6; ++face)
                {
                    glFramebufferTexture2D(
                        GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                        GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
                        pointShadowCubemaps[light], 0);
                    glClear(GL_DEPTH_BUFFER_BIT);

                    glUniformMatrix4fv(
                        pointDepthViewProjectionLoc, 1, GL_FALSE,
                        glm::value_ptr(pointShadowMatrices[light][face]));

                    for (const glm::mat4& casterModel : shadowCubeModels)
                    {
                        glUniformMatrix4fv(
                            pointDepthModelLoc, 1, GL_FALSE,
                            glm::value_ptr(casterModel));
                        glDrawElements(
                            GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
                    }

                    for (const ShadowVehiclePose& pose : shadowVehiclePoses)
                    {
                        pose.model->drawPointShadow(
                            pointShadowShaderProgram,
                            pointShadowMatrices[light][face],
                            lightPosition,
                            pointShadowFarPlane,
                            pose.position,
                            pose.rotationY);
                    }
                }
            }

            glBindVertexArray(0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, width, height);
            glUseProgram(shaderProgram);
            // std::cout << "Point shadow pass completed for 4 lights. Cube casters: "
            //     << shadowCubeModels.size() << '\n';
            pointShadowMapValid = true;
        }
        //std::cout << "Point shadow framebuffer: "
        //    << (pointShadowFramebufferComplete ? "COMPLETE" : "INCOMPLETE")
        //    << '\n';

        titleRefreshElapsed += deltaTime;
        if (titleRefreshElapsed >= 1.0f)
        {
            titleRefreshElapsed = 0.0f;

            const char* phaseNames[] = {
                "Horizontal GREEN", "Horizontal YELLOW",
                "All RED", "Vertical GREEN",
                "Vertical YELLOW", "All RED",
                "Pedestrian WALK", "Pedestrian CLEARANCE"
            };

            const float phaseRemaining =
                std::max(0.0f, currentPhaseDuration - phaseElapsed);
            const float averageCompletedWait = completedVehicles > 0
                ? totalCompletedWaitTime / static_cast<float>(completedVehicles)
                : 0.0f;

            std::ostringstream title;
            title << "Smart City Traffic | "
                << "FPS: " << static_cast<int>(std::round(currentFPS)) << " | "
                << phaseNames[phase] << " (" << static_cast<int>(std::round(phaseRemaining)) << "s) | "
                << "Queue H:" << horizontalDemand
                << " V:" << verticalDemand << " | "
                << "Completed:" << completedVehicles << " | "
                << "Avg wait:" << static_cast<int>(std::round(averageCompletedWait)) << "s | "
                << "Queue delay:" << static_cast<int>(std::round(totalObservedQueueDelay)) << " veh-s | "
                << "Speed:" << vehicleSpeed
                << " | Density:" << trafficDensity << "/5"
                << " | L-drag rotate, R-drag pan, wheel zoom, 1-5 density";

            glfwSetWindowTitle(window, title.str().c_str());
        }
        // Update FPS once every second
        frameCount++;

        const double currentTime = glfwGetTime();
        const double elapsedTime = currentTime - fpsLastTime;

        if (elapsedTime >= 1.0)
        {
            currentFPS = static_cast<float>(frameCount / elapsedTime);

            frameCount = 0;
            fpsLastTime = currentTime;
        }
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Release all imported vehicle model resources before destroying the OpenGL context.
    sedan.shutdown();
    suv.shutdown();
    taxi.shutdown();
    ambulance.shutdown();

    if (pointShadowShaderProgram) glDeleteProgram(pointShadowShaderProgram);
    glDeleteTextures(pointShadowLightCount, pointShadowCubemaps);
    if (pointShadowFramebuffer) glDeleteFramebuffers(1, &pointShadowFramebuffer);

    if (shadowShaderProgram) glDeleteProgram(shadowShaderProgram);
    if (shadowDepthTexture) glDeleteTextures(1, &shadowDepthTexture);
    if (shadowFramebuffer) glDeleteFramebuffers(1, &shadowFramebuffer);
    glDeleteProgram(shaderProgram);
    glDeleteBuffers(1, &VBO);
    glDeleteBuffers(1, &EBO);
    glDeleteVertexArrays(1, &VAO);

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
