
#include "VehicleModel.h"

#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace
{
    struct Vertex
    {
        glm::vec3 position;
        glm::vec3 normal;
        glm::vec2 uv;
    };

    struct GpuMesh
    {
        GLuint vao = 0;
        GLuint vbo = 0;
        GLuint ebo = 0;
        GLsizei indexCount = 0;
        GLuint texture = 0;
        bool hasTexture = false;
        glm::vec3 baseColor{ 1.0f };
    };

    const char* vehicleVertexShader = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec3 worldPosition;
out vec3 worldNormal;
out vec2 uv;

void main()
{
    vec4 world = model * vec4(aPosition, 1.0);
    worldPosition = world.xyz;
    worldNormal = mat3(transpose(inverse(model))) * aNormal;
    uv = aUV;
    gl_Position = projection * view * world;
}
)GLSL";

    const char* vehicleFragmentShader = R"GLSL(
#version 330 core

in vec3 worldPosition;
in vec3 worldNormal;
in vec2 uv;

uniform sampler2D diffuseTexture;
uniform bool hasTexture;
uniform vec3 baseColor;
uniform vec3 tint;

uniform vec3 lightPosition;
uniform bool nightMode;
uniform vec3 streetLightPositions[4];
uniform samplerCube pointShadowMap0;
uniform samplerCube pointShadowMap1;
uniform samplerCube pointShadowMap2;
uniform samplerCube pointShadowMap3;
uniform vec3 pointShadowLightPositions[4];
uniform float pointShadowFarPlane;
uniform bool pointShadowsEnabled;
out vec4 FragColor;

float calculatePointShadow(vec3 fragPos, int lightIndex)
{
    if (!pointShadowsEnabled)
        return 0.0;

    vec3 fragToLight = fragPos - pointShadowLightPositions[lightIndex];
    float currentDepth = length(fragToLight);

    // Select explicit sampler uniforms for GLSL 330 compatibility.
    float closestDepth = 1.0;
    if (lightIndex == 0)
        closestDepth = texture(pointShadowMap0, fragToLight).r;
    else if (lightIndex == 1)
        closestDepth = texture(pointShadowMap1, fragToLight).r;
    else if (lightIndex == 2)
        closestDepth = texture(pointShadowMap2, fragToLight).r;
    else
        closestDepth = texture(pointShadowMap3, fragToLight).r;

    closestDepth *= pointShadowFarPlane;
    const float bias = 0.15;
    return (currentDepth - bias > closestDepth) ? 1.0 : 0.0;
}
void main()
{
    vec3 albedo = baseColor;

    if (hasTexture)
        albedo *= texture(diffuseTexture, uv).rgb;

    albedo *= tint;

    vec3 N = normalize(worldNormal);
    vec3 V = normalize(vec3(19.0, 17.0, 22.0) - worldPosition);

    // Daytime lighting
    vec3 L = normalize(lightPosition - worldPosition);
    float diffuse = max(dot(N, L), 0.0);

    vec3 H = normalize(L + V);
    float specular = pow(max(dot(N, H), 0.0), 32.0) * 0.22;

    vec3 lighting = albedo * (0.30 + 0.75 * diffuse)
                  + vec3(specular);

    // Additional streetlight illumination at night
    if (nightMode)
    {
        vec3 pointLighting = vec3(0.0);

        for (int i = 0; i < 4; i++)
        {
            vec3 toLight = streetLightPositions[i] - worldPosition;

            float distanceToLight = length(toLight);
            vec3 lightDir = normalize(toLight);

            float attenuation = 1.0 /
    (1.0 + 0.065 * distanceToLight
         + 0.018 * distanceToLight * distanceToLight);

            float diffuseStrength = max(dot(N, lightDir), 0.0);

            vec3 halfwayDir = normalize(lightDir + V);

            float specularStrength =
                pow(max(dot(N, halfwayDir), 0.0), 32.0) * 0.22;

float visibility =
    1.0 - calculatePointShadow(worldPosition, i);

pointLighting +=
    visibility *
    1.25 *
    (albedo * diffuseStrength + vec3(specularStrength))
    * attenuation;
        }

        lighting = albedo * 0.12 + pointLighting;
    }

    FragColor = vec4(lighting, 1.0);
}
)GLSL";

    const char* vehicleShadowVertexShader = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPosition;
uniform mat4 model;
uniform mat4 lightSpaceMatrix;
void main()
{
    gl_Position = lightSpaceMatrix * model * vec4(aPosition, 1.0);
}
)GLSL";

    const char* vehicleShadowFragmentShader = R"GLSL(
