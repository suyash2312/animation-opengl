#include "ShadowRenderer.h"

#include <exception>
#include <iostream>
#include <string>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Renderer.h"
#include "../VehicleModel.h"
#include "ShaderUtils.h"
#include "../utils/AssetPaths.h"

bool ShadowRenderer::initialize(
    const glm::vec3(&streetLightPositions)[LightCount])
{
    for (int i = 0; i < LightCount; ++i)
        streetLightPositions_[i] = streetLightPositions[i];

    // Directional depth map: same 2048 x 2048 configuration as before.
    glGenFramebuffers(1, &shadowFramebuffer_);
    glGenTextures(1, &shadowDepthTexture_);
    glBindTexture(GL_TEXTURE_2D, shadowDepthTexture_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24,
        DirectionalResolution, DirectionalResolution, 0,
        GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const float border[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, border);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFramebuffer_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
        GL_TEXTURE_2D, shadowDepthTexture_, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    shadowFramebufferComplete_ =
        glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // Four 1024 x 1024 depth cubemaps, one for each streetlight.
    glGenFramebuffers(1, &pointShadowFramebuffer_);
    glGenTextures(LightCount, pointShadowCubemaps_.data());
    for (int light = 0; light < LightCount; ++light)
    {
        glBindTexture(GL_TEXTURE_CUBE_MAP, pointShadowCubemaps_[light]);
        for (unsigned int face = 0; face < 6; ++face)
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, 0,
                GL_DEPTH_COMPONENT24, PointResolution, PointResolution, 0,
                GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, pointShadowFramebuffer_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
        GL_TEXTURE_CUBE_MAP_POSITIVE_X, pointShadowCubemaps_[0], 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    pointShadowFramebufferComplete_ =
        glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    try
    {
        const std::string vertex = ShaderUtils::readShaderFile(AssetPaths::resolve("shaders/shadow_vertex.glsl").string());
        const std::string fragment = ShaderUtils::readShaderFile(AssetPaths::resolve("shaders/shadow_fragment.glsl").string());
        shadowShaderProgram_ = ShaderUtils::createShaderProgram(vertex.c_str(), fragment.c_str());
    }
    catch (const std::exception& error)
    {
        std::cerr << "Shadow shader unavailable: " << error.what() << '\n';
    }

    try
    {
        const std::string vertex = ShaderUtils::readShaderFile(AssetPaths::resolve("shaders/point_shadow_vertex.glsl").string());
        const std::string fragment = ShaderUtils::readShaderFile(AssetPaths::resolve("shaders/point_shadow_fragment.glsl").string());
        pointShadowShaderProgram_ = ShaderUtils::createShaderProgram(vertex.c_str(), fragment.c_str());
    }
    catch (const std::exception& error)
    {
        std::cerr << "Point-light shadow shader unavailable: " << error.what() << '\n';
    }

    const glm::vec3 lightDirection =
        glm::normalize(glm::vec3(-0.5f, 1.0f, 0.7f));
    const glm::mat4 lightView = glm::lookAt(
        lightDirection * 38.0f, glm::vec3(0.0f),
        glm::vec3(0.0f, 1.0f, 0.0f));
    const glm::mat4 lightProjection =
        glm::ortho(-23.0f, 23.0f, -23.0f, 23.0f, 1.0f, 85.0f);
    lightSpaceMatrix_ = lightProjection * lightView;

    const glm::mat4 pointProjection = glm::perspective(
        glm::radians(90.0f), 1.0f, PointNearPlane, PointFarPlane);
    const glm::vec3 directions[6] = {
        { 1.0f, 0.0f, 0.0f },{ -1.0f, 0.0f, 0.0f },
        { 0.0f, 1.0f, 0.0f },{ 0.0f, -1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f },{ 0.0f, 0.0f, -1.0f }
    };
    const glm::vec3 ups[6] = {
        { 0.0f, -1.0f, 0.0f },{ 0.0f, -1.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f },{ 0.0f, 0.0f, -1.0f },
        { 0.0f, -1.0f, 0.0f },{ 0.0f, -1.0f, 0.0f }
    };
    for (int light = 0; light < LightCount; ++light)
        for (int face = 0; face < 6; ++face)
        {
            const glm::mat4 view = glm::lookAt(
                streetLightPositions_[light],
                streetLightPositions_[light] + directions[face], ups[face]);
            pointShadowMatrices_[light][face] = pointProjection * view;
        }

    depthModelLoc_ = shadowShaderProgram_
        ? glGetUniformLocation(shadowShaderProgram_, "model") : -1;
    depthLightSpaceLoc_ = shadowShaderProgram_
        ? glGetUniformLocation(shadowShaderProgram_, "lightSpaceMatrix") : -1;
    pointDepthModelLoc_ = pointShadowShaderProgram_
        ? glGetUniformLocation(pointShadowShaderProgram_, "model") : -1;
    pointDepthViewProjectionLoc_ = pointShadowShaderProgram_
        ? glGetUniformLocation(pointShadowShaderProgram_, "shadowViewProjection") : -1;
    pointDepthLightPositionLoc_ = pointShadowShaderProgram_
        ? glGetUniformLocation(pointShadowShaderProgram_, "lightPosition") : -1;
    pointDepthFarPlaneLoc_ = pointShadowShaderProgram_
        ? glGetUniformLocation(pointShadowShaderProgram_, "farPlane") : -1;

    if (!directionalReady())
        std::cerr << "Warning: shadow mapping disabled (FBO/shader initialization failed).\n";
    if (!pointReady())
        std::cerr << "Warning: point-light shadows disabled (cubemap framebuffer/shader initialization failed).\n";

    return directionalReady() || pointReady();
}

void ShadowRenderer::bindForMainPass(
    const glm::vec3(&streetLightPositions)[LightCount],
    const GLint(&pointShadowMapLocations)[LightCount],
    GLint lightSpaceMatrixLocation, GLint shadowMapLocation,
    GLint shadowsEnabledLocation, GLint pointShadowLightPositionsLocation,
    GLint pointShadowFarPlaneLocation, GLint pointShadowsEnabledLocation,
    bool nightMode)
{
    if (lightSpaceMatrixLocation >= 0)
        glUniformMatrix4fv(lightSpaceMatrixLocation, 1, GL_FALSE,
            glm::value_ptr(lightSpaceMatrix_));
    if (shadowMapLocation >= 0) glUniform1i(shadowMapLocation, 1);
    if (shadowsEnabledLocation >= 0)
        glUniform1i(shadowsEnabledLocation, directionalReady() ? 1 : 0);

    for (int light = 0; light < LightCount; ++light)
    {
        glActiveTexture(GL_TEXTURE2 + light);
        glBindTexture(GL_TEXTURE_CUBE_MAP, pointShadowCubemaps_[light]);
        if (pointShadowMapLocations[light] >= 0)
            glUniform1i(pointShadowMapLocations[light], 2 + light);
    }
    if (pointShadowLightPositionsLocation >= 0)
        glUniform3fv(pointShadowLightPositionsLocation, LightCount,
            glm::value_ptr(streetLightPositions[0]));
    if (pointShadowFarPlaneLocation >= 0)
        glUniform1f(pointShadowFarPlaneLocation, PointFarPlane);
    if (pointShadowsEnabledLocation >= 0)
        glUniform1i(pointShadowsEnabledLocation,
            (nightMode && pointMapValid() && pointReady()) ? 1 : 0);
    glActiveTexture(GL_TEXTURE0);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, shadowDepthTexture_);
    glActiveTexture(GL_TEXTURE0);
}

void ShadowRenderer::renderDirectional(
    GLuint cubeVAO, int width, int height, GLuint mainShaderProgram,
    const std::vector<glm::mat4>& cubeCasters,
    const std::vector<ShadowVehiclePose>& vehiclePoses)
{
    if (!directionalReady()) return;

    Renderer::collectShadowCasters = false;
    glViewport(0, 0, DirectionalResolution, DirectionalResolution);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFramebuffer_);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glUseProgram(shadowShaderProgram_);
    if (depthLightSpaceLoc_ >= 0)
        glUniformMatrix4fv(depthLightSpaceLoc_, 1, GL_FALSE,
            glm::value_ptr(lightSpaceMatrix_));

    glBindVertexArray(cubeVAO);
    for (const glm::mat4& model : cubeCasters)
    {
        if (depthModelLoc_ >= 0)
            glUniformMatrix4fv(depthModelLoc_, 1, GL_FALSE, glm::value_ptr(model));
        glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
    }
    glBindVertexArray(0);

    for (const ShadowVehiclePose& pose : vehiclePoses)
        pose.model->drawShadow(lightSpaceMatrix_, pose.position, pose.rotationY);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glUseProgram(mainShaderProgram);
    Renderer::collectShadowCasters = true;
}

