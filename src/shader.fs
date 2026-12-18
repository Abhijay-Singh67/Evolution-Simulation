#version 430 core

in vec3 fragPos;
in float noiseValue;

out vec4 FragColor;

float random(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7)))* 43758.5453);
}

void main(){
    //To fix the transition between land and water
    if (fragPos.y > -0.5f && fragPos.y < 0.0f) {
        FragColor = vec4(0.918f, 0.835f, 0.514f, 1.0f);
        return;
    }
    vec4 color;
    if(noiseValue>=4.0f){//HighLands
        color = vec4(0.392f, 0.608f, 0.204f, 1.0f);
    }else if(noiseValue>=3.5f){//Dense Grass
        color = vec4(0.482f, 0.678f, 0.239f, 1.0f);
    }else if(noiseValue>=0.5f){//Grass
        color = vec4(0.573f, 0.733f, 0.286f, 1.0f);
    }else if(noiseValue>=0.25f){//Light Grass
        color = vec4(0.855f, 0.875f, 0.475f, 1.0f);
    }else if(noiseValue>=0.0f){//Sand
        color = vec4(0.918f, 0.835f, 0.514f, 1.0f);
    }else if(noiseValue>=-1.0f){//Shallow Water
        color = vec4(0.400f, 0.718f, 0.914f, 1.0f);
    }else{//Deep Water
        color = vec4(0.259f, 0.612f, 0.859f, 1.0f);
    }

    //Color Variation
    vec2 tile = floor(fragPos.xz);
    float variation = random(tile);
    float shade = mix(0.98, 1.02, variation);
    color.rgb *= shade;

    //Directional Lighting
    vec3 normal = normalize(cross(dFdx(fragPos), dFdy(fragPos)));
    vec3 lightDir = normalize(vec3(0.5, 1.0, 0.3));
    float diffuse = max(dot(normal, lightDir), 0.0);
    float lighting = 0.55 + 0.45 * diffuse;
    color.rgb *= lighting;
    
    FragColor = color;
}