#version 330 core
void main() { }
)GLSL";

    const char* headlightVertexShader = R"GLSL(
#version 330 core
layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec4 aColor;

uniform mat4 view;
uniform mat4 projection;

out vec4 vertexColor;

void main()
{
    vertexColor = aColor;
    gl_Position = projection * view * vec4(aPosition, 1.0);
}
)GLSL";

    const char* headlightFragmentShader = R"GLSL(
#version 330 core
in vec4 vertexColor;
out vec4 FragColor;

void main()
{
    FragColor = vertexColor;
}
)GLSL";

    struct HeadlightVertex
    {
        glm::vec3 position;
        glm::vec4 color;
    };

    GLuint compile(GLenum type, const char* source)
    {
        GLuint shader = glCreateShader(type);
        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);

        GLint ok = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);

        if (!ok)
        {
            char log[2048]{};
            glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
            std::cerr << "Vehicle shader compilation failed:\n"
                << log << '\n';

            glDeleteShader(shader);
            return 0;
        }

        return shader;
    }

    GLuint makeProgramFromSources(
        const char* vertexSource,
        const char* fragmentSource)
    {
        GLuint vs = compile(GL_VERTEX_SHADER, vertexSource);
        GLuint fs = compile(GL_FRAGMENT_SHADER, fragmentSource);

        if (!vs || !fs)
        {
            if (vs) glDeleteShader(vs);
            if (fs) glDeleteShader(fs);
            return 0;
        }

        GLuint program = glCreateProgram();
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);

        GLint ok = GL_FALSE;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);

        if (!ok)
        {
            char log[2048]{};
            glGetProgramInfoLog(program, sizeof(log), nullptr, log);

            std::cerr << "Vehicle shader link failed:\n"
                << log << '\n';

            glDeleteProgram(program);
            program = 0;
        }

        glDeleteShader(vs);
        glDeleteShader(fs);

        return program;
    }

    GLuint makeProgram()
    {
        return makeProgramFromSources(
            vehicleVertexShader,
            vehicleFragmentShader);
    }

    glm::mat4 toGlm(const aiMatrix4x4& m)
    {
        return glm::mat4(
            m.a1, m.b1, m.c1, m.d1,
            m.a2, m.b2, m.c2, m.d2,
            m.a3, m.b3, m.c3, m.d3,
            m.a4, m.b4, m.c4, m.d4);
    }

    GLuint loadTexture(const std::filesystem::path& path)
    {
        int width = 0;
        int height = 0;
        int channels = 0;

        stbi_uc* pixels = stbi_load(
            path.string().c_str(),
            &width,
            &height,
            &channels,
            0);

        if (!pixels)
        {
            std::cerr << "Could not load vehicle texture: "
                << path.string() << '\n';
            return 0;
        }

        GLenum format =
            channels == 4 ? GL_RGBA :
            channels == 3 ? GL_RGB :
            GL_RED;

        GLuint texture = 0;

        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);

        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            format,
            width,
            height,
            0,
            format,
            GL_UNSIGNED_BYTE,
            pixels);

        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,
            GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,
            GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,
            GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(pixels);

        return texture;
    }

    void destroyMesh(GpuMesh& mesh)
    {
        if (mesh.texture)
            glDeleteTextures(1, &mesh.texture);

        if (mesh.ebo)
            glDeleteBuffers(1, &mesh.ebo);

        if (mesh.vbo)
            glDeleteBuffers(1, &mesh.vbo);

        if (mesh.vao)
            glDeleteVertexArrays(1, &mesh.vao);

        mesh = {};
    }
}

struct VehicleModel::Impl
{
    Assimp::Importer importer;
    const aiScene* scene = nullptr;

    std::vector<GpuMesh> meshes;

    GLuint shader = 0;
    GLuint shadowShader = 0;
    // Cached uniform locations for the vehicle shader
    struct VehicleUniforms
    {
        GLint model = -1;
        GLint view = -1;
        GLint projection = -1;

        GLint baseColor = -1;
        GLint tint = -1;
        GLint hasTexture = -1;
        GLint diffuseTexture = -1;

        GLint lightPosition = -1;
        GLint nightMode = -1;

        GLint streetLightPositions[4] = { -1, -1, -1, -1 };

        GLint pointShadowMaps[4] = { -1, -1, -1, -1 };
        GLint pointShadowLightPositions = -1;
        GLint pointShadowFarPlane = -1;
        GLint pointShadowsEnabled = -1;
    };

    VehicleUniforms uniforms;


    GLuint headlightShader = 0;
    GLuint headlightVao = 0;
    GLuint headlightVbo = 0;

