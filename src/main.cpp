#include <iostream>
#include <sstream>
#include <string>
#include <cmath>
#include <algorithm>
#include <cstddef>
#include <vector>
#include <array>
#include <filesystem>


#include "VehicleModel.h"
#include "assets/VehicleAssets.h"
#include "ui/HUD.h"
#include "camera/Camera.h"
#include "rendering/ShaderUtils.h"
#include "traffic/TrafficSimulation.h"
#include "traffic/TrafficSignal.h"
#include "traffic/TrafficSpawner.h"
#include "rendering/PedestrianRenderer.h"
#include "rendering/PrimitiveMesh.h"
#include "rendering/StaticScene.h"
#include "rendering/Renderer.h"
#include "rendering/ShadowRenderer.h"
#include "input/InputController.h"
#include "application/Application.h"
#include "utils/AssetPaths.h"

using Renderer::normalMatrixLoc;
using Renderer::shadowCubeModels;
using Renderer::collectShadowCasters;
using Renderer::drawCube;
using Renderer::drawTrafficLight;
using Renderer::drawPedestrian;
using Renderer::drawPedestrianSignal;

#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
using TrafficSimulation::TrafficVehicle;
using TrafficSimulation::TurningVehicle;
using TrafficSimulation::updateQueue;
using TrafficSimulation::updateTurningVehicles;
using TrafficSimulation::axisIntersectionIsClear;
using TrafficSimulation::countWaitingCars;


