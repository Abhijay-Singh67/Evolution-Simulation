#ifndef SKELETAL_ANIMATION_H
#define SKELETAL_ANIMATION_H

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <unordered_map>
#include<vector>
#include<iostream>
#include <algorithm>
#include <cmath>

struct BoneInfo{
    int id;
    glm::mat4 offsetMatrix;
};

struct VertexBoneData{
    glm::ivec4 boneIDs = glm::ivec4(-1);
    glm::vec4 weights = glm::vec4(0.0f);
};

struct NodePose {
    glm::vec3 position = glm::vec3(0.0f);
    glm::quat rotation = glm::quat(1, 0, 0, 0);
    glm::vec3 scale = glm::vec3(1.0f);

    glm::mat4 getMatrix() const {
        return glm::translate(glm::mat4(1.0f), position) * glm::mat4_cast(rotation) * glm::scale(glm::mat4(1.0f), scale);
    }
};
struct SkeletonNode {
    std::string name;

    glm::mat4 localTransform = glm::mat4(1.0f);
    glm::mat4 originalLocalTransform = glm::mat4(1.0f);

    std::vector<SkeletonNode> children;
    int boneID = -1;
    NodePose originalPose;
};

struct Skeleton{
    SkeletonNode root;
    std::unordered_map<std::string,BoneInfo> boneMap; 
};

struct PositionKey {
    double time;
    glm::vec3 position;
};

struct RotationKey {
    double time;
    glm::quat rotation;
};

struct ScaleKey {
    double time;
    glm::vec3 scale;
};

struct AnimationChannel {
    std::string nodeName;
    std::vector<PositionKey> positionKeys;
    std::vector<RotationKey> rotationKeys;
    std::vector<ScaleKey> scaleKeys;
};

