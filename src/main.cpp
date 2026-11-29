#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <vector>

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
    const glm::vec3& color,
    float rotationY = 0.0f)
{
    glm::mat4 model(1.0f);
    model = glm::translate(model, position);
    model = glm::rotate(model, rotationY, glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::scale(model, scale);

    glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
    glUniform3fv(colorLoc, 1, glm::value_ptr(color));

    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
}

// A car is assembled in its local coordinate system. rotationY lets
// the same model travel along either the X axis or the Z axis.
void drawCar(
    GLuint VAO,
    GLint modelLoc,
    GLint colorLoc,
    const glm::vec3& position,
    const glm::vec3& carColor,
    float rotationY = 0.0f)
{
    const glm::mat4 rotation =
        glm::rotate(glm::mat4(1.0f), rotationY, glm::vec3(0.0f, 1.0f, 0.0f));

    auto part = [&](const glm::vec3& localPosition,
        const glm::vec3& scale,
        const glm::vec3& color)
        {
            const glm::vec3 offset =
                glm::vec3(rotation * glm::vec4(localPosition, 1.0f));

            drawCube(VAO, modelLoc, colorLoc,
                position + offset, scale, color, rotationY);
        };

    part({ 0.0f, 0.35f, 0.0f }, { 2.0f, 0.5f, 1.0f }, carColor);
    part({ 0.0f, 0.85f, 0.0f }, { 1.0f, 0.6f, 0.85f },
        { 0.55f, 0.80f, 0.95f });

    const glm::vec3 wheelScale(0.4f, 0.4f, 0.2f);
    const glm::vec3 wheelColor(0.06f, 0.06f, 0.07f);

    part({ 0.6f, 0.2f, 0.55f }, wheelScale, wheelColor);
    part({ 0.6f, 0.2f, -0.55f }, wheelScale, wheelColor);
    part({ -0.6f, 0.2f, 0.55f }, wheelScale, wheelColor);
    part({ -0.6f, 0.2f, -0.55f }, wheelScale, wheelColor);
}

// Vehicle pose along a smooth right-turn path.
// The reference path enters from the west (+X direction) and exits north
// (-Z direction). The path is a quadratic Bezier curve through the junction.
struct VehiclePose
{
    glm::vec3 position;
    float rotationY;
};

VehiclePose getEastboundRightTurnPose(float progress)
{
    constexpr float entry = -3.35f;
    constexpr float exit = 3.35f;
    constexpr float laneOffset = -0.7f;
    constexpr float exitLane = 0.7f;

    if (progress <= entry)
        return { { progress, -0.55f, laneOffset }, 0.0f };

    if (progress >= exit)
    {
        const float distanceAfterTurn = progress - exit;
        return { { exitLane, -0.55f, -exit - distanceAfterTurn },
                1.57079632679f };
    }

    const glm::vec2 p0(entry, laneOffset);
    const glm::vec2 p1(2.0f, laneOffset);
    const glm::vec2 p2(exitLane, -exit);

    const float t = (progress - entry) / (exit - entry);
    const float oneMinusT = 1.0f - t;

    const glm::vec2 point =
        oneMinusT * oneMinusT * p0 +
        2.0f * oneMinusT * t * p1 +
        t * t * p2;

    // Derivative of the Bezier curve gives the vehicle's heading.
    const glm::vec2 tangent =
        2.0f * oneMinusT * (p1 - p0) +
        2.0f * t * (p2 - p1);

    const float yaw = std::atan2(-tangent.y, tangent.x);

    return { { point.x, -0.55f, point.y }, yaw };
}

// ------------------------------------------------------------
// Draw a traffic signal beside the intersection.
// signalState: 0 = RED, 1 = YELLOW, 2 = GREEN
// ------------------------------------------------------------
void drawTrafficLight(
    GLuint VAO,
    GLint modelLoc,
    GLint colorLoc,
    int signalState,
    const glm::vec3& basePosition,
    float rotationY)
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
        const glm::vec3& scale,
        const glm::vec3& color)
        {
            const glm::vec3 rotatedOffset =
                glm::vec3(rotation * glm::vec4(localPosition, 1.0f));

            drawCube(VAO, modelLoc, colorLoc,
                basePosition + rotatedOffset, scale, color, rotationY);
        };

    signalPart({ 0.0f, 0.55f, 0.0f },
        { 0.12f, 1.9f, 0.12f }, poleColor);

    signalPart({ 0.0f, 1.65f, 0.0f },
        { 0.42f, 1.05f, 0.32f }, housingColor);

    // Put lenses on BOTH sides of the housing. The signal still has one
    // logical state, but its active colour is visible from either side.
    // This avoids showing only the dark back of a signal in the 3D view.
    for (float faceZ : {0.18f, -0.18f})
    {
        signalPart({ 0.0f, 1.98f, faceZ },
            { 0.25f, 0.25f, 0.08f },
            signalState == 0 ? redOn : lightOff);

        signalPart({ 0.0f, 1.65f, faceZ },
            { 0.25f, 0.25f, 0.08f },
            signalState == 1 ? yellowOn : lightOff);

        signalPart({ 0.0f, 1.32f, faceZ },
            { 0.25f, 0.25f, 0.08f },
            signalState == 2 ? greenOn : lightOff);
    }
}