int main()
{
    Application app;
    if (!app.initialize())
        return -1;

    GLFWwindow* window = app.window();
    Camera camera;
    camera.attach(window);


    std::cout << "OpenGL version: "
        << reinterpret_cast<const char*>(glGetString(GL_VERSION)) << '\n';


    // PrimitiveMesh owns the cube VAO/VBO/EBO used by scene geometry and shadow passes.
    PrimitiveMesh cubeMesh;
    if (!cubeMesh.initialize())
    {
        std::cerr << "Failed to initialize primitive cube mesh\n";
        app.shutdown();
        return -1;
    }
    const GLuint VAO = cubeMesh.vao();

    GLuint shaderProgram = 0;
    try
    {
        const std::string vertexCode = ShaderUtils::readShaderFile(AssetPaths::resolve("shaders/vertex.glsl").string());
        const std::string fragmentCode = ShaderUtils::readShaderFile(AssetPaths::resolve("shaders/fragment.glsl").string());
        shaderProgram = ShaderUtils::createShaderProgram(vertexCode.c_str(), fragmentCode.c_str());
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
    }

    if (!shaderProgram)
    {
        cubeMesh.shutdown();
        app.shutdown();
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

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

    camera.setInitialView(glm::vec3(19.0f, 17.0f, 22.0f));

    // VehicleAssets owns and loads all imported vehicle models.
    VehicleAssets vehicleAssets;
    const std::string modelDirectory =
        AssetPaths::resolve("assets/models/cars/Models/GLB format/").string() + "/";

    if (!vehicleAssets.load(modelDirectory))
    {
        glDeleteProgram(shaderProgram);
        cubeMesh.shutdown();
        app.shutdown();
        return -1;
    }

    // Keep readable references for the existing traffic and rendering code.
    VehicleModel& sedan = vehicleAssets.sedan();
    VehicleModel& suv = vehicleAssets.suv();
    VehicleModel& taxi = vehicleAssets.taxi();
    VehicleModel& ambulance = vehicleAssets.ambulance();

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

    float previousFrameTime = static_cast<float>(app.time());

    constexpr float detectionDistance = 8.0f;
    TrafficSignal::Controller signalController;

    // Live simulation analytics.
    int completedVehicles = 0;
    float totalCompletedWaitTime = 0.0f;
    float totalObservedQueueDelay = 0.0f;
    float titleRefreshElapsed = 0.0f;

    TrafficSpawner trafficSpawner;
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
    signalController.initialize(initialHorizontalDemand);

    InputController::Controller inputController;

    // Approximate world-space positions of the four streetlight bulbs.
    const glm::vec3 streetLightPositions[4] = {
        { -8.0f, 2.30f, -1.44f },
        { 8.0f, 2.30f,  1.44f },
        { -1.44f, 2.30f, 8.0f },
        { 1.44f, 2.30f, -8.0f }
    };

    ShadowRenderer shadowRenderer;
    if (!shadowRenderer.initialize(streetLightPositions))
    {
        std::cerr << "Warning: shadow rendering is unavailable; continuing without shadows.\n";
        shadowRenderer.shutdown();
    }

    // Keep capacity between frames; the maximum normal traffic count is modest.
    std::vector<ShadowVehiclePose> shadowVehiclePoses;
    shadowVehiclePoses.reserve(64);
    shadowCubeModels.reserve(256);

    int frameCount = 0;
    float currentFPS = 0.0f;
    double fpsLastTime = app.time();

    HUD hud;
    if (!hud.initialize())
    {
        std::cerr << "Warning: HUD initialization failed; continuing without the HUD.\n";
        hud.shutdown();
    }

    while (!app.shouldClose())
    {
        const InputController::State& inputState =
            inputController.update(window);

        const bool nightMode = inputState.nightMode;
        const float vehicleSpeed = inputState.vehicleSpeed;
        const int trafficDensity = inputState.trafficDensity;
        const bool densityControlEnabled = inputState.densityControlEnabled;

        if (nightMode)
            glClearColor(0.015f, 0.025f, 0.065f, 1.0f);
        else
            glClearColor(0.08f, 0.12f, 0.17f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(shaderProgram);

        int width = 0, height = 0;
        app.framebufferSize(width, height);

        const float currentFrameTime = static_cast<float>(app.time());
        const float deltaTime = std::min(
            currentFrameTime - previousFrameTime, 0.05f);
        previousFrameTime = currentFrameTime;

        // VehicleSpawner preserves the original initial traffic and gradually
        // adds vehicles only after the user selects a density level.
        trafficSpawner.update(
            deltaTime,
            densityControlEnabled,
            trafficDensity,
            vehicleAssets.models(),
            { &eastboundVehicles, &westboundVehicles,
              &northboundVehicles, &southboundVehicles },
            roadLimit,
            minimumGap);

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

        const TrafficSignal::State& signalState = signalController.update(
            deltaTime,
            horizontalDemand,
            verticalDemand,
            horizontalIntersectionClear,
            verticalIntersectionClear);

        const int phase = signalState.phase;
        const float phaseElapsed = signalState.phaseElapsed;
        const float currentPhaseDuration = signalState.currentPhaseDuration;
        const int horizontalSignal = signalState.horizontalSignal;
        const int verticalSignal = signalState.verticalSignal;
        const bool pedestrianWalk = signalState.pedestrianWalk;
        const float pedestrianProgress = signalState.pedestrianProgress;

        if (height == 0)
        {
            app.pollEvents();
            continue;
        }

        const glm::mat4 projection = camera.projectionMatrix(width, height);
        const glm::mat4 view = camera.viewMatrix();
        const glm::vec3 cameraPos = camera.position();

        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform3fv(viewPositionLoc, 1, glm::value_ptr(cameraPos));
        glUniform1i(nightModeLoc, nightMode ? 1 : 0);
        shadowRenderer.bindForMainPass(
            streetLightPositions, pointShadowMapLocs,
            lightSpaceMatrixLoc, shadowMapLoc, shadowsEnabledLoc,
            pointShadowLightPositionsLoc, pointShadowFarPlaneLoc,
            pointShadowsEnabledLoc, nightMode);

        shadowCubeModels.clear();
        shadowVehiclePoses.clear();

        for (int i = 0; i < 4; ++i)
        {
            if (streetLightPositionLoc[i] >= 0)
            {
                glUniform3fv(
                    streetLightPositionLoc[i], 1,
                    glm::value_ptr(streetLightPositions[i]));
            }
        }

        // Render the fixed city environment through its dedicated module.
        StaticScene::draw(VAO, modelLoc, colorLoc);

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

        // Render the traffic lights, pedestrian signals, and crossing animation.
        PedestrianRenderer::drawCrossings(
            VAO, modelLoc, colorLoc, horizontalSignal, verticalSignal,
            pedestrianWalk,
            pedestrianProgress, static_cast<float>(app.time()));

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
                    shadowRenderer.pointCubemaps(),
                    shadowRenderer.pointFarPlane(),
                    shadowRenderer.pointMapValid() && shadowRenderer.pointReady()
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

        // Shadow passes are managed independently from the scene/simulation.
        shadowRenderer.renderDirectional(
            VAO, width, height, shaderProgram,
            shadowCubeModels, shadowVehiclePoses);
        shadowRenderer.renderPoint(
            VAO, width, height, shaderProgram,
            shadowCubeModels, shadowVehiclePoses, nightMode);

        // Draw the 2D HUD after all 3D and shadow rendering is complete.
        const float averageCompletedWaitForHud = completedVehicles > 0
            ? totalCompletedWaitTime / static_cast<float>(completedVehicles)
            : 0.0f;
        const int totalVehiclesForHud = static_cast<int>(
            eastboundVehicles.size() + westboundVehicles.size() +
            northboundVehicles.size() + southboundVehicles.size() +
            turningVehicles.size());
        hud.render({
            width, height, currentFPS, nightMode, phase,
            std::max(0.0f, currentPhaseDuration - phaseElapsed),
            horizontalDemand, verticalDemand, totalVehiclesForHud,
            completedVehicles, averageCompletedWaitForHud,
            totalObservedQueueDelay, vehicleSpeed, trafficDensity
            });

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

            app.setTitle(title.str().c_str());
        }
        // Update FPS once every second
        frameCount++;

        const double currentTime = app.time();
        const double elapsedTime = currentTime - fpsLastTime;

        if (elapsedTime >= 1.0)
        {
            currentFPS = static_cast<float>(frameCount / elapsedTime);

            frameCount = 0;
            fpsLastTime = currentTime;
        }
        app.swapBuffers();
        app.pollEvents();
    }

    hud.shutdown();

    // Release all imported vehicle model resources before destroying the OpenGL context.
    vehicleAssets.shutdown();

    shadowRenderer.shutdown();
    glDeleteProgram(shaderProgram);
    cubeMesh.shutdown();

    app.shutdown();
    return 0;
}
