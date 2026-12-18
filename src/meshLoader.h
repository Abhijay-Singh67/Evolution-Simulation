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
        std::vector<glm::vec3>& materials,
        bool animated=false
    ) {
        Assimp::Importer importer;

        unsigned int flags =
            aiProcess_Triangulate |
            aiProcess_GenSmoothNormals |
            aiProcess_JoinIdenticalVertices;

        if (!animated)
            flags |= aiProcess_PreTransformVertices;

        const aiScene* scene = importer.ReadFile(filepath, flags);

        if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
            std::cerr << "Assimp Error: " << importer.GetErrorString() << std::endl;
            return false;
        }

        for (unsigned int m = 0; m < scene->mNumMeshes; ++m) {
            aiMesh* mesh = scene->mMeshes[m];

            //Get the material information
            aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
            aiString matName;
            material->Get(AI_MATKEY_NAME, matName);
            std::string name = matName.C_Str();
            glm::vec3 color;
            if (name == "bark") {
                color = glm::vec3(0.475f, 0.314f, 0.208f);
            }
            else if (name == "leaves") {
                color = glm::vec3(0.482f, 0.678f, 0.239f);
            }
            else {
                color = glm::vec3(1.0f, 1.0f, 1.0f);
            }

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

                materials.push_back(color);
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