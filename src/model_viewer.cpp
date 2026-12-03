
#include <glad/gl.h>

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <cstddef>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <iostream>
#include <string>

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

// ------------------------------------------------------------
// Vertex data
// ------------------------------------------------------------

struct Vertex
{
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 uv;
};

struct GPUMesh
{
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLuint EBO = 0;

    GLsizei indexCount = 0;
    glm::vec3 color{ 0.7f, 0.7f, 0.7f };
    GLuint textureID = 0;
    bool hasTexture = false;
};

// Temporary wheel-rotation indicator: a short red line on the wheel face.
struct DebugMarker
{
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLuint shaderProgram = 0;
};

// ------------------------------------------------------------
// Shader loading
// ------------------------------------------------------------

std::string readShaderFile(const std::string& path)
{
    // Read the shader source from disk.
    std::ifstream file(path);

    if (!file.is_open())
    {
        throw std::runtime_error("Could not open shader: " + path);
    }

    std::stringstream buffer;
    buffer << file.rdbuf();

    return buffer.str();
}

GLuint compileShader(GLenum type, const std::string& source)
{
    GLuint shader = glCreateShader(type);

    const char* sourcePointer = source.c_str();
    glShaderSource(shader, 1, &sourcePointer, nullptr);
    glCompileShader(shader);

    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

    if (!success)
    {
        char infoLog[1024];
        glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);

        std::cerr << "Shader compilation failed:\n"
            << infoLog << '\n';

        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

GLuint createShaderProgram()
{
    GLuint vertexShader = compileShader(
        GL_VERTEX_SHADER,
        readShaderFile("shaders/vertex.glsl")
    );

    GLuint fragmentShader = compileShader(
        GL_FRAGMENT_SHADER,
        readShaderFile("shaders/fragment.glsl")
    );

    if (!vertexShader || !fragmentShader)
    {
        return 0;
    }

    GLuint program = glCreateProgram();

    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glLinkProgram(program);

    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);

    if (!success)
    {
        char infoLog[1024];
        glGetProgramInfoLog(program, sizeof(infoLog), nullptr, infoLog);

        std::cerr << "Shader linking failed:\n"
            << infoLog << '\n';

        glDeleteProgram(program);
        program = 0;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return program;
}

// ------------------------------------------------------------
// Assimp matrix conversion
// ------------------------------------------------------------

glm::mat4 convertMatrix(const aiMatrix4x4& m)
{
    return glm::mat4(
        m.a1, m.b1, m.c1, m.d1,
        m.a2, m.b2, m.c2, m.d2,
        m.a3, m.b3, m.c3, m.d3,
        m.a4, m.b4, m.c4, m.d4
    );
}

// ------------------------------------------------------------
// Load external image and upload it as an OpenGL texture
// ------------------------------------------------------------
GLuint loadTexture2D(const std::filesystem::path& path)
{
    int width = 0, height = 0, channels = 0;
    stbi_set_flip_vertically_on_load(true);

    unsigned char* pixels = stbi_load(
        path.string().c_str(), &width, &height, &channels, 0
    );

    if (!pixels)
    {
        std::cerr << "Texture load failed: " << path.string()
            << " | " << stbi_failure_reason() << '\n';
        return 0;
    }

    GLenum format = GL_RGB;
    if (channels == 1) format = GL_RED;
    else if (channels == 2) format = GL_RG;
    else if (channels == 4) format = GL_RGBA;

    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);

    glTexImage2D(
        GL_TEXTURE_2D, 0, static_cast<GLint>(format),
        width, height, 0, format, GL_UNSIGNED_BYTE, pixels
    );
    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glBindTexture(GL_TEXTURE_2D, 0);
    stbi_image_free(pixels);

    std::cout << "Loaded texture: " << path.string()
        << " (" << width << "x" << height << ")\n";
    return texture;
}

// ------------------------------------------------------------
// Import model meshes and materials
// ------------------------------------------------------------