// Advance a queue of cars along one axis.
// direction = +1 means increasing coordinates; -1 means decreasing.
void updateQueue(
    std::vector<float>& cars,
    float direction,
    bool green,
    float stopLine,
    float deltaTime,
    float speed,
    float minimumGap,
    float roadLimit)
{
    // Cars are stored from front to back. Update the leading car first,
    // then constrain each following car using the updated position ahead.
    for (std::size_t i = 0; i < cars.size(); ++i)
    {
        const float currentPosition = cars[i];
        float desiredPosition =
            currentPosition + direction * speed * deltaTime;

        // stopLine is the vehicle-centre limit, not the painted stripe.
        // It is offset by half the car length so the front bumper stops
        // at the painted stop line instead of protruding into the junction.
        // Red and yellow both prohibit crossing this centre limit.
        // A car that has already crossed the line must keep clearing
        // the intersection; it must never be pushed backwards.
        const bool hasNotCrossedStopLine =
            direction > 0.0f
            ? currentPosition <= stopLine
            : currentPosition >= stopLine;

        if (!green && hasNotCrossedStopLine)
        {
            if (direction > 0.0f)
                desiredPosition = std::min(desiredPosition, stopLine);
            else
                desiredPosition = std::max(desiredPosition, stopLine);
        }

        // Maintain a safe following distance. This is applied to every
        // car, including the first one only when there is a car ahead.
        if (i > 0)
        {
            const float carAhead = cars[i - 1];

            if (direction > 0.0f)
                desiredPosition =
                std::min(desiredPosition, carAhead - minimumGap);
            else
                desiredPosition =
                std::max(desiredPosition, carAhead + minimumGap);
        }

        // Re-apply the stop-line constraint after following-distance
        // calculation so a follower cannot cross on red/yellow even
        // when the car ahead has already entered the intersection.
        if (!green && hasNotCrossedStopLine)
        {
            if (direction > 0.0f)
                desiredPosition = std::min(desiredPosition, stopLine);
            else
                desiredPosition = std::max(desiredPosition, stopLine);
        }

        cars[i] = desiredPosition;
    }

    // Recycle only after the leading vehicle has completely travelled
    // beyond the road segment.
    const bool hasExited =
        direction > 0.0f
        ? cars.front() > roadLimit
        : cars.front() < -roadLimit;

    if (hasExited)
    {
        std::rotate(cars.begin(), cars.begin() + 1, cars.end());
        cars.back() = -direction * roadLimit;
    }
}

// Return true while any vehicle from this road axis still occupies
// the central conflict area. The car's half-length is included so the
// next road phase cannot start while a vehicle is still clearing it.
bool axisIntersectionIsClear(
    const std::vector<float>& positiveDirectionCars,
    const std::vector<float>& negativeDirectionCars,
    float conflictHalfLength)
{
    auto queueIsClear = [&](const std::vector<float>& cars)
        {
            for (float position : cars)
            {
                if (std::abs(position) <= conflictHalfLength)
                    return false;
            }
            return true;
        };

    return queueIsClear(positiveDirectionCars) &&
        queueIsClear(negativeDirectionCars);
}

