#version 430 core

flat in uint material;
flat in int gender;

out vec4 FragColor;

void main(){
    vec3 color;
    if(gender == 1){//Male Rabbit
        if(material == 0u){//Brown (warmer, lighter milk-chocolate/tan)
            color = vec3(0.58f, 0.39f, 0.22f);
        }else if(material == 1u){//OffWhite (brighter warm cream)
            color = vec3(0.88f, 0.89f, 0.81f);
        }else if(material == 2u){//White (slightly softened so it doesn't blow out)
            color = vec3(0.97f, 0.97f, 0.95f);
        }else if(material == 3u){//Pink (brighter pastel nose)
            color = vec3(0.89f, 0.45f, 0.60f);
        }else if(material == 4u){//Black (soft charcoal so the eyes don't look like flat holes)
            color = vec3(0.10f, 0.10f, 0.12f);
        }else{
            color = vec3(1.0f);
        }
    }else{//Female Rabbit
        if(material == 0u){//Brown (warmer, lighter milk-chocolate/tan)
            color = vec3(0.651, 0.639, 0.627);
        }else if(material == 1u){//OffWhite (brighter warm cream)
            color = vec3(0.820, 0.800, 0.773);
        }else if(material == 2u){//White (slightly softened so it doesn't blow out)
            color = vec3(0.949, 0.914, 0.863);
        }else if(material == 3u){//Pink (brighter pastel nose)
            color = vec3(0.718, 0.486, 0.533);
        }else if(material == 4u){//Black (soft charcoal so the eyes don't look like flat holes)
            color = vec3(0.141, 0.137, 0.149);
        }else{
            color = vec3(1.0f);
        }
    }
        
    FragColor = vec4(color, 1.0f);
}