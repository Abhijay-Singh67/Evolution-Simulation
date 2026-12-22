#version 430 core

flat in uint material;
flat in int gender;

out vec4 FragColor;

void main(){
    vec3 color = vec3(1.0f);

    if(gender == 1){ // Male Fox
        if(material == 0u){ // Chest
            color = vec3(0.961f, 0.902f, 0.800f);
        }else if(material == 1u){ // Main Fur
            color = vec3(0.851f, 0.545f, 0.271f);
        }else if(material == 2u){ // Legs
            color = vec3(0.459f, 0.290f, 0.196f);
        }else if(material == 3u){ // Ears
            color = vec3(0.851f, 0.643f, 0.604f);
        }else if(material == 4u){ // Nose
            color = vec3(0.286f, 0.208f, 0.180f);
        }else if(material == 5u){ // Eyes
            color = vec3(0.161f, 0.137f, 0.122f);
        }else{
            color = vec3(1.0f);
        }
    }

    FragColor = vec4(color, 1.0f);
}