void ShadowRenderer::renderPoint(
    GLuint cubeVAO, int width, int height, GLuint mainShaderProgram,
    const std::vector<glm::mat4>& cubeCasters,
    const std::vector<ShadowVehiclePose>& vehiclePoses,
    bool nightMode)
{
    if (!nightMode || !pointReady()) return;

    // Unbind sampled cubemaps before attaching their faces to the depth FBO.
    for (int light = 0; light < LightCount; ++light)
    {
        glActiveTexture(GL_TEXTURE2 + light);
        glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    }
    glActiveTexture(GL_TEXTURE0);

    glViewport(0, 0, PointResolution, PointResolution);
    glBindFramebuffer(GL_FRAMEBUFFER, pointShadowFramebuffer_);
    glEnable(GL_DEPTH_TEST);
    glUseProgram(pointShadowShaderProgram_);
    if (pointDepthFarPlaneLoc_ >= 0)
        glUniform1f(pointDepthFarPlaneLoc_, PointFarPlane);
    glBindVertexArray(cubeVAO);

    for (int light = 0; light < LightCount; ++light)
    {
        const glm::vec3& lightPosition = streetLightPositions_[light];
        if (pointDepthLightPositionLoc_ >= 0)
            glUniform3fv(pointDepthLightPositionLoc_, 1, glm::value_ptr(lightPosition));

        for (int face = 0; face < 6; ++face)
        {
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                GL_TEXTURE_CUBE_MAP_POSITIVE_X + face,
                pointShadowCubemaps_[light], 0);
            glClear(GL_DEPTH_BUFFER_BIT);
            const glm::mat4& matrix = pointShadowMatrices_[light][face];
            if (pointDepthViewProjectionLoc_ >= 0)
                glUniformMatrix4fv(pointDepthViewProjectionLoc_, 1, GL_FALSE,
                    glm::value_ptr(matrix));

            for (const glm::mat4& model : cubeCasters)
            {
                if (pointDepthModelLoc_ >= 0)
                    glUniformMatrix4fv(pointDepthModelLoc_, 1, GL_FALSE,
                        glm::value_ptr(model));
                glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_INT, nullptr);
            }
            for (const ShadowVehiclePose& pose : vehiclePoses)
                pose.model->drawPointShadow(pointShadowShaderProgram_, matrix,
                    lightPosition, PointFarPlane, pose.position, pose.rotationY);
        }
    }

    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, width, height);
    glUseProgram(mainShaderProgram);
    pointShadowMapValid_ = true;
}

void ShadowRenderer::shutdown()
{
    if (pointShadowShaderProgram_) glDeleteProgram(pointShadowShaderProgram_);
    glDeleteTextures(LightCount, pointShadowCubemaps_.data());
    if (pointShadowFramebuffer_) glDeleteFramebuffers(1, &pointShadowFramebuffer_);
    if (shadowShaderProgram_) glDeleteProgram(shadowShaderProgram_);
    if (shadowDepthTexture_) glDeleteTextures(1, &shadowDepthTexture_);
    if (shadowFramebuffer_) glDeleteFramebuffers(1, &shadowFramebuffer_);

    pointShadowShaderProgram_ = shadowShaderProgram_ = 0;
    pointShadowFramebuffer_ = shadowFramebuffer_ = 0;
    pointShadowCubemaps_.fill(0);
    shadowDepthTexture_ = 0;
}
