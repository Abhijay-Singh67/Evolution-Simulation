#ifndef ANIMAL_KINGDOM_H
#define ANIMAL_KINGDOM_H
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include "skeletalAnimation.h"
#include "objects.h"
#include<random>

extern int GRID_SIZE;

inline thread_local std::mt19937 gen(std::random_device{}());
float randomFloat(float min, float max){
    std::uniform_real_distribution<float> dist(min, max);
    return dist(gen);
}

int randomInt(int min, int max){
    std::uniform_int_distribution<int> dist(min,max);
    return dist(gen);
}

glm::vec3 randomVector(){
    float x = randomFloat(-1,1);
    float y = randomFloat(-1,1);
    float z = randomFloat(-1,1);
    return ((x*x+y*y+z*z) < 1e-6f)?glm::vec3(0,0,-1):glm::normalize(glm::vec3(x,y,z));
}

void decomposeTRS(const glm::mat4& m, glm::vec3& translation, glm::quat& rotation, glm::vec3& scale) {
    // 1. Translation
    translation = glm::vec3(m[3]);

    // 2. Scale
    glm::vec3 col0(m[0]);
    glm::vec3 col1(m[1]);
    glm::vec3 col2(m[2]);

    scale.x = glm::length(col0);
    scale.y = glm::length(col1);
    scale.z = glm::length(col2);

    // Handle negative scale (reflection)
    if (glm::determinant(glm::mat3(m)) < 0.0f) {
        scale.x = -scale.x;
        col0 = -col0;
    }

    // 3. Rotation (guard against zero scale)
    glm::mat3 rotMat(1.0f);
    if (scale.x != 0.0f) rotMat[0] = col0 / scale.x;
    if (scale.y != 0.0f) rotMat[1] = col1 / scale.y;
    if (scale.z != 0.0f) rotMat[2] = col2 / scale.z;

    rotation = glm::quat_cast(rotMat);
}

bool validPosition(glm::vec3 pos, const std::vector<float>& noiseMap){
    if (!std::isfinite(pos.x) || !std::isfinite(pos.z)) {
        return false;
    }
    //Dont go out of Bounds
    if(pos.x <0 || pos.x>=GRID_SIZE || pos.z<0 || pos.z>=GRID_SIZE){
        return false;
    }
    int x = std::floor(pos.x), z = std::floor(pos.z);
    //Dont go into the water
    if(noiseMap[GRID_SIZE*z+x]<0.0f) return false;
    return true;
}

struct MaleRabbit{
    Mesh* mesh;
    Animator* animator;
    glm::mat4* modelMatrix;
    Transform transform;
    //State Variables
    float hunger;
    float thirst;
    float reproductive_urge;
    float HUNGER_THRESHOLD = 100000000000.6f;
    float THIRST_THRESHOLD = 1000000000000000.4f;
    float REPRODUCTION_THRESHOLD = 10000000000000000.55f;

    //Genes
    float speed;
    float eyesight;
    float attractiveness;

    //Other Variables
    int STATE = 0; // 0-> IDLE, 1->MOVING, 2->DEAD
    float stateTimer = 0.0f;
    glm::vec3 moveDir = glm::vec3(0,0,-1);
    int locID;

    MaleRabbit(Mesh* mesh, Animator* animator, glm::mat4* model): mesh(mesh), animator(animator), modelMatrix(model){
        //Initialize the state randomly
        this->hunger = randomFloat(0, 1);
        this->thirst = randomFloat(0, 1);
        this->reproductive_urge = randomFloat(0, 1);
        //Initialize the genes randomly
        this->speed = randomFloat(3.0f, 5.0f);
        this->eyesight = randomFloat(6.0f ,8.5f);
        this->attractiveness = randomFloat(1.0f, 10.0f);
        decomposeTRS(*modelMatrix, transform.position, transform.orientation, transform.scale);
    }

    void update(float deltaTime,const std::vector<float>& noiseMap){
        this->hunger += randomFloat(0.05, 0.1)*deltaTime;
        this->thirst += randomFloat(0.05, 0.1)*deltaTime;
        this->reproductive_urge += randomFloat(0.05, 0.08)*deltaTime;
        if(hunger>HUNGER_THRESHOLD){
            //Find Food
        }else if(thirst>THIRST_THRESHOLD){
            //Find Water
        }else if(reproductive_urge>REPRODUCTION_THRESHOLD){
            //Find Partner
            //Kinda Tough to do ngl :(
        }else{
            //Just Wander around or do nothing
            stateTimer -= deltaTime;//Update the timer
            if(stateTimer<0.0f){
                //Switch states
                STATE = randomFloat(0,1)>0.5f?0:1;
                stateTimer = STATE==0?0.75:1.5;//Stay in idle for 0.75s and run for 1.75s
                if(STATE==1){
                    //Choose a random direction to move in
                    moveDir = randomVector();
                    moveDir.y=0;
                    float d = glm::length(moveDir);
                    if(d < 1e-6f){
                        moveDir = glm::vec3(0,0,-1);
                    }else{
                        moveDir /= d;
                    }
                    animator->crossFade("Armature.001|Armature.001|Run");
                }else{
                    animator->crossFade("Armature.001|Armature.001|Idle");
                }
            }
            if(STATE==1){
                if(!move(moveDir, deltaTime, noiseMap)){
                    //If unable to move switch to being idle
                    STATE = 0;
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    stateTimer = 0.3;
                }
            }
        }
    }

    bool move(glm::vec3 direction, float deltaTime,const std::vector<float>& noiseMap){
        direction.y = 0.0f;
        glm::vec3 newPos = transform.position + direction*speed*deltaTime;
        if(!validPosition(newPos, noiseMap)) return false;
        transform.position = newPos;
        glm::vec3 up(0.0f, 1.0f, 0.0f);

        glm::quat targetRot = glm::quatLookAt(-direction, up);
        // Smooth turning instead of instant snapping
        float turnSpeed = 10.0f;
        transform.orientation = glm::slerp(
            transform.orientation,
            targetRot,
            glm::clamp(turnSpeed * deltaTime, 0.0f, 1.0f)
        );
        // Rebuild the model matrix so the renderer picks up the new TRS
        *modelMatrix = glm::translate(glm::mat4(1.0f), transform.position) * glm::mat4_cast(transform.orientation) * glm::scale(glm::mat4(1.0f), transform.scale);
        return true;
    }
};

#endif