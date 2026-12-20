#version 430 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in uint aMaterial;
layout (location = 3) in vec4 aInstanceData;

uniform mat4 view;
uniform mat4 projection;
uniform float scale;

flat out uint material;

void main(){
    material = aMaterial;
    vec3 worldPos = aInstanceData.xyz + aPos*scale;
    gl_Position = projection * view * vec4(worldPos,1.0f);
}