
#include <iostream>
#include <string>

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

// Recursively inspect the model's node hierarchy.
void inspectNode(const aiNode* node, const aiScene* scene, int depth = 0)
{
    const std::string indentation(depth * 2, ' ');

    std::cout << indentation
        << "Node: " << node->mName.C_Str()
        << " | Meshes: " << node->mNumMeshes
        << '\n';

    for (unsigned int i = 0; i < node->mNumMeshes; ++i)
    {
        const unsigned int meshIndex = node->mMeshes[i];
        const aiMesh* mesh = scene->mMeshes[meshIndex];

        std::cout << indentation
            << "  Mesh: " << mesh->mName.C_Str()
            << " | Vertices: " << mesh->mNumVertices
            << " | Faces: " << mesh->mNumFaces
            << " | Material index: " << mesh->mMaterialIndex
            << '\n';
    }

    for (unsigned int i = 0; i < node->mNumChildren; ++i)
    {
        inspectNode(node->mChildren[i], scene, depth + 1);
    }
}

int main(int argc, char* argv[])
{
    const std::string modelPath =
        argc > 1
        ? argv[1]
        : "assets/models/cars/Models/GLB format/sedan.glb";

    Assimp::Importer importer;

    const aiScene* scene = importer.ReadFile(
        modelPath,
        aiProcess_Triangulate |
        aiProcess_JoinIdenticalVertices |
        aiProcess_GenSmoothNormals
    );

    if (!scene || !scene->mRootNode)
    {
        std::cerr << "Model loading failed: "
            << importer.GetErrorString() << '\n';
        return 1;
    }

    std::cout << "\n========== MODEL INFORMATION ==========\n";
    std::cout << "File: " << modelPath << '\n';
    std::cout << "Meshes: " << scene->mNumMeshes << '\n';
    std::cout << "Materials: " << scene->mNumMaterials << '\n';
    std::cout << "Animations: " << scene->mNumAnimations << '\n';

    std::cout << "\n========== NODE HIERARCHY ==========\n";

    inspectNode(scene->mRootNode, scene);

    std::cout << "\nModel inspection completed.\n";

    return 0;
}