    struct ShadowUniforms
    {
        GLint model = -1;
        GLint lightSpaceMatrix = -1;
    } shadowUniforms;

    struct HeadlightUniforms
    {
        GLint view = -1;
        GLint projection = -1;
    } headlightUniforms;

    struct PointShadowUniforms
    {
        GLuint program = 0;
        GLint model = -1;
        GLint shadowViewProjection = -1;
        GLint lightPosition = -1;
        GLint farPlane = -1;
    } pointShadowUniforms;

    std::vector<HeadlightVertex> headlightVertices;

    glm::vec3 center{ 0.0f };

    float minimumY = 0.0f;
    float scale = 1.0f;

    bool loaded = false;

    void cacheUniformLocations()
    {
        uniforms.model =
            glGetUniformLocation(shader, "model");

        uniforms.view =
            glGetUniformLocation(shader, "view");

        uniforms.projection =
            glGetUniformLocation(shader, "projection");

        uniforms.baseColor =
            glGetUniformLocation(shader, "baseColor");

        uniforms.tint =
            glGetUniformLocation(shader, "tint");

        uniforms.hasTexture =
            glGetUniformLocation(shader, "hasTexture");

        uniforms.diffuseTexture =
            glGetUniformLocation(shader, "diffuseTexture");

        uniforms.lightPosition =
            glGetUniformLocation(shader, "lightPosition");

        uniforms.nightMode =
            glGetUniformLocation(shader, "nightMode");

        for (int i = 0; i < 4; ++i)
        {
            const std::string name =
                "streetLightPositions[" + std::to_string(i) + "]";

            uniforms.streetLightPositions[i] =
                glGetUniformLocation(shader, name.c_str());
        }

        uniforms.pointShadowMaps[0] =
            glGetUniformLocation(shader, "pointShadowMap0");

        uniforms.pointShadowMaps[1] =
            glGetUniformLocation(shader, "pointShadowMap1");

        uniforms.pointShadowMaps[2] =
            glGetUniformLocation(shader, "pointShadowMap2");

        uniforms.pointShadowMaps[3] =
            glGetUniformLocation(shader, "pointShadowMap3");

        uniforms.pointShadowLightPositions =
            glGetUniformLocation(shader, "pointShadowLightPositions[0]");

        uniforms.pointShadowFarPlane =
            glGetUniformLocation(shader, "pointShadowFarPlane");

        uniforms.pointShadowsEnabled =
            glGetUniformLocation(shader, "pointShadowsEnabled");
    }

    void cacheShadowUniformLocations()
    {
        shadowUniforms.model =
            glGetUniformLocation(shadowShader, "model");
        shadowUniforms.lightSpaceMatrix =
            glGetUniformLocation(shadowShader, "lightSpaceMatrix");
    }

    void cachePointShadowUniformLocations(GLuint program)
    {
        if (pointShadowUniforms.program == program)
            return;

        pointShadowUniforms.program = program;
        pointShadowUniforms.model =
            glGetUniformLocation(program, "model");
        pointShadowUniforms.shadowViewProjection =
            glGetUniformLocation(program, "shadowViewProjection");
        pointShadowUniforms.lightPosition =
            glGetUniformLocation(program, "lightPosition");
        pointShadowUniforms.farPlane =
            glGetUniformLocation(program, "farPlane");
    }

    void cleanup()
    {
        for (auto& mesh : meshes)
            destroyMesh(mesh);

        meshes.clear();

        if (shader)
        {
            glDeleteProgram(shader);
            shader = 0;
        }
        if (shadowShader)
        {
            glDeleteProgram(shadowShader);
            shadowShader = 0;
        }

        if (headlightShader)
        {
            glDeleteProgram(headlightShader);
            headlightShader = 0;
        }

        if (headlightVbo)
        {
            glDeleteBuffers(1, &headlightVbo);
            headlightVbo = 0;
        }

        if (headlightVao)
        {
            glDeleteVertexArrays(1, &headlightVao);
            headlightVao = 0;
        }

        scene = nullptr;
        loaded = false;
        uniforms = {};
        shadowUniforms = {};
        headlightUniforms = {};
        pointShadowUniforms = {};
        headlightVertices.clear();
    }

