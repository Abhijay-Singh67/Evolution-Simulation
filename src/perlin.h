#ifndef PERLIN_H
#define PERLIN_H
#include<vector>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include<random>
#include<algorithm>
#include<cmath>

class PerlinNoise2D{
    private:
    std::vector<glm::vec2> g = {{1,1},{-1,1},{1,-1},{-1,-1},{1,0},{-1,0},{0,1},{0,-1}};
    std::vector<int> perm;
    int hash(int i, int j){
        return perm[perm[i&255]+j&255];
    }

    float fade(float t) {
        return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
    }

    float lerp(float a, float b, float w) {
        return a + w * (b - a);
    }

    public:
        PerlinNoise2D(int seed = 42){
            for(int i=0; i<256; i++) perm.push_back(i);
            std::mt19937 gen(seed);
            std::shuffle(perm.begin(), perm.end(), gen);
            for(int i=0; i<256;i++) perm.push_back(perm[i]);
        }

        float evaluate(float x, float z){ //Results between -1 and 1
            float fx = std::floorf(x), fz = std::floorf(z);
            float i = (int)fx;
            float j = (int)fz;
            float u = x - fx, v = z - fz;
            glm::vec2 uv = glm::vec2(u,v);
            glm::vec2 g00 = g[hash(i,j)&7];
            glm::vec2 g10 = g[hash(i+1,j)&7];
            glm::vec2 g01 = g[hash(i,j+1)&7];
            glm::vec2 g11 = g[hash(i+1,j+1)&7];

            float s00 = glm::dot(g00, uv);
            float s10 = glm::dot(g10, uv - glm::vec2(1.0f, 0.0f));
            float s01 = glm::dot(g01, uv - glm::vec2(0.0f, 1.0f));
            float s11 = glm::dot(g11, uv - glm::vec2(1.0f, 1.0f));

            float uSmooth = fade(u);
            float vSmooth = fade(v);

            float nBottom = lerp(s00,s10,uSmooth);
            float nTop = lerp(s01,s11,uSmooth);

            float result = lerp(nBottom, nTop, vSmooth);

            return result;
        }
};

class FractalBrownianMotion{
    public:
        int octaves;
        float BASE_FREQ;
        float PERSISTENCE;
        float LACUNARITY;
        PerlinNoise2D* perlin;
    
        FractalBrownianMotion(int octaves, float base_frequency, float persistence, float lacunarity, int seed = 42){
            this->octaves = octaves;
            this->BASE_FREQ = base_frequency;
            this->PERSISTENCE = persistence;
            this->LACUNARITY = lacunarity;
            this->perlin = new PerlinNoise2D(seed);
        }

        float evaluate(float x, float z){
            float height = 0;
            for(int octave=0; octave<octaves; octave++){
                float lac = std::powf(LACUNARITY,octave);
                height+=std::powf(PERSISTENCE,octave)*perlin->evaluate(BASE_FREQ*lac*x,BASE_FREQ*lac*z);
            }
            float normFactor = (1-std::powf(PERSISTENCE,octaves))/(1-PERSISTENCE);
            return height/normFactor;
        }
};

#endif