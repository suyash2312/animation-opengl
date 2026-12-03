#pragma once

#include <array>
#include <vector>

#include <glad/gl.h>
#include <glm/glm.hpp>

class VehicleModel;

struct ShadowVehiclePose
{
    VehicleModel* model = nullptr;
    glm::vec3 position{ 0.0f };
    float rotationY = 0.0f;
};

class ShadowRenderer
{
public:
    static constexpr int LightCount = 4;
    static constexpr float PointFarPlane = 40.0f;

    bool initialize(const glm::vec3(&streetLightPositions)[LightCount]);
    void bindForMainPass(
        const glm::vec3(&streetLightPositions)[LightCount],
        const GLint(&pointShadowMapLocations)[LightCount],
        GLint lightSpaceMatrixLocation,
        GLint shadowMapLocation,
        GLint shadowsEnabledLocation,
        GLint pointShadowLightPositionsLocation,
        GLint pointShadowFarPlaneLocation,
        GLint pointShadowsEnabledLocation,
        bool nightMode);

    void renderDirectional(
        GLuint cubeVAO, int width, int height, GLuint mainShaderProgram,
        const std::vector<glm::mat4>& cubeCasters,
        const std::vector<ShadowVehiclePose>& vehiclePoses);

    void renderPoint(
        GLuint cubeVAO, int width, int height, GLuint mainShaderProgram,
        const std::vector<glm::mat4>& cubeCasters,
        const std::vector<ShadowVehiclePose>& vehiclePoses,
        bool nightMode);

    GLuint directionalDepthTexture() const { return shadowDepthTexture_; }
    const GLuint* pointCubemaps() const { return pointShadowCubemaps_.data(); }
    const glm::mat4& lightSpaceMatrix() const { return lightSpaceMatrix_; }
    float pointFarPlane() const { return PointFarPlane; }
    bool directionalReady() const { return shadowFramebufferComplete_ && shadowShaderProgram_ != 0; }
    bool pointReady() const { return pointShadowFramebufferComplete_ && pointShadowShaderProgram_ != 0; }
    bool pointMapValid() const { return pointShadowMapValid_; }
    void shutdown();

private:
    static constexpr GLsizei DirectionalResolution = 2048;
    static constexpr GLsizei PointResolution = 1024;
    static constexpr float PointNearPlane = 0.1f;

    GLuint shadowFramebuffer_ = 0;
    GLuint shadowDepthTexture_ = 0;
    GLuint pointShadowFramebuffer_ = 0;
    std::array<GLuint, LightCount> pointShadowCubemaps_{};
    GLuint shadowShaderProgram_ = 0;
    GLuint pointShadowShaderProgram_ = 0;

    GLint depthModelLoc_ = -1;
    GLint depthLightSpaceLoc_ = -1;
    GLint pointDepthModelLoc_ = -1;
    GLint pointDepthViewProjectionLoc_ = -1;
    GLint pointDepthLightPositionLoc_ = -1;
    GLint pointDepthFarPlaneLoc_ = -1;

    bool shadowFramebufferComplete_ = false;
    bool pointShadowFramebufferComplete_ = false;
    bool pointShadowMapValid_ = false;

    glm::mat4 lightSpaceMatrix_{ 1.0f };
    glm::mat4 pointShadowMatrices_[LightCount][6]{};
    std::array<glm::vec3, LightCount> streetLightPositions_{};
};
