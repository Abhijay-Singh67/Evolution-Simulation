#version 430 core

flat in uint material;

out vec4 FragColor;

void main(){
    vec3 color;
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
    FragColor = vec4(color, 1.0f);
}