// Count vehicles waiting in the approach zone before a stop line.
// This is the demand estimate used by the adaptive traffic controller.
int countWaitingCars(
    const std::vector<float>& cars,
    float direction,
    float stopLine,
    float detectionDistance)
{
    int count = 0;

    for (float position : cars)
    {
        const bool inApproachZone =
            direction > 0.0f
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

    // 11. Traffic simulation state
    // Four independent queues: east, west, north and south.
    // Each queue stores the coordinate along its direction of travel.
    std::vector<float> eastboundCars = { -3.5f, -6.5f, -9.5f };
    std::vector<float> westboundCars = { 3.5f, 6.5f, 9.5f };
    std::vector<float> northboundCars = { -3.5f, -6.5f, -9.5f };
    std::vector<float> southboundCars = { 3.5f, 6.5f, 9.5f };

    const std::vector<glm::vec3> eastColors = {
        { 0.9f, 0.1f, 0.1f },{ 0.95f, 0.55f, 0.08f },{ 0.75f, 0.15f, 0.65f }
    };
    const std::vector<glm::vec3> westColors = {
        { 0.1f, 0.2f, 0.9f },{ 0.1f, 0.7f, 0.8f },{ 0.8f, 0.8f, 0.85f }
    };
    const std::vector<glm::vec3> northColors = {
        { 0.2f, 0.85f, 0.25f },{ 0.95f, 0.85f, 0.15f },{ 0.7f, 0.35f, 0.15f }
    };
    const std::vector<glm::vec3> southColors = {
        { 0.85f, 0.25f, 0.65f },{ 0.25f, 0.8f, 0.75f },{ 0.75f, 0.75f, 0.8f }
    };

    float previousFrameTime = static_cast<float>(glfwGetTime());

    // Adaptive signal controller.
    // Each green phase receives time according to the number of waiting cars.
    // The phase sequence is: horizontal green, horizontal yellow, all-red,
    // vertical green, vertical yellow, all-red.
    constexpr float minimumGreenDuration = 5.0f;
    constexpr float maximumGreenDuration = 14.0f;
    constexpr float baseGreenDuration = 5.0f;
    constexpr float secondsPerWaitingVehicle = 1.5f;
    constexpr float detectionDistance = 8.0f;
    constexpr float yellowDuration = 2.0f;
    constexpr float allRedDuration = 1.0f;

    // phase: 0 = horizontal green, 1 = horizontal yellow,
    //        2 = all-red, 3 = vertical green,
    //        4 = vertical yellow, 5 = all-red.
    int phase = 0;
    float phaseElapsed = 0.0f;
    float activeGreenDuration = minimumGreenDuration;

    float vehicleSpeed = 2.6f; // 30% faster default speed
    constexpr float roadLimit = 10.5f;
    constexpr float minimumGap = 2.8f;
    constexpr float eastStopLine = -3.35f;
    constexpr float westStopLine = 3.35f;
    constexpr float northStopLine = -3.35f;
    constexpr float southStopLine = 3.35f;
    constexpr float quarterTurn = 1.57079632679f;

    // Calculate the first horizontal green duration from the initial queue.
    const int initialHorizontalDemand =
        countWaitingCars(eastboundCars, +1.0f, eastStopLine, detectionDistance) +
        countWaitingCars(westboundCars, -1.0f, westStopLine, detectionDistance);
    activeGreenDuration = std::clamp(
        baseGreenDuration +
        secondsPerWaitingVehicle * static_cast<float>(initialHorizontalDemand),
        minimumGreenDuration,
        maximumGreenDuration);

    // 12. Main rendering loop
    while (!glfwWindowShouldClose(window))
    {
        glClearColor(0.08f, 0.12f, 0.17f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(shaderProgram);

        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);

        // Delta time makes movement independent of frame rate.
        const float currentFrameTime = static_cast<float>(glfwGetTime());
        const float deltaTime = currentFrameTime - previousFrameTime;
        previousFrameTime = currentFrameTime;

        // Optional runtime speed controls: +/= increases speed, - decreases it.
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

        // Estimate demand from cars waiting near each approach's stop line.
        const int horizontalDemand =
            countWaitingCars(eastboundCars, +1.0f, eastStopLine, detectionDistance) +
            countWaitingCars(westboundCars, -1.0f, westStopLine, detectionDistance);

        const int verticalDemand =
            countWaitingCars(northboundCars, +1.0f, northStopLine, detectionDistance) +
            countWaitingCars(southboundCars, -1.0f, southStopLine, detectionDistance);

        auto calculateGreenDuration = [&](int waitingVehicles)
            {
                const float duration =
                    baseGreenDuration +
                    secondsPerWaitingVehicle * static_cast<float>(waitingVehicles);

                return std::clamp(duration,
                    minimumGreenDuration,
                    maximumGreenDuration);
            };

        // Intersection occupancy manager.
        // A phase may not hand control to the crossing road until every
        // vehicle from the previous axis has completely cleared the junction.
        constexpr float conflictHalfLength = 2.25f;

        const bool horizontalIntersectionClear =
            axisIntersectionIsClear(
                eastboundCars, westboundCars, conflictHalfLength);

        const bool verticalIntersectionClear =
            axisIntersectionIsClear(
                northboundCars, southboundCars, conflictHalfLength);

        phaseElapsed += deltaTime;

        float currentPhaseDuration = 0.0f;
        if (phase == 0 || phase == 3)
            currentPhaseDuration = activeGreenDuration;
        else if (phase == 1 || phase == 4)
            currentPhaseDuration = yellowDuration;
        else
            currentPhaseDuration = allRedDuration;

        bool mayAdvancePhase = phaseElapsed >= currentPhaseDuration;

        // Phase 2 follows horizontal yellow; wait for horizontal vehicles.
        if (phase == 2 && !horizontalIntersectionClear)
            mayAdvancePhase = false;

        // Phase 5 follows vertical yellow; wait for vertical vehicles.
        if (phase == 5 && !verticalIntersectionClear)
            mayAdvancePhase = false;

        if (mayAdvancePhase)
        {
            phaseElapsed = 0.0f;
            phase = (phase + 1) % 6;

            // Recalculate the green duration whenever a new green phase begins.
            if (phase == 0)
                activeGreenDuration = calculateGreenDuration(horizontalDemand);
            else if (phase == 3)
                activeGreenDuration = calculateGreenDuration(verticalDemand);
        }

        // Signal state: 0 = red, 1 = yellow, 2 = green.
        int horizontalSignal = 0;
        int verticalSignal = 0;

        if (phase == 0)
            horizontalSignal = 2;
        else if (phase == 1)
            horizontalSignal = 1;
        else if (phase == 3)
            verticalSignal = 2;
        else if (phase == 4)
            verticalSignal = 1;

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


        // Stop lines on all four approaches.
        const glm::vec3 stopLineColor(0.92f, 0.92f, 0.88f);
        drawCube(VAO, modelLoc, colorLoc, { -2.35f, -0.335f, -0.7f },
            { 0.10f, 0.025f, 1.05f }, stopLineColor);
        drawCube(VAO, modelLoc, colorLoc, { 2.35f, -0.335f, 0.7f },
            { 0.10f, 0.025f, 1.05f }, stopLineColor);
        drawCube(VAO, modelLoc, colorLoc, { 0.7f, -0.335f, -2.35f },
            { 1.05f, 0.025f, 0.10f }, stopLineColor);
        drawCube(VAO, modelLoc, colorLoc, { -0.7f, -0.335f, 2.35f },
            { 1.05f, 0.025f, 0.10f }, stopLineColor);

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
        // FOUR-DIRECTION TRAFFIC SIMULATION
        // ----------------------------------------------------

        updateQueue(eastboundCars, +1.0f, horizontalSignal == 2,
            eastStopLine, deltaTime, vehicleSpeed, minimumGap, roadLimit);
        updateQueue(westboundCars, -1.0f, horizontalSignal == 2,
            westStopLine, deltaTime, vehicleSpeed, minimumGap, roadLimit);
        updateQueue(northboundCars, +1.0f, verticalSignal == 2,
            northStopLine, deltaTime, vehicleSpeed, minimumGap, roadLimit);
        updateQueue(southboundCars, -1.0f, verticalSignal == 2,
            southStopLine, deltaTime, vehicleSpeed, minimumGap, roadLimit);

        // Four clearly assigned signal heads: one per incoming approach.
        // Each head is placed beside its own stop line and rotated so its
        // illuminated face points directly toward the approaching vehicles.
        constexpr float pi = 3.14159265359f;

        // Eastbound: cars travel +X, so this signal faces -X.
        drawTrafficLight(VAO, modelLoc, colorLoc, horizontalSignal,
            { -3.85f, 0.0f, -1.75f }, -0.5f * pi);

        // Westbound: cars travel -X, so this signal faces +X.
        drawTrafficLight(VAO, modelLoc, colorLoc, horizontalSignal,
            { 3.85f, 0.0f, 1.75f }, 0.5f * pi);

        // Northbound: cars travel +Z, so this signal faces -Z.
        drawTrafficLight(VAO, modelLoc, colorLoc, verticalSignal,
            { 1.75f, 0.0f, -3.85f }, pi);

        // Southbound: cars travel -Z, so this signal faces +Z.
        drawTrafficLight(VAO, modelLoc, colorLoc, verticalSignal,
            { -1.75f, 0.0f, 3.85f }, 0.0f);

        // Horizontal traffic travels straight through the intersection.
        // Turning is temporarily disabled until turning vehicles have
        // reserved exit lanes and conflict-free movement phases.
        for (std::size_t i = 0; i < eastboundCars.size(); ++i)
        {
            drawCar(VAO, modelLoc, colorLoc,
                { eastboundCars[i], -0.55f, -0.7f }, eastColors[i]);

            drawCar(VAO, modelLoc, colorLoc,
                { westboundCars[i], -0.55f, 0.7f }, westColors[i]);
        }

        // Vertical traffic: rotate the same car model by 90 degrees.
        for (std::size_t i = 0; i < northboundCars.size(); ++i)
        {
            drawCar(VAO, modelLoc, colorLoc,
                { 0.7f, -0.55f, northboundCars[i] },
                northColors[i], quarterTurn);
            drawCar(VAO, modelLoc, colorLoc,
                { -0.7f, -0.55f, southboundCars[i] },
                southColors[i], quarterTurn);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 13. Release OpenGL resources
    glDeleteProgram(shaderProgram);
    glDeleteBuffers(1, &VBO);
    glDeleteBuffers(1, &EBO);
    glDeleteVertexArrays(1, &VAO);

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
