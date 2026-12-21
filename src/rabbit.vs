#version 430 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in uint aMaterial;
layout(location = 3) in ivec4 aBoneIDs;
layout(location = 4) in vec4 aWeights;
layout (location = 5) in int aMaleIndex;
layout (location = 6) in int aFemaleIndex;

uniform mat4 view;
uniform mat4 projection;
uniform mat4 globalMeshTransform;
layout(std430, binding = 0) readonly buffer BoneBuffer {
    mat4 boneMatrices[];
};
layout(std430, binding = 1) readonly buffer ModelBuffer{
    mat4 modelMatrices[];
};

uniform int bonesPerInstance;
uniform int isMale;

flat out uint material;
flat out int gender;

void main(){
    gender = isMale;
    vec4 skinnedPos = vec4(0.0f);
    float totalWeight = 0.0f;

    int instanceID = isMale==1?aMaleIndex:aFemaleIndex;

    for(int i=0; i<4; i++){
        int id = aBoneIDs[i];
        if(id<0 || id>=bonesPerInstance){
            continue;
        }
        float weight = aWeights[i];

        int index = instanceID * bonesPerInstance + id;
        skinnedPos += weight * boneMatrices[index] * vec4(aPos, 1.0f);
        totalWeight += weight;
    }

    if(totalWeight>0.0f){
        skinnedPos /= totalWeight;
    }else{
        skinnedPos = vec4(aPos, 1.0f);
    }

    vec4 worldPos = modelMatrices[instanceID] * globalMeshTransform * skinnedPos;
    material = aMaterial;
    gl_Position = projection * view * worldPos;
}