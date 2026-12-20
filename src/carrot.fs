#version 430 core

flat in uint material;

out vec4 FragColor;

void main(){
    vec3 color;
    if(material == 0u){
        color = vec3(0.93, 0.57, 0.13);
    }else if(material == 1u){
        color = vec3(0.24, 0.56, 0.18);
    }else{
        color = vec3(1.0f);
    }
    FragColor = vec4(color, 1.0f);
}