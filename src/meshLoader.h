#pragma once

#include <vector>
#include <string>
#include <iostream>

#include <glm/glm.hpp>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

class MeshLoader {
public:
    static bool loadFBX(
        const std::string& filepath,
        std::vector<glm::vec3>& vertices,
        std::vector<unsigned int>& indices,
        std::vector<unsigned int>& materials,
        bool animated = false
    ) {
        Assimp::Importer importer;

        unsigned int flags =
            aiProcess_Triangulate |
            aiProcess_GenSmoothNormals |
            aiProcess_JoinIdenticalVertices;

        if(!animated) flags |= aiProcess_PreTransformVertices;

        const aiScene* scene = importer.ReadFile(filepath, flags);

        if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
            std::cerr << "Assimp Error: " << importer.GetErrorString() << std::endl;
            return false;
        }

        for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
            aiMesh* mesh = scene->mMeshes[m];

            // Each vertex takes 2 glm::vec3 entries (position + normal)
            unsigned int vertexOffset = static_cast<unsigned int>(vertices.size() / 2);

            // Fill alternating [position, normal, position, normal, ...]
            for (unsigned int i = 0; i < mesh->mNumVertices; ++i) {
                vertices.emplace_back(
                    mesh->mVertices[i].x,
                    mesh->mVertices[i].y,
                    mesh->mVertices[i].z
                );

                if (mesh->HasNormals()) {
                    vertices.emplace_back(
                        mesh->mNormals[i].x,
                        mesh->mNormals[i].y,
                        mesh->mNormals[i].z
                    );
                } else {
                    vertices.emplace_back(0.0f, 0.0f, 0.0f);
                }

                materials.push_back(mesh->mMaterialIndex);
            }

            // Fill element buffer indices
            for (unsigned int i = 0; i < mesh->mNumFaces; ++i) {
                aiFace face = mesh->mFaces[i];
                for (unsigned int j = 0; j < face.mNumIndices; ++j) {
                    indices.push_back(face.mIndices[j] + vertexOffset);
                }
            }
        }

        return true;
    }
};