#version 430 core

in vec3 normal;
in vec3 fragPos;
flat in uint material;

out vec4 FragColor;

void main(){

    vec3 color;

    if(material==0u){
        color = vec3(0.475f, 0.314f, 0.208f);
    }else if(material==1u){
        color = vec3(0.482f, 0.678f, 0.239f);
    }else{
        color = vec3(1.0f, 1.0f, 1.0f);
    }

    //Directional Lighting
    vec3 normal = normalize(cross(dFdx(fragPos), dFdy(fragPos)));
    vec3 lightDir = normalize(vec3(0.5, 1.0, 0.3));
    float diffuse = max(dot(normal, lightDir), 0.0);
    float lighting = 0.55 + 0.45 * diffuse;

    FragColor = vec4(color.rgb*lighting,1.0f);
}