    void uploadScene(const std::filesystem::path& modelDirectory)
    {
        meshes.resize(scene->mNumMeshes);

        for (unsigned int meshIndex = 0;
            meshIndex < scene->mNumMeshes;
            ++meshIndex)
        {
            const aiMesh* source = scene->mMeshes[meshIndex];
            GpuMesh& target = meshes[meshIndex];

            std::vector<Vertex> vertices;
            vertices.reserve(source->mNumVertices);

            for (unsigned int i = 0;
                i < source->mNumVertices;
                ++i)
            {
                Vertex v{};

                v.position = {
                    source->mVertices[i].x,
                    source->mVertices[i].y,
                    source->mVertices[i].z
                };

                if (source->HasNormals())
                {
                    v.normal = {
                        source->mNormals[i].x,
                        source->mNormals[i].y,
                        source->mNormals[i].z
                    };
                }
                else
                {
                    v.normal = { 0.0f, 1.0f, 0.0f };
                }

                if (source->HasTextureCoords(0))
                {
                    v.uv = {
                        source->mTextureCoords[0][i].x,
                        source->mTextureCoords[0][i].y
                    };
                }

                vertices.push_back(v);
            }

            std::vector<unsigned int> indices;

            for (unsigned int f = 0;
                f < source->mNumFaces;
                ++f)
            {
                const aiFace& face = source->mFaces[f];

                for (unsigned int j = 0;
                    j < face.mNumIndices;
                    ++j)
                {
                    indices.push_back(face.mIndices[j]);
                }
            }

            target.indexCount =
                static_cast<GLsizei>(indices.size());

            glGenVertexArrays(1, &target.vao);
            glGenBuffers(1, &target.vbo);
            glGenBuffers(1, &target.ebo);

            glBindVertexArray(target.vao);

            glBindBuffer(GL_ARRAY_BUFFER, target.vbo);

            glBufferData(
                GL_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(
                    vertices.size() * sizeof(Vertex)),
                vertices.data(),
                GL_STATIC_DRAW);

            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, target.ebo);

            glBufferData(
                GL_ELEMENT_ARRAY_BUFFER,
                static_cast<GLsizeiptr>(
                    indices.size() * sizeof(unsigned int)),
                indices.data(),
                GL_STATIC_DRAW);

            glVertexAttribPointer(
                0, 3, GL_FLOAT, GL_FALSE,
                sizeof(Vertex),
                reinterpret_cast<void*>(
                    offsetof(Vertex, position)));

            glEnableVertexAttribArray(0);

            glVertexAttribPointer(
                1, 3, GL_FLOAT, GL_FALSE,
                sizeof(Vertex),
                reinterpret_cast<void*>(
                    offsetof(Vertex, normal)));

            glEnableVertexAttribArray(1);

            glVertexAttribPointer(
                2, 2, GL_FLOAT, GL_FALSE,
                sizeof(Vertex),
                reinterpret_cast<void*>(
                    offsetof(Vertex, uv)));

            glEnableVertexAttribArray(2);

            glBindVertexArray(0);

            if (source->mMaterialIndex < scene->mNumMaterials)
            {
                const aiMaterial* material =
                    scene->mMaterials[source->mMaterialIndex];

                aiColor4D diffuse;

                if (aiGetMaterialColor(
                    material,
                    AI_MATKEY_BASE_COLOR,
                    &diffuse) == AI_SUCCESS ||
                    aiGetMaterialColor(
                        material,
                        AI_MATKEY_COLOR_DIFFUSE,
                        &diffuse) == AI_SUCCESS)
                {
                    target.baseColor = {
                        diffuse.r,
                        diffuse.g,
                        diffuse.b
                    };
                }

                aiString texturePath;

                aiReturn found = material->GetTexture(
                    aiTextureType_BASE_COLOR,
                    0,
                    &texturePath);

                if (found != AI_SUCCESS)
                {
                    found = material->GetTexture(
                        aiTextureType_DIFFUSE,
                        0,
                        &texturePath);
                }

                if (found == AI_SUCCESS &&
                    texturePath.length > 0)
                {
                    std::filesystem::path relative(
                        texturePath.C_Str());

                    if (relative.is_absolute())
                        target.texture = loadTexture(relative);
                    else
                        target.texture =
                        loadTexture(modelDirectory / relative);

                    target.hasTexture = target.texture != 0;
                }
            }
        }
    }

    void calculateBounds(
        const aiNode* node,
        const glm::mat4& parent,
        glm::vec3& minPoint,
        glm::vec3& maxPoint)
    {
        const glm::mat4 transform =
            parent * toGlm(node->mTransformation);

        for (unsigned int i = 0;
            i < node->mNumMeshes;
            ++i)
        {
            const aiMesh* mesh =
                scene->mMeshes[node->mMeshes[i]];

            for (unsigned int v = 0;
                v < mesh->mNumVertices;
                ++v)
            {
                glm::vec4 p = transform * glm::vec4(
                    mesh->mVertices[v].x,
                    mesh->mVertices[v].y,
                    mesh->mVertices[v].z,
                    1.0f);

                minPoint = glm::min(
                    minPoint,
                    glm::vec3(p));

                maxPoint = glm::max(
                    maxPoint,
                    glm::vec3(p));
            }
        }

        for (unsigned int i = 0;
            i < node->mNumChildren;
            ++i)
        {
            calculateBounds(
                node->mChildren[i],
                transform,
                minPoint,
                maxPoint);
        }
    }

    bool initializeHeadlights()
    {
        headlightShader = makeProgramFromSources(
            headlightVertexShader,
            headlightFragmentShader);

        if (!headlightShader)
            return false;

        headlightUniforms.view =
            glGetUniformLocation(headlightShader, "view");
        headlightUniforms.projection =
            glGetUniformLocation(headlightShader, "projection");

        headlightVertices.reserve(36);

        glGenVertexArrays(1, &headlightVao);
        glGenBuffers(1, &headlightVbo);

        glBindVertexArray(headlightVao);
        glBindBuffer(GL_ARRAY_BUFFER, headlightVbo);

        glBufferData(
            GL_ARRAY_BUFFER,
            0,
            nullptr,
            GL_DYNAMIC_DRAW);

        glVertexAttribPointer(
            0, 3, GL_FLOAT, GL_FALSE,
            sizeof(HeadlightVertex),
            reinterpret_cast<void*>(
                offsetof(HeadlightVertex, position)));

        glEnableVertexAttribArray(0);

        glVertexAttribPointer(
            1, 4, GL_FLOAT, GL_FALSE,
            sizeof(HeadlightVertex),
            reinterpret_cast<void*>(
                offsetof(HeadlightVertex, color)));

        glEnableVertexAttribArray(1);

        glBindVertexArray(0);

        return true;
    }

    void drawHeadlights(
        const glm::vec3& position,
        float rotationY,
        const glm::mat4& view,
        const glm::mat4& projection)
    {
        if (!headlightShader ||
            !headlightVao ||
            !headlightVbo)
        {
            return;
        }

        const glm::vec3 forward = glm::normalize(
            glm::vec3(
                std::sin(rotationY),
                0.0f,
                std::cos(rotationY)));

        const glm::vec3 right = glm::normalize(
            glm::vec3(
                std::cos(rotationY),
                0.0f,
                -std::sin(rotationY)));

        const float roadY = position.y + 0.025f;

        const glm::vec3 roadOrigin(
            position.x,
            roadY,
            position.z);

        headlightVertices.clear();
        auto& vertices = headlightVertices;

        auto addTriangle =
            [&vertices](
                const glm::vec3& a,
                const glm::vec4& ca,
                const glm::vec3& b,
                const glm::vec4& cb,
                const glm::vec3& c,
                const glm::vec4& cc)
            {
                vertices.push_back({ a, ca });
                vertices.push_back({ b, cb });
                vertices.push_back({ c, cc });
            };

        // Road beams: brighter near the vehicle and fading farther away.
        for (float side : { -1.0f, 1.0f })
        {
            const glm::vec3 start =
                roadOrigin +
                forward * 1.02f +
                right * (side * 0.36f);

            const glm::vec3 nearLeft =
                start - right * 0.075f;

            const glm::vec3 nearRight =
                start + right * 0.075f;

            const glm::vec3 farLeft =
                start + forward * 4.2f -
                right * 0.82f;

            const glm::vec3 farRight =
                start + forward * 4.2f +
                right * 0.82f;

            // Increased brightness.
            const glm::vec4 bright(
                1.0f, 0.92f, 0.72f, 0.42f);

            const glm::vec4 faint(
                1.0f, 0.88f, 0.62f, 0.055f);

            addTriangle(
                nearLeft, bright,
                farLeft, faint,
                farRight, faint);

            addTriangle(
                nearLeft, bright,
                farRight, faint,
                nearRight, bright);
        }

        // Bright white-yellow headlight lenses.
        for (float side : { -1.0f, 1.0f })
        {
            const glm::vec3 center =
                position +
                forward * 1.015f +
                right * (side * 0.39f) +
                glm::vec3(0.0f, 0.39f, 0.0f);

            const glm::vec3 horizontal =
                right * 0.075f;

            const glm::vec3 vertical(
                0.0f, 0.055f, 0.0f);

            const glm::vec4 lensColor(
                1.0f, 0.97f, 0.82f, 1.0f);

            addTriangle(
                center - horizontal - vertical,
                lensColor,
                center + horizontal - vertical,
                lensColor,
                center + horizontal + vertical,
                lensColor);

            addTriangle(
                center - horizontal - vertical,
                lensColor,
                center + horizontal + vertical,
                lensColor,
                center - horizontal + vertical,
                lensColor);
        }

        glUseProgram(headlightShader);

        glUniformMatrix4fv(
            headlightUniforms.view,
            1,
            GL_FALSE,
            glm::value_ptr(view));

        glUniformMatrix4fv(
            headlightUniforms.projection,
            1,
            GL_FALSE,
            glm::value_ptr(projection));

        glBindVertexArray(headlightVao);
        glBindBuffer(GL_ARRAY_BUFFER, headlightVbo);

        glBufferData(
            GL_ARRAY_BUFFER,
            static_cast<GLsizeiptr>(
                vertices.size() * sizeof(HeadlightVertex)),
            vertices.data(),
            GL_DYNAMIC_DRAW);

        // Preserve the previous OpenGL blending and depth-write states.
        const GLboolean blendWasEnabled =
            glIsEnabled(GL_BLEND);

        GLboolean oldDepthMask = GL_TRUE;

        GLint oldBlendSrcRGB = GL_ONE;
        GLint oldBlendDstRGB = GL_ZERO;

        glGetBooleanv(
            GL_DEPTH_WRITEMASK,
            &oldDepthMask);

        glGetIntegerv(
            GL_BLEND_SRC_RGB,
            &oldBlendSrcRGB);

        glGetIntegerv(
            GL_BLEND_DST_RGB,
            &oldBlendDstRGB);

        glEnable(GL_BLEND);

        glBlendFunc(
            GL_SRC_ALPHA,
            GL_ONE_MINUS_SRC_ALPHA);

        glDepthMask(GL_FALSE);

        glDrawArrays(
            GL_TRIANGLES,
            0,
            static_cast<GLsizei>(vertices.size()));

        glDepthMask(oldDepthMask);

        glBlendFunc(
            oldBlendSrcRGB,
            oldBlendDstRGB);

        if (!blendWasEnabled)
            glDisable(GL_BLEND);

        glBindVertexArray(0);
    }

    void drawNode(
        const aiNode* node,
        const glm::mat4& parent,
        const glm::mat4& normalization,
        const glm::vec3& tint,
        const glm::mat4& world)
    {
        const glm::mat4 global =
            parent * toGlm(node->mTransformation);



        for (unsigned int i = 0;
            i < node->mNumMeshes;
            ++i)
        {
            const GpuMesh& mesh =
                meshes[node->mMeshes[i]];

            const glm::mat4 model =
                world * normalization * global;

            glUniformMatrix4fv(
                uniforms.model,
                1,
                GL_FALSE,
                glm::value_ptr(model));

            glUniform3fv(
                uniforms.baseColor,
                1,
                glm::value_ptr(mesh.baseColor));

            glUniform3fv(
                uniforms.tint,
                1,
                glm::value_ptr(tint));

            glUniform1i(
                uniforms.hasTexture,
                mesh.hasTexture ? GL_TRUE : GL_FALSE);

            glUniform1i(uniforms.diffuseTexture, 0);

            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, mesh.texture);

            glBindVertexArray(mesh.vao);

            glDrawElements(
                GL_TRIANGLES,
                mesh.indexCount,
                GL_UNSIGNED_INT,
                nullptr);
        }

        for (unsigned int i = 0;
            i < node->mNumChildren;
            ++i)
        {
            drawNode(
                node->mChildren[i],
                global,
                normalization,
                tint,
                world);
        }
    }
    void drawShadowNode(
        const aiNode* node,
        const glm::mat4& parent,
        const glm::mat4& normalization,
        const glm::mat4& world,
        GLint modelLocation)
    {
        const glm::mat4 global =
            parent * toGlm(node->mTransformation);


        // Draw every mesh attached to this node.
        for (unsigned int i = 0; i < node->mNumMeshes; ++i)
        {
            const GpuMesh& mesh =
                meshes[node->mMeshes[i]];

            const glm::mat4 model =
                world * normalization * global;

            glUniformMatrix4fv(
                modelLocation,
                1,
                GL_FALSE,
                glm::value_ptr(model));

            glBindVertexArray(mesh.vao);

            glDrawElements(
                GL_TRIANGLES,
                mesh.indexCount,
                GL_UNSIGNED_INT,
                nullptr);
        }

        // Recursively process child nodes.
        for (unsigned int i = 0; i < node->mNumChildren; ++i)
        {
            drawShadowNode(
                node->mChildren[i],
                global,
                normalization,
                world,
                modelLocation);
        }
    }
    void drawPointShadowNode(
        const aiNode* node,
        const glm::mat4& parent,
        const glm::mat4& normalization,
        const glm::mat4& world,
        GLint modelLocation)
    {
        const glm::mat4 global =
            parent * toGlm(node->mTransformation);

        for (unsigned int i = 0; i < node->mNumMeshes; ++i)
        {
            const GpuMesh& mesh =
                meshes[node->mMeshes[i]];

            const glm::mat4 model =
                world * normalization * global;

            glUniformMatrix4fv(
                modelLocation,
                1,
                GL_FALSE,
                glm::value_ptr(model));

            glBindVertexArray(mesh.vao);

            glDrawElements(
                GL_TRIANGLES,
                mesh.indexCount,
                GL_UNSIGNED_INT,
                nullptr);
        }

        for (unsigned int i = 0; i < node->mNumChildren; ++i)
        {
            drawPointShadowNode(
                node->mChildren[i],
                global,
                normalization,
                world,
                modelLocation);
        }
    }
};

