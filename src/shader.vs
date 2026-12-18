#version 430 core
layout (location = 0) in vec3 aPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform float seaLevel;

out vec3 fragPos;
out float noiseValue;

void main()
{
    float noise = aPos.y;
    noiseValue = noise;
    vec3 pos = vec3(aPos.x,noise<=0.0f?-0.5f:0.0f,aPos.z);
    fragPos = pos;
    gl_Position = projection * view * model * vec4(pos, 1.0);
}
