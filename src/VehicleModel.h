#pragma once

#include <memory>
#include <string>

#include <glm/glm.hpp>

class VehicleModel
{
public:
    VehicleModel();
    ~VehicleModel();

    VehicleModel(const VehicleModel&) = delete;
    VehicleModel& operator=(const VehicleModel&) = delete;

    bool load(const std::string& modelPath);
    void draw(
        const glm::vec3& position,
        float rotationY,
        const glm::mat4& view,
        const glm::mat4& projection,
        const glm::vec3& tint,
        bool nightMode,
        const glm::vec3(&streetLightPositions)[4],
        const unsigned int(&pointShadowCubemaps)[4],
        float pointShadowFarPlane,
        bool pointShadowsEnabled
    );
    void drawShadow(
        const glm::mat4& lightSpaceMatrix,
        const glm::vec3& position,
        float rotationY
    );
    void drawPointShadow(
        unsigned int pointShadowShader,
        const glm::mat4& shadowViewProjection,
        const glm::vec3& lightPosition,
        float farPlane,
        const glm::vec3& position,
        float rotationY
    );
    void shutdown();

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
