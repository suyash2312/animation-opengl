
#version 330 core

// Vertex attributes
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;

// Transformation matrices
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

// Data passed to fragment shader
out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;

void main()
{
    // Transform vertex position into world space.
    vec4 worldPosition = model * vec4(aPos, 1.0);

    FragPos = worldPosition.xyz;

    // Transform normals correctly, even with non-uniform scaling.
    Normal = mat3(transpose(inverse(model))) * aNormal;

    TexCoords = aTexCoords;

    // Transform world position into clip space.
    gl_Position = projection * view * worldPosition;
}
