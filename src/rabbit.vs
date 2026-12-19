#version 430 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in uint aMaterial;
layout(location = 3) in ivec4 aBoneIDs;
layout(location = 4) in vec4 aWeights;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat4 boneMatrices[20];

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

        skinnedPos += weight * boneMatrices[id] * vec4(aPos, 1.0f);
        totalWeight += weight;
    }

    if(totalWeight>0.0f){
        skinnedPos /= totalWeight;
    }else{
        skinnedPos = vec4(aPos, 1.0f);
    }

    material = aMaterial;
    gl_Position = projection * view * model * skinnedPos;
}