struct AnimationClip {
    std::string name;
    double duration;
    double ticksPerSecond;
    std::unordered_map<std::string,AnimationChannel> channels;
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

std::unordered_map<std::string,BoneInfo> loadBoneInfo(const aiScene* scene, std::vector<VertexBoneData>& vertexData){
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
    vertexData.clear();
    unsigned int totalVertices=0;
    for(int i=0; i<scene->mNumMeshes; i++){
        totalVertices += scene->mMeshes[i]->mNumVertices;
    }
    vertexData.resize(totalVertices);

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
    skeletonNode.originalLocalTransform = skeletonNode.localTransform;
    aiVector3D scale, position;
    aiQuaternion rotation;

    node->mTransformation.Decompose(scale, rotation, position);
    skeletonNode.originalPose.position = glm::vec3(position.x, position.y, position.z);
    skeletonNode.originalPose.rotation = glm::quat(rotation.w, rotation.x, rotation.y, rotation.z);
    skeletonNode.originalPose.scale = glm::vec3(scale.x, scale.y, scale.z);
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

SkeletonNode* findNode(SkeletonNode& node, const std::string& name) {
    if (node.name == name){
        return &node;
    }
    for (auto& child : node.children){
        SkeletonNode* result = findNode(child, name);
        if (result != nullptr){
            return result;
        }
    }
    return nullptr;
}

AnimationChannel loadAnimationChannel(const aiNodeAnim* channel){
    AnimationChannel result;
    result.nodeName = channel->mNodeName.C_Str();

    //Extract Position Keys
    for(unsigned int i=0; i<channel->mNumPositionKeys; i++){
        const auto& key = channel->mPositionKeys[i];
        result.positionKeys.push_back({key.mTime, glm::vec3(key.mValue.x, key.mValue.y, key.mValue.z)});
    }

    //Extract Rotation Keys
    for(unsigned int i=0; i<channel->mNumRotationKeys; i++){
        const auto& key = channel->mRotationKeys[i];
        result.rotationKeys.push_back({key.mTime, glm::quat(key.mValue.w, key.mValue.x, key.mValue.y, key.mValue.z)});
    }

    //Extract Scale Keys
    for(unsigned int i=0; i<channel->mNumScalingKeys; i++){
        const auto& key = channel->mScalingKeys[i];
        result.scaleKeys.push_back({key.mTime, glm::vec3(key.mValue.x, key.mValue.y, key.mValue.z)});
    }

    return result;
}

std::unordered_map<std::string, AnimationClip> loadAnimations(const aiScene* scene){
    std::unordered_map<std::string, AnimationClip> animMap;
    for(unsigned int i=0; i<scene->mNumAnimations; i++){
        aiAnimation* anim = scene->mAnimations[i];
        AnimationClip animClip;
        animClip.name = anim->mName.C_Str();
        animClip.duration = anim->mDuration;
        animClip.ticksPerSecond = anim->mTicksPerSecond;
        for(unsigned int j=0; j<anim->mNumChannels; j++){
            aiNodeAnim* channel = anim->mChannels[j];
            animClip.channels[channel->mNodeName.C_Str()] = loadAnimationChannel(channel);
        }
        animMap[anim->mName.C_Str()] = animClip;
    }
    return animMap;
}

template<typename T>
size_t findKeyIndex(const std::vector<T>& keys, double time){
    size_t l = 0;
    size_t r = keys.size() - 1;
    while (l+1<r){
        size_t mid = l + (r-l)/2;
        if (keys[mid].time <= time) {
            l = mid;
        } else {
            r = mid;
        }
    }
    return l;
}

inline float getInterpolationFactor(double time, double startTime, double endTime){
    double duration = endTime - startTime;
    if(duration <= 0.0f){
        return 0.0f;
    }

    return std::clamp(static_cast<float>((time-startTime)/duration), 0.0f, 1.0f);
}

glm::vec3 interpolatePosition(const AnimationChannel& channel, double time){
    const auto& keys = channel.positionKeys;
    if(keys.empty()) return glm::vec3(0.0f);
    if(keys.size()==1) return keys[0].position;

    size_t i = findKeyIndex(keys, time);

    float alpha = getInterpolationFactor(time, keys[i].time, keys[i+1].time);

    return glm::mix(keys[i].position, keys[i+1].position, alpha);
}

glm::quat interpolateRotation(const AnimationChannel& channel, double time){
    const auto& keys = channel.rotationKeys;
    if(keys.empty()) return glm::quat(1,0,0,0);
    if(keys.size()==1) return glm::normalize(keys[0].rotation);

    size_t i = findKeyIndex(keys, time);
    
    float alpha = getInterpolationFactor(time, keys[i].time, keys[i+1].time);

    return glm::normalize(glm::slerp(keys[i].rotation, keys[i+1].rotation, alpha));
}

glm::vec3 interpolateScale(const AnimationChannel& channel, double time){
    const auto& keys = channel.scaleKeys;
    if(keys.empty()) return glm::vec3(1.0f);
    if(keys.size()==1) return keys[0].scale;

    size_t i = findKeyIndex(keys, time);
    
    float alpha = getInterpolationFactor(time, keys[i].time, keys[i+1].time);

    return glm::mix(keys[i].scale, keys[i+1].scale, alpha);
}

glm::mat4 interpolateTransform(const AnimationChannel& channel, double time){
    glm::vec3 position = interpolatePosition(channel, time);
    glm::quat rotation = interpolateRotation(channel, time);
    glm::vec3 scale = interpolateScale(channel, time);
    
    glm::mat4 T = glm::translate(glm::mat4(1.0f), position);
    glm::mat4 R = glm::mat4_cast(rotation);
    glm::mat4 S = glm::scale(glm::mat4(1.0f), scale);

    return T * R * S;
}

NodePose samplePose(const AnimationChannel& channel, double time){
    NodePose pose;
    pose.position = interpolatePosition(channel, time);
    pose.rotation = interpolateRotation(channel, time);
    pose.scale = interpolateScale(channel, time);

    return pose;
}

NodePose blendPose(const NodePose& a, const NodePose& b, float alpha){
    NodePose result;

    result.position = glm::mix(a.position, b.position, alpha);
    result.rotation = glm::normalize(glm::slerp(a.rotation, b.rotation, alpha));
    result.scale = glm::mix(a.scale, b.scale, alpha);

    return result;
}

class SkeletonObject{
    private:
        Assimp::Importer importer;
    public:
        const aiScene* scene;
        Skeleton skeleton;
        std::vector<VertexBoneData> vertexData;
        std::vector<glm::mat4> globalTransforms;
        glm::mat4 meshGlobalTransform = glm::mat4(1.0f);
        std::vector<glm::mat4> finalBoneMatrices;
        glm::mat4 inverseMeshTransform;

        SkeletonObject(const aiScene* scene){
            this->scene = scene;
        }
        
        SkeletonObject(const std::string& filename){
            //Import the fbx file into Assimp
            unsigned int flags =
                aiProcess_Triangulate |
                aiProcess_GenSmoothNormals |
                aiProcess_JoinIdenticalVertices;
            //Get the scene pointer
            scene = importer.ReadFile(filename, flags);
        }

        void extractSkeleton(){
            //Extract the Map and the Skeleton Tree
            skeleton.boneMap = loadBoneInfo(scene, vertexData);
            skeleton.root = loadSkeletonNode(scene->mRootNode, skeleton.boneMap);
            //Extract the Global Transforms
            globalTransforms.resize(skeleton.boneMap.size());
            calculateGLobalTransforms(skeleton.root, glm::mat4(1.0f), globalTransforms);
            getNodeGlobalTransform(skeleton.root, "Plane.001", glm::mat4(1.0f), meshGlobalTransform);
            //Get the Final Matrices
            finalBoneMatrices.resize(skeleton.boneMap.size());
            //Get the Inverse Mesh Transform
            inverseMeshTransform = glm::inverse(meshGlobalTransform);
            for (const auto& [name, info] : skeleton.boneMap) {
                finalBoneMatrices[info.id] = inverseMeshTransform * globalTransforms[info.id] * info.offsetMatrix;
            }
        }

        //Update the Bone matrices each frame
        void updateBoneMatrices(){
            calculateGLobalTransforms(skeleton.root, glm::mat4(1.0f), globalTransforms);

            for(const auto& [name, info]: skeleton.boneMap){
                finalBoneMatrices[info.id] = inverseMeshTransform * globalTransforms[info.id] * info.offsetMatrix;
            }
        }
};

void applyAnimation(SkeletonNode& node, const AnimationClip& clip, double time){
    //Find the channel for this node
    auto it = clip.channels.find(node.name);
    //Apply the transformation for this channel if found
    if(it != clip.channels.end()){
        node.localTransform = interpolateTransform(it->second, time);
    }else{//otherwise switch to original position 
        node.localTransform = node.originalLocalTransform;
    }

    for(auto& child: node.children){
        applyAnimation(child, clip, time);
    }

}

void applyBlendAnimation(SkeletonNode& node, const AnimationClip& clipA, const AnimationClip& clipB, double timeA, double timeB, float alpha){
    //Find the channel for this node
    auto itA = clipA.channels.find(node.name);
    auto itB = clipB.channels.find(node.name);

    bool hasA = itA != clipA.channels.end();
    bool hasB = itB != clipB.channels.end();
    if(!hasA && !hasB){
        node.localTransform = node.originalLocalTransform;
    }else{
        //sample both the poses
        NodePose poseA = hasA?samplePose(itA->second, timeA):node.originalPose;
        NodePose poseB = hasB?samplePose(itB->second, timeB):node.originalPose;
        //Blend both poses
        NodePose result = blendPose(poseA, poseB, alpha);

        node.localTransform = result.getMatrix();
    }

    for(auto& child: node.children){
        applyBlendAnimation(child, clipA, clipB, timeA, timeB, alpha);
    }

}

class AnimationObject{
    private:
        Assimp::Importer importer;
    public:
        std::unordered_map<std::string, AnimationClip> animations;
        SkeletonObject* skeleton;
        const aiScene* scene;
        AnimationObject(const std::string& filename){
            //Import the fbx file into Assimp
            unsigned int flags =
                aiProcess_Triangulate |
                aiProcess_GenSmoothNormals |
                aiProcess_JoinIdenticalVertices |
                aiProcess_LimitBoneWeights;
            //Get the scene pointer
            scene = importer.ReadFile(filename, flags);
            skeleton = new SkeletonObject(scene);
            skeleton->extractSkeleton();
            animations = loadAnimations(scene);
        }

        ~AnimationObject(){
            delete skeleton;
        }
};

void evaluateAnimation(const SkeletonNode& node, const AnimationClip& clip, double time, const glm::mat4& parentTransform, const SkeletonObject& skeleton, std::vector<glm::mat4>& finalMatrices){
    glm::mat4 localTransform = node.originalLocalTransform;
    
    auto it = clip.channels.find(node.name);
    if(it!=clip.channels.end()){
        localTransform = interpolateTransform(it->second, time);
    }

    glm::mat4 globalTransform = parentTransform * localTransform;

    if(node.boneID != -1){
        const auto& info = skeleton.skeleton.boneMap.at(node.name);

        finalMatrices[node.boneID] = skeleton.inverseMeshTransform * globalTransform * info.offsetMatrix;
    }

    for(const auto& child: node.children){
        evaluateAnimation(child, clip, time, globalTransform, skeleton, finalMatrices);
    }
}

void evaluateBlendedAnimation(const SkeletonNode& node,const AnimationClip& clipA,const AnimationClip& clipB,double timeA,double timeB,float alpha,const glm::mat4& parentTransform,const SkeletonObject& skeleton,std::vector<glm::mat4>& finalMatrices){
    //Find the channel for this node
    auto itA = clipA.channels.find(node.name);
    auto itB = clipB.channels.find(node.name);

    bool hasA = itA != clipA.channels.end();
    bool hasB = itB != clipB.channels.end();

    //Calculate blended local transformation
    glm::mat4 localTransform = node.originalLocalTransform;

    if(hasA || hasB){
        //sample both the poses
        NodePose poseA = hasA?samplePose(itA->second, timeA):node.originalPose;
        NodePose poseB = hasB?samplePose(itB->second, timeB):node.originalPose;
        //Blend both poses
        localTransform = blendPose(poseA, poseB, alpha).getMatrix();
    }
    //Calculate global transformation
    glm::mat4 globalTransform = parentTransform * localTransform;

    //Calculate final bone matrix
    if(node.boneID != -1){
        const auto& info = skeleton.skeleton.boneMap.at(node.name);
        finalMatrices[node.boneID] = skeleton.inverseMeshTransform * globalTransform * info.offsetMatrix;
    }

    //Evaluate Children
    for(const auto& child: node.children){
        evaluateBlendedAnimation(child, clipA, clipB, timeA, timeB, alpha, globalTransform, skeleton, finalMatrices);
    }

}
class Animator{
    private:
        AnimationObject& object;
        const AnimationClip* currentClip = nullptr;
        std::vector<glm::mat4> finalBoneMatrices;

        double currentTime = 0.0;
        float playbackSpeed = 1.0f;

        bool looping = true;
        bool playing = false;

        const AnimationClip* nextClip = nullptr;
        double nextTime = 0.0;
        float transitionTime = 0.0f;
        float transitionDuration = 0.0f;
        bool transitioning = false;
        bool nextLooping = true;


    public:
        Animator(AnimationObject& obj): object(obj){
            finalBoneMatrices = obj.skeleton->finalBoneMatrices;
        }

        double advanceTime(const AnimationClip& clip, double time, float deltaTime, bool loop){
            double tps = clip.ticksPerSecond;

            if(tps <= 0.0){
                tps = 25.0;
            }

            if(clip.duration <= 0.0){
                return 0.0;
            }

            time += deltaTime * tps * playbackSpeed;

            if(loop){
                return std::fmod(time, clip.duration);
            }

            return std::min(time, clip.duration);
        }

        bool crossFade(const std::string& name, float duration = 0.25f, bool loop=true){
            auto it = object.animations.find(name);
            if(it==object.animations.end()){
                return false;
            }

            if(transitioning){
                return false;
            }

            if(currentClip == nullptr || duration <= 0.0f){
                return play(name, loop);
            }

            if(currentClip == &it->second){
                return true;
            }

            nextClip = &it->second;
            nextTime = 0.0;

            transitionTime = 0.0f;
            transitionDuration = duration;

            nextLooping = loop;
            transitioning = true;
            playing = true;

            return true;
        }

        bool play(const std::string& name, bool loop = true){
            auto it = object.animations.find(name);

            if(it == object.animations.end()){
                return false;
            }

            currentClip = &it->second;

            currentTime = 0.0;
            looping = loop;
            playing = true;
            transitioning = false;
            nextClip = nullptr;

            return true;
        }

        void update(float deltaTime){
            if(!playing || currentClip == nullptr){
                return;
            }

            currentTime = advanceTime(*currentClip, currentTime, deltaTime, looping);

            if(transitioning){
                nextTime = advanceTime(*nextClip, nextTime, deltaTime, nextLooping);
                transitionTime += deltaTime;

                float alpha = std::clamp(transitionTime/transitionDuration, 0.0f, 1.0f);
                evaluateBlendedAnimation(object.skeleton->skeleton.root, *currentClip, *nextClip, currentTime, nextTime, alpha, glm::mat4(1.0f), *object.skeleton, finalBoneMatrices);

                //Transition Finished
                if(alpha >= 1.0f){
                    currentClip = nextClip;
                    currentTime = nextTime;
                    looping = nextLooping;

                    nextClip = nullptr;
                    transitioning = false;
                }
            }else{
                evaluateAnimation(object.skeleton->skeleton.root, *currentClip, currentTime, glm::mat4(1.0f), *object.skeleton, finalBoneMatrices);
            }

            if(!transitioning && !looping && currentTime>=currentClip->duration){
                playing = false;
            }
        }

        void setSpeed(float speed){
            playbackSpeed = std::max(0.0f, speed);
        }

        void pause(){
            playing = false;
        }

        void resume(){
            if(currentClip != nullptr){
                playing = true;
            }
        }

        bool isPlaying() const {
            return playing;
        }

        const std::vector<glm::mat4>& getBoneMatrices() const {
            return finalBoneMatrices;
        }
};

//helper functions
void printSkeletonNodeHierarchy(
    const SkeletonNode& node,
    const std::string& prefix = "",
    bool isLast = true,
    bool bonesOnly = false
) {
    bool isBone = (node.boneID != -1);

    if (!bonesOnly || isBone) {
        std::cout << prefix;
        if (!prefix.empty()) {
            std::cout << (isLast ? "└── " : "├── ");
        }

        std::cout << node.name;
        if (isBone) {
            std::cout << " [boneID: " << node.boneID << "]";
        } else {
            std::cout << " [node]";
        }
        std::cout << '\n';
    }

    std::string childPrefix = prefix;
    if (!prefix.empty()) {
        childPrefix += (isLast ? "    " : "│   ");
    }

    for (size_t i = 0; i < node.children.size(); ++i) {
        bool childIsLast = (i + 1 == node.children.size());
        printSkeletonNodeHierarchy(node.children[i], childPrefix, childIsLast, bonesOnly);
    }
}

void printBoneHierarchy(const AnimationObject& animObject, bool bonesOnly = false) {
    if (animObject.skeleton == nullptr) {
        std::cout << "AnimationObject has no skeleton.\n";
        return;
    }

    const Skeleton& skel = animObject.skeleton->skeleton;
    std::cout << "Bone Hierarchy (total bones in map: " << skel.boneMap.size() << "):\n";
    printSkeletonNodeHierarchy(skel.root, "", true, bonesOnly);
}

void printAnimationNames(const AnimationObject& animObject) {
    if (animObject.animations.empty()) {
        std::cout << "No animations found.\n";
        return;
    }

    std::cout << "Animations (" << animObject.animations.size() << "):\n";
    for (const auto& [name, clip] : animObject.animations) {
        std::string displayName = name.empty() ? "<unnamed>" : name;
        std::cout << "  - " << displayName
                  << " (duration: " << clip.duration
                  << ", tps: " << clip.ticksPerSecond
                  << ", channels: " << clip.channels.size() << ")\n";
    }
}
#endif