#version 430 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aColor;
layout (location = 3) in vec2 aInstancePos;

out vec3 normal;
out vec3 fragPos;
out vec3 color;

uniform mat4 view;
uniform mat4 projection;

float random(vec2 seed) {
    return fract(sin(dot(seed, vec2(12.9898, 78.233)))
                 * 43758.5453);
}

float randomRange(vec2 seed, float minVal, float maxVal) {
    return mix(minVal, maxVal, random(seed));
}

void main(){
    color = aColor;
    float size = randomRange(vec2(float(gl_InstanceID), 42.0f), 0.003f, 0.005f);
    vec3 pos = aPos*size + vec3(aInstancePos.x,0,aInstancePos.y);
    fragPos = pos.xyz;
    gl_Position = projection * view * vec4(pos, 1.0f);
}