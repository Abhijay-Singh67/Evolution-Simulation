#version 430 core

in vec3 normal;
in vec3 fragPos;
in vec3 color;

out vec4 FragColor;

void main(){

    //Directional Lighting
    vec3 normal = normalize(cross(dFdx(fragPos), dFdy(fragPos)));
    vec3 lightDir = normalize(vec3(0.5, 1.0, 0.3));
    float diffuse = max(dot(normal, lightDir), 0.0);
    float lighting = 0.55 + 0.45 * diffuse;

    FragColor = vec4(color.rgb*lighting,1.0f);
}