std::vector<GPUMesh> uploadMeshes(
    const aiScene* scene,
    const std::filesystem::path& modelDirectory
)
{
    std::vector<GPUMesh> gpuMeshes;

    for (unsigned int i = 0; i < scene->mNumMeshes; ++i)
    {
        const aiMesh* mesh = scene->mMeshes[i];

        std::vector<Vertex> vertices;
        std::vector<unsigned int> indices;

        // Copy vertex positions.
        for (unsigned int j = 0; j < mesh->mNumVertices; ++j)
        {
            const aiVector3D& p = mesh->mVertices[j];

            glm::vec3 normal(0.0f, 1.0f, 0.0f);
            if (mesh->HasNormals())
            {
                const aiVector3D& n = mesh->mNormals[j];
                normal = glm::normalize(glm::vec3(n.x, n.y, n.z));
            }

            glm::vec2 uv(0.0f, 0.0f);
            if (mesh->HasTextureCoords(0))
            {
                uv = glm::vec2(
                    mesh->mTextureCoords[0][j].x,
                    mesh->mTextureCoords[0][j].y
                );
            }

            vertices.push_back({
                glm::vec3(p.x, p.y, p.z),
                normal,
                uv
                });
        }

        // Copy triangle indices.
        for (unsigned int j = 0; j < mesh->mNumFaces; ++j)
        {
            const aiFace& face = mesh->mFaces[j];

            for (unsigned int k = 0; k < face.mNumIndices; ++k)
            {
                indices.push_back(face.mIndices[k]);
            }
        }

        GPUMesh gpuMesh;
        gpuMesh.indexCount = static_cast<GLsizei>(indices.size());

        // Read the material's diffuse colour.
        if (mesh->mMaterialIndex < scene->mNumMaterials)
        {
            const aiMaterial* material =
                scene->mMaterials[mesh->mMaterialIndex];

            aiColor4D baseColor(0.72f, 0.72f, 0.72f, 1.0f);

            // glTF stores its main material tint as baseColorFactor.
            // Fall back to diffuse colour for non-glTF materials.
            if (material->Get(AI_MATKEY_BASE_COLOR, baseColor) != AI_SUCCESS)
            {
                aiColor3D diffuse(0.72f, 0.72f, 0.72f);

                if (material->Get(AI_MATKEY_COLOR_DIFFUSE, diffuse) == AI_SUCCESS)
                {
                    baseColor = aiColor4D(
                        diffuse.r, diffuse.g, diffuse.b, 1.0f
                    );
                }
            }

            gpuMesh.color = glm::vec3(
                baseColor.r,
                baseColor.g,
                baseColor.b
            );

            aiString texturePath;
            aiReturn textureResult = material->GetTexture(
                aiTextureType_BASE_COLOR, 0, &texturePath
            );

            if (textureResult != AI_SUCCESS)
            {
                textureResult = material->GetTexture(
                    aiTextureType_DIFFUSE, 0, &texturePath
                );
            }

            if (textureResult == AI_SUCCESS)
            {
                const std::filesystem::path resolvedPath =
                    modelDirectory / std::filesystem::path(texturePath.C_Str());

                gpuMesh.textureID = loadTexture2D(resolvedPath);
                gpuMesh.hasTexture = (gpuMesh.textureID != 0);
            }
        }

        // Create GPU objects.
        glGenVertexArrays(1, &gpuMesh.VAO);
        glGenBuffers(1, &gpuMesh.VBO);
        glGenBuffers(1, &gpuMesh.EBO);

        glBindVertexArray(gpuMesh.VAO);

        glBindBuffer(GL_ARRAY_BUFFER, gpuMesh.VBO);
        glBufferData(
            GL_ARRAY_BUFFER,
            vertices.size() * sizeof(Vertex),
            vertices.data(),
            GL_STATIC_DRAW
        );

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpuMesh.EBO);
        glBufferData(
            GL_ELEMENT_ARRAY_BUFFER,
            indices.size() * sizeof(unsigned int),
            indices.data(),
            GL_STATIC_DRAW
        );

        glVertexAttribPointer(
            0,
            3,
            GL_FLOAT,
            GL_FALSE,
            sizeof(Vertex),
            reinterpret_cast<void*>(0)
        );

        glEnableVertexAttribArray(0);

        glVertexAttribPointer(
            1,
            3,
            GL_FLOAT,
            GL_FALSE,
            sizeof(Vertex),
            reinterpret_cast<void*>(offsetof(Vertex, normal))
        );
        glEnableVertexAttribArray(1);

        glVertexAttribPointer(
            2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
            reinterpret_cast<void*>(offsetof(Vertex, uv))
        );
        glEnableVertexAttribArray(2);

        glBindVertexArray(0);

        std::cout << "Uploaded mesh " << i
            << ": " << mesh->mNumVertices << " vertices, "
            << gpuMesh.indexCount << " indices, material "
            << mesh->mMaterialIndex << '\n';

        gpuMeshes.push_back(gpuMesh);
    }

    return gpuMeshes;
}