VehicleModel::VehicleModel()
    : impl_(std::make_unique<Impl>())
{
}

VehicleModel::~VehicleModel()
{
    shutdown();
}

bool VehicleModel::load(const std::string& modelPath)
{
    if (!impl_)
        impl_ = std::make_unique<Impl>();

    impl_->cleanup();

    impl_->scene = impl_->importer.ReadFile(
        modelPath,
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_GenSmoothNormals |
        aiProcess_ImproveCacheLocality);

    if (!impl_->scene ||
        !impl_->scene->mRootNode ||
        (impl_->scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE))
    {
        std::cerr
            << "Assimp could not load vehicle model: "
            << impl_->importer.GetErrorString()
            << '\n';

        return false;
    }

    impl_->shader = makeProgram();
    impl_->shadowShader = makeProgramFromSources(
        vehicleShadowVertexShader, vehicleShadowFragmentShader);

    if (!impl_->shader)
        return false;

    impl_->cacheUniformLocations();

    if (impl_->shadowShader)
        impl_->cacheShadowUniformLocations();

    if (!impl_->shadowShader)
        std::cerr << "Warning: vehicle shadow shader unavailable; vehicle will render without casting shadows.\\n";

    if (!impl_->initializeHeadlights())
    {
        std::cerr
            << "Warning: headlight overlay shader "
            << "could not be initialized.\n";
    }

    const std::filesystem::path modelFile(modelPath);

    impl_->uploadScene(modelFile.parent_path());

    glm::vec3 minimum(
        std::numeric_limits<float>::max());

    glm::vec3 maximum(
        std::numeric_limits<float>::lowest());

    impl_->calculateBounds(
        impl_->scene->mRootNode,
        glm::mat4(1.0f),
        minimum,
        maximum);

    const glm::vec3 dimensions =
        maximum - minimum;

    impl_->center =
        (minimum + maximum) * 0.5f;

    impl_->minimumY = minimum.y;

    // Normalize the sedan length to approximately 2 world units.
    impl_->scale =
        2.0f / std::max(dimensions.z, 0.001f);

    impl_->loaded = true;

    std::cout
        << "Vehicle model loaded: "
        << modelPath
        << " | meshes: "
        << impl_->scene->mNumMeshes
        << '\n';

    return true;
}


