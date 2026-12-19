#ifndef SKELETAL_ANIMATION_H
#define SKELETAL_ANIMATION_H

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <string>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <unordered_map>
#include<vector>
#include<iostream>

struct BoneInfo{
    int id;
    glm::mat4 offsetMatrix;
};

struct VertexBoneData{
    glm::ivec4 boneIDs = glm::ivec4(-1);
    glm::vec4 weights = glm::vec4(0.0f);
};

struct SkeletonNode{
    std::string name;
    glm::mat4 localTransform = glm::mat4(1.0f);
    std::vector<SkeletonNode> children;
    int boneID = -1;
};

struct Skeleton{
    SkeletonNode root;
    std::unordered_map<std::string,BoneInfo> boneMap; 
};

//Convert the Assimp matrices to glm::mat4
glm::mat4 convertToGlmMat(const aiMatrix4x4& mat){
    return glm::mat4(
        mat.a1, mat.b1, mat.c1, mat.d1,
        mat.a2, mat.b2, mat.c2, mat.d2,
        mat.a3, mat.b3, mat.c3, mat.d3,
        mat.a4, mat.b4, mat.c4, mat.d4
    );
}

std::unordered_map<std::string,BoneInfo> loadBoneInfo(const aiScene* scene){
    //Get the rootNode pointer
    const aiNode* mRootNode = scene->mRootNode;
    //Create the Bone Map for now
    std::unordered_map<std::string,BoneInfo> boneMap;
    //Create the BoneInfo Structs and put them in the map
    int ID=0;
    for(unsigned int i=0; i<scene->mNumMeshes; i++){
        aiMesh* mesh = scene->mMeshes[i];
        for(unsigned int j=0; j<mesh->mNumBones; j++){
            std::string boneName = mesh->mBones[j]->mName.C_Str();
            if(boneMap.count(boneName)==0){
                BoneInfo info;
                info.id = ID;
                ID++;
                info.offsetMatrix = convertToGlmMat(mesh->mBones[j]->mOffsetMatrix);
                boneMap[boneName] = info;
            }   
        }
    }

    //Now we extract the weights per vertex
    //We start by counting the total number of vertices
    unsigned int totalVertices=0;
    for(int i=0; i<scene->mNumMeshes; i++){
        totalVertices += scene->mMeshes[i]->mNumVertices;
    }
    std::vector<VertexBoneData> vertexData(totalVertices);

    //Now fill this vector
    unsigned int vertexOffset = 0; //Prevents overwriting when putting multiple meshes in this vector
    for(unsigned int i=0; i<scene->mNumMeshes; i++){
        aiMesh* mesh = scene->mMeshes[i];
        for(unsigned int b=0; b<mesh->mNumBones; b++){
            aiBone* bone = mesh->mBones[b];
            int boneID = boneMap[bone->mName.C_Str()].id;

            for(unsigned int w=0; w<bone->mNumWeights; w++){
                //Shift the local Vertex ID by offset
                unsigned int vID = vertexOffset + bone->mWeights[w].mVertexId;
                float weight = bone->mWeights[w].mWeight;
                for(int k=0; k<4; k++){
                    if(vertexData[vID].boneIDs[k]<0){
                        vertexData[vID].boneIDs[k] = boneID;
                        vertexData[vID].weights[k] = weight;
                        break;
                    }
                }
            }
        }
        vertexOffset += mesh->mNumVertices;
    }

    return boneMap;
}

SkeletonNode loadSkeletonNode(const aiNode* node,const std::unordered_map<std::string,BoneInfo>& bonemap){
    SkeletonNode skeletonNode = SkeletonNode();
    skeletonNode.name = node->mName.C_Str();
    skeletonNode.localTransform = convertToGlmMat(node->mTransformation);
    const auto& it = bonemap.find(node->mName.C_Str());
    if(it!=bonemap.end()){
        skeletonNode.boneID = it->second.id;
    }
    for(unsigned int i=0; i<node->mNumChildren; i++){
        skeletonNode.children.push_back(loadSkeletonNode(node->mChildren[i], bonemap));
    }
    return skeletonNode;
}

void calculateGLobalTransforms(const SkeletonNode& node, const glm::mat4& parentTransform, std::vector<glm::mat4>& globalTransforms){
    glm::mat4 globalTransform = parentTransform * node.localTransform;

    if(node.boneID != -1){
        globalTransforms[node.boneID] = globalTransform;
    }

    for(auto& n:node.children){
        calculateGLobalTransforms(n, globalTransform, globalTransforms);
    }
}

bool getNodeGlobalTransform(const SkeletonNode& node,const std::string& targetName, const glm::mat4& parentTransform, glm::mat4& globalTransform){
    glm::mat4 global = parentTransform * node.localTransform;
    if(node.name == targetName){
        globalTransform = global;
        return true;
    }
    for(const auto& n:node.children){
        if(getNodeGlobalTransform(n, targetName, global, globalTransform)) return true;
    }

    return false;
}

#endif