// ------------------------------------------------------------
// Calculate model bounds while respecting node transforms
// ------------------------------------------------------------

void calculateBounds(
    const aiScene* scene,
    const aiNode* node,
    const glm::mat4& parentTransform,
    glm::vec3& minimum,
    glm::vec3& maximum
)
{
    glm::mat4 globalTransform =
        parentTransform * convertMatrix(node->mTransformation);

    for (unsigned int i = 0; i < node->mNumMeshes; ++i)
    {
        const aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];

        for (unsigned int j = 0; j < mesh->mNumVertices; ++j)
        {
            const aiVector3D& p = mesh->mVertices[j];

            glm::vec4 worldPosition = globalTransform *
                glm::vec4(p.x, p.y, p.z, 1.0f);

            glm::vec3 position(worldPosition);

            minimum = glm::min(minimum, position);
            maximum = glm::max(maximum, position);
        }
    }

    for (unsigned int i = 0; i < node->mNumChildren; ++i)
    {
        calculateBounds(
            scene,
            node->mChildren[i],
            globalTransform,
            minimum,
            maximum
        );
    }
}

// ------------------------------------------------------------
// Temporary wheel-rotation marker
// ------------------------------------------------------------

GLuint createMarkerShader()
{
    const char* vertexSource = R"(
        #version 330 core
        layout (location = 0) in vec3 aPosition;
        uniform mat4 model;
        uniform mat4 view;
        uniform mat4 projection;
        void main()
        {
            gl_Position = projection * view * model * vec4(aPosition, 1.0);
        }
    )";

    const char* fragmentSource = R"(
        #version 330 core
        out vec4 FragColor;
        uniform vec3 markerColor;
        void main()
        {
            FragColor = vec4(markerColor, 1.0);
        }
    )";

    auto compile = [](GLenum type, const char* source) -> GLuint
        {
            GLuint shader = glCreateShader(type);
            glShaderSource(shader, 1, &source, nullptr);
            glCompileShader(shader);
            GLint success = GL_FALSE;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if (!success)
            {
                char log[1024]{};
                glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
                std::cerr << "Wheel marker shader compilation failed:\n" << log << '\n';
                glDeleteShader(shader);
                return 0;
            }
            return shader;
        };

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
    GLint success = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (!success)
    {
        char log[1024]{};
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        std::cerr << "Wheel marker shader linking failed:\n" << log << '\n';
        glDeleteProgram(program);
        program = 0;
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

DebugMarker createWheelMarker()
{
    DebugMarker marker;
    marker.shaderProgram = createMarkerShader();

    // A short red radial line on both wheel side faces.
    const float vertices[] = {
        -0.075f, 0.025f, 0.0f, -0.075f, 0.235f, 0.0f,
         0.075f, 0.025f, 0.0f,  0.075f, 0.235f, 0.0f
    };

    glGenVertexArrays(1, &marker.VAO);
    glGenBuffers(1, &marker.VBO);
    glBindVertexArray(marker.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, marker.VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
    return marker;
}

void destroyWheelMarker(DebugMarker& marker)
{
    if (marker.VAO) glDeleteVertexArrays(1, &marker.VAO);
    if (marker.VBO) glDeleteBuffers(1, &marker.VBO);
    if (marker.shaderProgram) glDeleteProgram(marker.shaderProgram);
    marker = {};
}

// Draw the model hierarchy recursively
// ------------------------------------------------------------

void drawNode(
    const aiScene* scene,
    const aiNode* node,
    const std::vector<GPUMesh>& gpuMeshes,
    GLuint shaderProgram,
    const glm::mat4& parentTransform,
    const glm::mat4& modelNormalization,
    const std::string& rotatingNodeName,
    float wheelAngleRadians,
    const DebugMarker& wheelMarker,
    const glm::mat4& viewMatrix,
    const glm::mat4& projectionMatrix
)
{
    // Start with the node's original local transformation.
    glm::mat4 localTransform = convertMatrix(node->mTransformation);

    // Rotate only the selected wheel around its local origin (its centre).
    if (node->mName == aiString(rotatingNodeName))
    {
        glm::mat4 wheelRotation = glm::rotate(
            glm::mat4(1.0f),
            wheelAngleRadians,
            glm::vec3(1.0f, 0.0f, 0.0f)
        );

        // T * R: rotate the wheel around its own centre, preserving its position.
        localTransform = localTransform * wheelRotation;
    }

    glm::mat4 globalTransform = parentTransform * localTransform;

    GLint modelLocation =
        glGetUniformLocation(shaderProgram, "model");

    GLint colorLocation =
        glGetUniformLocation(shaderProgram, "objectColor");

    GLint normalMatrixLocation =
        glGetUniformLocation(shaderProgram, "normalMatrix");
    GLint hasTextureLocation =
        glGetUniformLocation(shaderProgram, "hasTexture");
    GLint textureSamplerLocation =
        glGetUniformLocation(shaderProgram, "diffuseTexture");

    for (unsigned int i = 0; i < node->mNumMeshes; ++i)
    {
        unsigned int meshIndex = node->mMeshes[i];

        const GPUMesh& mesh = gpuMeshes[meshIndex];

        glm::mat4 modelMatrix =
            modelNormalization * globalTransform;

        glUniformMatrix4fv(
            modelLocation,
            1,
            GL_FALSE,
            glm::value_ptr(modelMatrix)
        );

        glUniform3fv(
            colorLocation,
            1,
            glm::value_ptr(mesh.color)
        );

        glm::mat3 normalMatrix =
            glm::transpose(glm::inverse(glm::mat3(modelMatrix)));

        glUniformMatrix3fv(
            normalMatrixLocation,
            1,
            GL_FALSE,
            glm::value_ptr(normalMatrix)
        );

        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, mesh.textureID);
        glUniform1i(hasTextureLocation, mesh.hasTexture ? GL_TRUE : GL_FALSE);
        glUniform1i(textureSamplerLocation, 0);

        glBindVertexArray(mesh.VAO);

        glDrawElements(
            GL_TRIANGLES,
            mesh.indexCount,
            GL_UNSIGNED_INT,
            nullptr
        );

        // Draw with an unlit shader so the marker stays bright red.
        if (node->mName == aiString(rotatingNodeName) &&
            wheelMarker.VAO != 0 && wheelMarker.shaderProgram != 0)
        {
            glUseProgram(wheelMarker.shaderProgram);
            glm::mat4 markerModel = modelNormalization * globalTransform;

            glUniformMatrix4fv(glGetUniformLocation(wheelMarker.shaderProgram, "model"),
                1, GL_FALSE, glm::value_ptr(markerModel));
            glUniformMatrix4fv(glGetUniformLocation(wheelMarker.shaderProgram, "view"),
                1, GL_FALSE, glm::value_ptr(viewMatrix));
            glUniformMatrix4fv(glGetUniformLocation(wheelMarker.shaderProgram, "projection"),
                1, GL_FALSE, glm::value_ptr(projectionMatrix));
            glUniform3f(glGetUniformLocation(wheelMarker.shaderProgram, "markerColor"),
                1.0f, 0.0f, 0.0f);

            glBindVertexArray(wheelMarker.VAO);
            glLineWidth(7.0f);
            glDrawArrays(GL_LINES, 0, 4);
            glLineWidth(1.0f);
            glUseProgram(shaderProgram);
        }
    }

    for (unsigned int i = 0; i < node->mNumChildren; ++i)
    {
        drawNode(
            scene,
            node->mChildren[i],
            gpuMeshes,
            shaderProgram,
            globalTransform,
            modelNormalization,
            rotatingNodeName,
            wheelAngleRadians,
            wheelMarker,
            viewMatrix,
            projectionMatrix
        );
    }
}


void printNodeHierarchy(const aiNode* node, int depth = 0)
{
    if (!node)
        return;

    // Indentation represents hierarchy depth.
    std::string indentation(depth * 2, ' ');

    std::cout << indentation
        << "Node: " << node->mName.C_Str()
        << "\n";

    std::cout << indentation
        << "Meshes: " << node->mNumMeshes
        << "\n";

    // Extract translation from Assimp's matrix.
    const aiMatrix4x4& transform = node->mTransformation;

    std::cout << indentation
        << "Position: "
        << transform.a4 << ", "
        << transform.b4 << ", "
        << transform.c4
        << "\n\n";

    // Visit every child.
    for (unsigned int i = 0; i < node->mNumChildren; i++)
    {
        printNodeHierarchy(node->mChildren[i], depth + 1);
    }
}


// ------------------------------------------------------------
// Main
// ------------------------------------------------------------

int main(int argc, char* argv[])
{
    std::string modelPath =
        argc > 1
        ? argv[1]
        : "assets/models/cars/Models/GLB format/sedan.glb";

    // Initialize GLFW.
    if (!glfwInit())
    {
        std::cerr << "Failed to initialize GLFW.\n";
        return -1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(
        1100,
        750,
        "SmartCityTraffic - Model Viewer",
        nullptr,
        nullptr
    );

    if (!window)
    {
        std::cerr << "Failed to create GLFW window.\n";
        glfwTerminate();
        return -1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    // Initialize GLAD.
    if (!gladLoadGL(glfwGetProcAddress))
    {
        std::cerr << "Failed to initialize GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    glEnable(GL_DEPTH_TEST);

    std::cout << "OpenGL Renderer: "
        << glGetString(GL_RENDERER) << '\n';

    // Load shaders.
    GLuint shaderProgram = createShaderProgram();

    if (!shaderProgram)
    {
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    // Import model. Keep the importer alive while using the scene.
    Assimp::Importer importer;

    const aiScene* scene = importer.ReadFile(
        modelPath,
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_SortByPType
    );
    if (!scene || !scene->mRootNode ||
        (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE))
    {
        std::cerr << "Assimp import failed: "
            << importer.GetErrorString() << '\n';

        glDeleteProgram(shaderProgram);
        glfwDestroyWindow(window);
        glfwTerminate();
        return -1;
    }

    std::cout << "\n===== MODEL NODE HIERARCHY =====\n";
    printNodeHierarchy(scene->mRootNode);

    std::cout << "Loaded model: " << modelPath << '\n';
    std::cout << "Meshes: " << scene->mNumMeshes << '\n';
    std::cout << "Materials: " << scene->mNumMaterials << '\n';

    std::filesystem::path modelDirectory =
        std::filesystem::path(modelPath).parent_path();
    std::vector<GPUMesh> gpuMeshes = uploadMeshes(scene, modelDirectory);
    DebugMarker wheelMarker = createWheelMarker();

    // Calculate the model's bounding box.
    // Initialize bounds so the first real vertex updates both.
    // minimum starts at +infinity-like max; maximum starts at lowest().
    glm::vec3 minimum(std::numeric_limits<float>::max());
    glm::vec3 maximum(std::numeric_limits<float>::lowest());

    calculateBounds(
        scene,
        scene->mRootNode,
        glm::mat4(1.0f),
        minimum,
        maximum
    );

    glm::vec3 center = (minimum + maximum) * 0.5f;
    glm::vec3 dimensions = maximum - minimum;

    std::cout << "Model minimum: "
        << minimum.x << ", "
        << minimum.y << ", "
        << minimum.z << '\n';

    std::cout << "Model maximum: "
        << maximum.x << ", "
        << maximum.y << ", "
        << maximum.z << '\n';

    std::cout << "Model dimensions: "
        << dimensions.x << ", "
        << dimensions.y << ", "
        << dimensions.z << '\n';

    float maxDimension = std::max({
        dimensions.x,
        dimensions.y,
        dimensions.z
        });

    if (maxDimension <= 0.0f)
    {
        std::cerr << "Invalid model dimensions.\n";
        return -1;
    }

    // Center the model and scale it to fit the viewer.
    // Transform order matters:
    // 1. Translate the model so its bounding-box center is at the origin.
    // 2. Scale the centered model to fit the viewer.
    // With column vectors, the rightmost transform is applied first.
    glm::mat4 modelNormalization =
        glm::scale(
            glm::mat4(1.0f),
            glm::vec3(3.0f / maxDimension)
        ) *
        glm::translate(glm::mat4(1.0f), -center);

    std::cout << "Normalization scale: "
        << (3.0f / maxDimension) << '\n';

    // Projection is updated from the actual framebuffer dimensions
    // inside the render loop, so resizing the window keeps the model visible.
    GLint viewLocation =
        glGetUniformLocation(shaderProgram, "view");

    GLint projectionLocation =
        glGetUniformLocation(shaderProgram, "projection");

    GLint viewPositionLocation =
        glGetUniformLocation(shaderProgram, "viewPosition");

    glUseProgram(shaderProgram);

    std::cout << "GPU meshes ready: " << gpuMeshes.size() << '\n';
    std::cout << "Material base colours and normal-based lighting enabled.\n";
    std::cout << "Texture maps loaded; front-right wheel is fixed at 45 degrees.\n";
    std::cout << "Press ESC to close the viewer.\n";

    // Render loop.
    while (!glfwWindowShouldClose(window))
    {
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        {
            glfwSetWindowShouldClose(window, true);
        }

        int width = 0;
        int height = 0;

        glfwGetFramebufferSize(window, &width, &height);

        if (height == 0)
        {
            glfwPollEvents();
            continue;
        }

        glViewport(0, 0, width, height);

        glm::mat4 projection = glm::perspective(
            glm::radians(45.0f),
            static_cast<float>(width) / static_cast<float>(height),
            0.1f,
            100.0f
        );

        glClearColor(0.12f, 0.14f, 0.18f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float time = static_cast<float>(glfwGetTime());

        // Rotate the camera around the model.
        float radius = 5.0f;

        glm::vec3 cameraPosition(
            radius * std::sin(time * 0.35f),
            2.0f,
            radius * std::cos(time * 0.35f)
        );

        glm::mat4 view = glm::lookAt(
            cameraPosition,
            glm::vec3(0.0f),
            glm::vec3(0.0f, 1.0f, 0.0f)
        );

        glUseProgram(shaderProgram);

        glUniformMatrix4fv(
            projectionLocation,
            1,
            GL_FALSE,
            glm::value_ptr(projection)
        );

        glUniformMatrix4fv(
            viewLocation,
            1,
            GL_FALSE,
            glm::value_ptr(view)
        );

        glUniform3fv(
            viewPositionLocation,
            1,
            glm::value_ptr(cameraPosition)
        );

        drawNode(
            scene,
            scene->mRootNode,
            gpuMeshes,
            shaderProgram,
            glm::mat4(1.0f),
            modelNormalization,
            "wheel-front-right",
            glm::radians(45.0f),
            wheelMarker,
            view,
            projection
        );

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Clean up GPU resources.
    for (const GPUMesh& mesh : gpuMeshes)
    {
        glDeleteVertexArrays(1, &mesh.VAO);
        glDeleteBuffers(1, &mesh.VBO);
        glDeleteBuffers(1, &mesh.EBO);
        if (mesh.textureID != 0)
        {
            glDeleteTextures(1, &mesh.textureID);
        }
    }

    destroyWheelMarker(wheelMarker);
    glDeleteProgram(shaderProgram);

    glfwDestroyWindow(window);
    glfwTerminate();

    return 0;
}
