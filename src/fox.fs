#version 430 core

flat in uint material;
flat in int gender;

out vec4 FragColor;

void main(){
    vec3 color = vec3(1.0f);

    if(gender == 1){//Male Fox
        if(material == 0u){//Chest
            color = vec3(0.961f, 0.902f, 0.800f);
        }else if(material == 1u){//Main Fur
            color = vec3(0.851f, 0.545f, 0.271f);
        }else if(material == 2u){//Legs
            color = vec3(0.459f, 0.290f, 0.196f);
        }else if(material == 3u){//Ears
            color = vec3(0.851f, 0.643f, 0.604f);
        }else if(material == 4u){//Nose
            color = vec3(0.286f, 0.208f, 0.180f);
        }else if(material == 5u){//Eyes
            color = vec3(0.161f, 0.137f, 0.122f);
        }else{
            color = vec3(1.0f);
        }
    }else{//Female Fox
        if(material == 0u){//Chest
            color = vec3(0.949f, 0.914f, 0.859f);
        }else if(material == 1u){//Main Fur
            color = vec3(0.788f, 0.608f, 0.451f);
        }else if(material == 2u){//Legs
            color = vec3(0.518f, 0.388f, 0.310f);
        }else if(material == 3u){//Ears
            color = vec3(0.867f, 0.702f, 0.682f);
        }else if(material == 4u){//Nose
            color = vec3(0.349f, 0.271f, 0.243f);
        }else if(material == 5u){//Eyes
            color = vec3(0.188f, 0.165f, 0.157f);
        }else{
            color = vec3(1.0f);
        }
    }

    FragColor = vec4(color, 1.0f);
}