void VehicleModel::draw(
    const glm::vec3& position,
    float rotationY,
    const glm::mat4& view,
    const glm::mat4& projection,
    const glm::vec3& tint,
    bool nightMode,
    const glm::vec3(&streetLightPositions)[4],
    const unsigned int(&pointShadowCubemaps)[4],
    float pointShadowFarPlane,
    bool pointShadowsEnabled)
{
    if (!impl_ || !impl_->loaded)
        return;

    glUseProgram(impl_->shader);

    glUniformMatrix4fv(
        impl_->uniforms.view,
        1,
        GL_FALSE,
        glm::value_ptr(view));

    glUniformMatrix4fv(
        impl_->uniforms.projection,
        1,
        GL_FALSE,
        glm::value_ptr(projection));

    glUniform3f(
        impl_->uniforms.lightPosition,
        8.0f, 15.0f, 8.0f);

    // Pass day/night state to the vehicle fragment shader.
    glUniform1i(
        impl_->uniforms.nightMode,
        nightMode ? GL_TRUE : GL_FALSE);
    // Upload all four streetlight positions to the vehicle shader.
    for (int i = 0; i < 4; ++i)
    {
        glUniform3fv(
            impl_->uniforms.streetLightPositions[i],
            1,
            glm::value_ptr(streetLightPositions[i]));
    }
    // Bind all four point-shadow cubemaps to texture units 2 through 5.
    for (int i = 0; i < 4; ++i)
    {
        glActiveTexture(GL_TEXTURE2 + i);
        glBindTexture(GL_TEXTURE_CUBE_MAP, pointShadowCubemaps[i]);
        glUniform1i(impl_->uniforms.pointShadowMaps[i], 2 + i);
    }
    glUniform3fv(
        impl_->uniforms.pointShadowLightPositions,
        4,
        glm::value_ptr(streetLightPositions[0]));

    glUniform1f(
        impl_->uniforms.pointShadowFarPlane,
        pointShadowFarPlane);

    glUniform1i(
        impl_->uniforms.pointShadowsEnabled,
        (nightMode && pointShadowsEnabled)
        ? GL_TRUE : GL_FALSE);

    // Restore texture unit zero for the vehicle's diffuse textures.
    glActiveTexture(GL_TEXTURE0);

    glm::mat4 world(1.0f);

    world = glm::translate(world, position);

    world = glm::rotate(
        world,
        rotationY,
        glm::vec3(0.0f, 1.0f, 0.0f));

    glm::mat4 normalization(1.0f);

    normalization = glm::scale(
        normalization,
        glm::vec3(impl_->scale));

    normalization = glm::translate(
        normalization,
        -impl_->center);

    normalization = glm::translate(normalization,
        glm::vec3(0.0f, impl_->center.y - impl_->minimumY, 0.0f));

    impl_->drawNode(
        impl_->scene->mRootNode,
        glm::mat4(1.0f),
        normalization,
        tint,
        world);

    glBindVertexArray(0);

    // Headlights follow the car's existing rotation.
    if (nightMode)
    {
        impl_->drawHeadlights(
            position,
            rotationY,
            view,
            projection);
    }
}


