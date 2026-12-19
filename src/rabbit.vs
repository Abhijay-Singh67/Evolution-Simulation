#version 430 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in uint aMaterial;
layout(location = 3) in ivec4 aBoneIDs;
layout(location = 4) in vec4 aWeights;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
layout(std430, binding = 0) readonly buffer BoneBuffer {
    mat4 boneMatrices[];
};

uniform int bonesPerInstance;

flat out uint material;

void main(){

    vec4 skinnedPos = vec4(0.0f);
    float totalWeight = 0.0f;

    for(int i=0; i<4; i++){
        int id = aBoneIDs[i];
        if(id<0 || id>=20){
            continue;
        }
        float weight = aWeights[i];

        int index = gl_InstanceID * bonesPerInstance + id;
        skinnedPos += weight * boneMatrices[index] * vec4(aPos, 1.0f);
        totalWeight += weight;
    }

    if(totalWeight>0.0f){
        skinnedPos /= totalWeight;
    }else{
        skinnedPos = vec4(aPos, 1.0f);
    }

    vec3 instanceOffset = vec3(
        float(gl_InstanceID % 10) * 3.0,
        0.0,
        float(gl_InstanceID / 10) * 3.0
    );

    vec4 worldPos = model * skinnedPos;
    worldPos.xyz += instanceOffset;
    material = aMaterial;
    gl_Position = projection * view * worldPos;
}