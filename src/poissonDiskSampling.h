#ifndef POISSON_DISK_SAMPLING
#define POISSON_DISK_SAMPLING

#include<vector>
#include <glm/glm.hpp>
#include <random>

glm::vec2 pointOnAnnulus(glm::vec2 point, float radius, std::mt19937& gen){
    float x = point.x, z = point.y;
    float PI = 3.14159265359f;
    std::uniform_real_distribution<float> dist(0.0f, 1.0f);
    float theta = dist(gen)*2*PI;
    float d = radius*std::sqrt(1+3*dist(gen));
    return glm::vec2(x+d*std::cos(theta), z+d*std::sin(theta));//{x,z}
}

class PoissonDiskSampling{
    public:
        static void generatePoints(std::vector<glm::vec2>& points, float width, float height, float radius, int k = 30, unsigned int seed = 42){
            points.clear();
            //Setup random number distribution
            std::mt19937 gen(seed);
            std::uniform_real_distribution<float> dist(0.0f, 1.0f);
            //Setup the active List
            std::vector<glm::vec2> activeList;
            //Sample an initial point
            float X = dist(gen)*width, Z = dist(gen)*height;
            //Push it into the active list
            points.push_back(glm::vec2(X,Z));
            activeList.push_back(glm::vec2(X,Z));
            //Generate samples while the active list is not empty
            while(!activeList.empty()){
                std::uniform_int_distribution<int> pick(0,activeList.size()-1);
                //Pick out a random point from the list
                int index = pick(gen);
                //Try upto 30 times to generate a good candidate
                bool found = false;
                for(int i=0; i<k; i++){
                    //Generate a random point on the annulus centered at this point
                    glm::vec2 candidate = pointOnAnnulus(activeList[index], radius, gen);
                    if (candidate.x < 0.0f || candidate.x >= width || candidate.y < 0.0f || candidate.y >= height){
                        continue;
                    }
                    bool pass = true;//Check if candidate passes the test
                    for(const auto& p:points){
                        glm::vec2 d = p - candidate;
                        if(glm::dot(d,d)<radius*radius){
                            pass = false;
                            break;
                        }
                    }
                    if(pass){
                        activeList.push_back(candidate);
                        points.push_back(candidate);
                        found = true;
                        break;
                    }
                }

                //If no candidate found after 30 tries remove the point from the active list
                if(!found){
                    activeList[index] = activeList.back();
                    activeList.pop_back();
                }
            }
        }
};
#endif