void VehicleModel::drawShadow(
    const glm::mat4& lightSpaceMatrix,
    const glm::vec3& position,
    float rotationY)
{
    if (!impl_ || !impl_->loaded || !impl_->shadowShader)
        return;

    glUseProgram(impl_->shadowShader);

    glm::mat4 world(1.0f);
    world = glm::translate(world, position);
    world = glm::rotate(world, rotationY, glm::vec3(0.0f, 1.0f, 0.0f));

    glm::mat4 normalization(1.0f);
    normalization = glm::scale(normalization, glm::vec3(impl_->scale));
    normalization = glm::translate(normalization, -impl_->center);
    normalization = glm::translate(normalization,
        glm::vec3(0.0f, impl_->center.y - impl_->minimumY, 0.0f));

    glUniformMatrix4fv(
        impl_->shadowUniforms.lightSpaceMatrix,
        1,
        GL_FALSE,
        glm::value_ptr(lightSpaceMatrix));

    impl_->drawShadowNode(
        impl_->scene->mRootNode,
        glm::mat4(1.0f),
        normalization,
        world,
        impl_->shadowUniforms.model);
    glBindVertexArray(0);
}
void VehicleModel::drawPointShadow(
    unsigned int pointShadowShader,
    const glm::mat4& shadowViewProjection,
    const glm::vec3& lightPosition,
    float farPlane,
    const glm::vec3& position,
    float rotationY)
{
    if (!impl_ || !impl_->loaded || !pointShadowShader)
        return;

    glUseProgram(pointShadowShader);

    impl_->cachePointShadowUniformLocations(pointShadowShader);

    glUniformMatrix4fv(
        impl_->pointShadowUniforms.shadowViewProjection,
        1,
        GL_FALSE,
        glm::value_ptr(shadowViewProjection));

    glUniform3fv(
        impl_->pointShadowUniforms.lightPosition,
        1,
        glm::value_ptr(lightPosition));

    glUniform1f(impl_->pointShadowUniforms.farPlane, farPlane);

    glm::mat4 world(1.0f);

    world = glm::translate(world, position);

    world = glm::rotate(
        world,
        rotationY,
        glm::vec3(0.0f, 1.0f, 0.0f));

    glm::mat4 normalization(1.0f);

    normalization = glm::scale(
        normalization,
        glm::vec3(impl_->scale));

    normalization = glm::translate(
        normalization,
        -impl_->center);

    normalization = glm::translate(
        normalization,
        glm::vec3(
            0.0f,
            impl_->center.y - impl_->minimumY,
            0.0f));

    impl_->drawPointShadowNode(
        impl_->scene->mRootNode,
        glm::mat4(1.0f),
        normalization,
        world,
        impl_->pointShadowUniforms.model);

    glBindVertexArray(0);
}


void VehicleModel::shutdown()
{
    if (impl_)
        impl_->cleanup();
}
