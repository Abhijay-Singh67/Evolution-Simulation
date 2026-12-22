#ifndef ASSIMP_INSPECTOR_H
#define ASSIMP_INSPECTOR_H

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <unordered_set>
#include <cmath>

namespace AssimpInspector {

inline void printMatrix(const aiMatrix4x4& m) {
    std::cout << std::fixed << std::setprecision(5);

    for(int i = 0; i < 4; i++) {
        for(int j = 0; j < 4; j++) {
            std::cout << std::setw(13) << m[i][j];
        }
        std::cout << "\n";
    }
}

inline void inspectNode(
    const aiNode* node,
    const aiMatrix4x4& parentTransform,
    std::unordered_set<std::string>& nodeNames,
    int depth = 0
) {
    std::string indent(depth * 4, ' ');

    aiMatrix4x4 globalTransform =
        parentTransform * node->mTransformation;

    nodeNames.insert(node->mName.C_Str());

    std::cout << indent
              << node->mName.C_Str()
              << " [Meshes: " << node->mNumMeshes
              << ", Children: " << node->mNumChildren
              << "]\n";

    aiVector3D scale, position;
    aiQuaternion rotation;

    node->mTransformation.Decompose(
        scale, rotation, position
    );

    std::cout << indent
              << "  Position: "
              << position.x << ", "
              << position.y << ", "
              << position.z << "\n";

    std::cout << indent
              << "  Scale: "
              << scale.x << ", "
              << scale.y << ", "
              << scale.z << "\n";

    std::cout << indent
              << "  Rotation (wxyz): "
              << rotation.w << ", "
              << rotation.x << ", "
              << rotation.y << ", "
              << rotation.z << "\n";

    for(unsigned int i = 0; i < node->mNumMeshes; i++) {
        std::cout << indent
                  << "  Mesh index: "
                  << node->mMeshes[i] << "\n";
    }

    if(node->mNumMeshes > 0) {
        std::cout << indent << "  Global transform:\n";
        printMatrix(globalTransform);
    }

    for(unsigned int i = 0; i < node->mNumChildren; i++) {
        inspectNode(
            node->mChildren[i],
            globalTransform,
            nodeNames,
            depth + 1
        );
    }
}

inline void inspect(const std::string& path) {

    Assimp::Importer importer;

    const aiScene* scene = importer.ReadFile(
        path,
        aiProcess_Triangulate
    );

    if(!scene || !scene->mRootNode ||
       (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE)) {

        std::cerr << "ASSIMP ERROR: "
                  << importer.GetErrorString() << "\n";
        return;
    }

    // ==========================================
    // SCENE OVERVIEW
    // ==========================================

    std::cout << "\n========== SCENE ==========\n";

    std::cout << "File: " << path << "\n";
    std::cout << "Meshes: " << scene->mNumMeshes << "\n";
    std::cout << "Materials: " << scene->mNumMaterials << "\n";
    std::cout << "Animations: " << scene->mNumAnimations << "\n";
    std::cout << "Textures: " << scene->mNumTextures << "\n";

    std::cout << "\nRoot transformation:\n";
    printMatrix(scene->mRootNode->mTransformation);

    // ==========================================
    // NODE HIERARCHY
    // ==========================================

    std::cout << "\n========== NODE HIERARCHY ==========\n";

    std::unordered_set<std::string> nodeNames;

    inspectNode(
        scene->mRootNode,
        aiMatrix4x4(),
        nodeNames
    );

    // ==========================================
    // MATERIALS
    // ==========================================

    std::cout << "\n========== MATERIALS ==========\n";

    for(unsigned int i = 0; i < scene->mNumMaterials; i++) {

        aiMaterial* material = scene->mMaterials[i];

        aiString name;
        material->Get(AI_MATKEY_NAME, name);

        std::cout << "Material " << i
                  << ": " << name.C_Str() << "\n";

        aiColor3D color;

        if(material->Get(
            AI_MATKEY_COLOR_DIFFUSE, color
        ) == AI_SUCCESS) {

            std::cout << "  Diffuse: "
                      << color.r << ", "
                      << color.g << ", "
                      << color.b << "\n";
        }
    }

    // ==========================================
    // MESHES AND BONES
    // ==========================================

    std::cout << "\n========== MESHES ==========\n";

    unsigned int totalVertices = 0;
    std::unordered_set<std::string> uniqueBones;

    for(unsigned int i = 0; i < scene->mNumMeshes; i++) {

        const aiMesh* mesh = scene->mMeshes[i];

        totalVertices += mesh->mNumVertices;

        std::cout << "\nMesh " << i << ": "
                  << mesh->mName.C_Str() << "\n";

        std::cout << "  Vertices: "
                  << mesh->mNumVertices << "\n";

        std::cout << "  Faces: "
                  << mesh->mNumFaces << "\n";

        std::cout << "  Material index: "
                  << mesh->mMaterialIndex << "\n";

        std::cout << "  Has normals: "
                  << mesh->HasNormals() << "\n";

        std::cout << "  Has UVs: "
                  << mesh->HasTextureCoords(0) << "\n";

        std::cout << "  Bones: "
                  << mesh->mNumBones << "\n";

        std::vector<int> influenceCount(
            mesh->mNumVertices, 0
        );

        std::vector<float> weightSum(
            mesh->mNumVertices, 0.0f
        );

        for(unsigned int j = 0; j < mesh->mNumBones; j++) {

            const aiBone* bone = mesh->mBones[j];

            std::string boneName = bone->mName.C_Str();

            uniqueBones.insert(boneName);

            std::cout << "\n  Bone " << j
                      << ": " << boneName << "\n";

            std::cout << "    Weights: "
                      << bone->mNumWeights << "\n";

            std::cout << "    Matching node: "
                      << nodeNames.count(boneName)
                      << "\n";

            std::cout << "    Offset matrix:\n";
            printMatrix(bone->mOffsetMatrix);

            for(unsigned int k = 0;
                k < bone->mNumWeights; k++) {

                unsigned int vertexID =
                    bone->mWeights[k].mVertexId;

                float weight =
                    bone->mWeights[k].mWeight;

                if(vertexID >= mesh->mNumVertices) {
                    std::cout << "INVALID VERTEX ID\n";
                    continue;
                }

                if(weight > 0.0f) {
                    influenceCount[vertexID]++;
                    weightSum[vertexID] += weight;
                }
            }
        }

        unsigned int unweighted = 0;
        unsigned int overFour = 0;
        unsigned int nonNormalized = 0;
        int maxInfluences = 0;

        for(unsigned int j = 0; j < mesh->mNumVertices; j++) {

            if(influenceCount[j] == 0)
                unweighted++;

            if(influenceCount[j] > 4)
                overFour++;

            if(influenceCount[j] > 0 &&
               std::abs(weightSum[j] - 1.0f) > 0.001f)
                nonNormalized++;

            if(influenceCount[j] > maxInfluences)
                maxInfluences = influenceCount[j];
        }

        std::cout << "\n  --- Weight statistics ---\n";

        std::cout << "  Unweighted vertices: "
                  << unweighted << "\n";

        std::cout << "  Vertices with >4 influences: "
                  << overFour << "\n";

        std::cout << "  Non-normalized weights: "
                  << nonNormalized << "\n";

        std::cout << "  Maximum influences: "
                  << maxInfluences << "\n";
    }

    std::cout << "\nTotal vertices: "
              << totalVertices << "\n";

    std::cout << "Unique weighted bone names: "
              << uniqueBones.size() << "\n";

    // ==========================================
    // ANIMATIONS
    // ==========================================

    std::cout << "\n========== ANIMATIONS ==========\n";

    for(unsigned int i = 0; i < scene->mNumAnimations; i++) {

        const aiAnimation* anim = scene->mAnimations[i];

        std::cout << "\nAnimation " << i << ": "
                  << anim->mName.C_Str() << "\n";

        std::cout << "  Duration (ticks): "
                  << anim->mDuration << "\n";

        std::cout << "  Ticks per second: "
                  << anim->mTicksPerSecond << "\n";

        if(anim->mTicksPerSecond > 0.0) {
            std::cout << "  Duration (seconds): "
                      << anim->mDuration /
                         anim->mTicksPerSecond
                      << "\n";
        }

        std::cout << "  Channels: "
                  << anim->mNumChannels << "\n";

        for(unsigned int j = 0; j < anim->mNumChannels; j++) {

            const aiNodeAnim* channel = anim->mChannels[j];

            std::string name = channel->mNodeName.C_Str();

            std::cout << "    " << name
                      << " | Position keys: "
                      << channel->mNumPositionKeys
                      << " | Rotation keys: "
                      << channel->mNumRotationKeys
                      << " | Scale keys: "
                      << channel->mNumScalingKeys
                      << " | Weighted bone: "
                      << uniqueBones.count(name)
                      << " | Matching node: "
                      << nodeNames.count(name)
                      << "\n";
        }
    }

    std::cout << "\n========== INSPECTION COMPLETE ==========\n";
}

}

#endif