#ifndef ANIMAL_KINGDOM_H
#define ANIMAL_KINGDOM_H
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include "skeletalAnimation.h"
#include "objects.h"
#include<random>
#include "gridSearch.h"

extern int GRID_SIZE;

struct BirthEvent{
    int motherIndex;
    int fatherIndex;
    int numChildren;

    BirthEvent(int m, int f, int n) : motherIndex(m), fatherIndex(f), numChildren(n){}
};

struct MatingEvent{
    int maleIndex;
    int femaleIndex;

    MatingEvent(int m, int f) : maleIndex(m), femaleIndex(f){}
};

int spatialHash(const glm::vec3& pos){
    int x = static_cast<int>(std::floor(pos.x));
    int z = static_cast<int>(std::floor(pos.z));

    if(x < 0 || x >= GRID_SIZE ||
       z < 0 || z >= GRID_SIZE){
        return -1;
    }

    return z * GRID_SIZE + x;
}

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

struct Rabbit{
    Mesh* mesh;
    Animator* animator;
    glm::mat4* modelMatrix;
    Transform transform;
    //State Variables
    float hunger;
    float thirst;
    float reproductive_urge;
    float HUNGER_THRESHOLD = randomFloat(1.8,2.1);
    float THIRST_THRESHOLD = randomFloat(1.8,2.1);
    float REPRODUCTION_THRESHOLD;
    bool child = false;
    float childTimer = 0.0f;

    //Genes
    float speed;
    float eyesight;
    float attractiveness;
    float gestation_period;

    //Other Variables
    int STATE = 0; // 0-> IDLE, 1->MOVING, 2->DEAD
    float stateTimer = 0.0f;
    glm::vec3 moveDir = glm::vec3(0,0,-1);
    int locID;
    float escapeTimer = 0.0f;
    bool triedMating = false;
    bool matedSuccessfully = false;
    int matePartnerID = -1;
    float restTimer = 0.0f;

    Rabbit(Mesh* mesh, Animator* animator, glm::mat4* model): mesh(mesh), animator(animator), modelMatrix(model){
        //Initialize the state randomly
        this->hunger = randomFloat(0, 1);
        this->thirst = randomFloat(0, 1);
        this->reproductive_urge = randomFloat(0, 1);
        //Initialize the genes randomly
        this->speed = randomFloat(3.0f, 5.0f);
        this->eyesight = randomFloat(4.0f ,6.0f);
        this->attractiveness = randomFloat(0.0f, 10.0f);
        this->gestation_period = randomFloat(3, 8);
        decomposeTRS(*modelMatrix, transform.position, transform.orientation, transform.scale);
    }

    void wander(float time){
        //Choose a random direction to move in
        STATE = 1; //Set state to running
        stateTimer = time; //Stay in run for 1.75s
        float theta  = randomFloat(0.0f, 6.2831853f);
        moveDir = glm::vec3(std::cos(theta), 0.0f, std::sin(theta));
        animator->crossFade("Armature.001|Armature.001|Run");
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

    void updateMetabolism(float deltaTime, float pregnancyProgress = 0.0f){
        float speedFactor = speed / 4.0f;
        speedFactor *= speedFactor;
        float activity = (STATE == 1) ? 1.0f : 0.0f;
        float growth = child ? 1.0f : 0.0f;

        float hungerRate =0.04f +0.035f * activity * speedFactor +0.06f * growth +0.20f * pregnancyProgress;
        float thirstRate =0.04f +0.035f * activity * speedFactor +0.03f * growth +0.12f * pregnancyProgress;

        hunger += hungerRate * deltaTime;
        thirst += thirstRate * deltaTime;
    }
};
struct MaleRabbit : public Rabbit{

    MaleRabbit(Mesh* mesh, Animator* animator, glm::mat4* model): Rabbit(mesh, animator, model){
        REPRODUCTION_THRESHOLD = randomFloat(3, 5);
    }

    std::pair<int,int> update(float deltaTime,const std::vector<float>& noiseMap, std::unordered_map<int, std::vector<std::pair<glm::vec4,int>>>& spatialHash, std::vector<GridOffset>& circularOffsets){
        updateMetabolism(deltaTime);
        this->reproductive_urge += randomFloat(0.05, 0.08)*deltaTime;
        if(child){
            reproductive_urge = 0;
            childTimer -= deltaTime;
            if(childTimer <= 0.0f){
                child = false;
                std::cout<<"Rabbit "<<locID<<" grew up.\n";
                transform.scale = glm::vec3(0.003f);
                childTimer = 0.0f;
                *modelMatrix =glm::translate(glm::mat4(1.0f), transform.position) *glm::mat4_cast(transform.orientation) *glm::scale(glm::mat4(1.0f), transform.scale);
            }
        }
        if(triedMating){
            if(matedSuccessfully){
                reproductive_urge = 0;
                hunger += randomFloat(1,1.5);
                thirst += randomFloat(1.5, 2.3);
                restTimer = randomFloat(1.5f, 2.0f);
                STATE = 0;
                animator->crossFade("Armature.001|Armature.001|Idle");
                std::cout<<"Male Rabbit"<<this->locID<<" mated with Female Rabbit "<<matePartnerID<<"\n";
            }else{
                reproductive_urge *= 0.7f;
                escapeTimer = randomFloat(2.0f, 4.0f);
                wander(escapeTimer);
            }
        }
        triedMating = false;
        matedSuccessfully = false;
        if(restTimer > 0.0f){
            restTimer -= deltaTime;
            return {0, 0};
        }
        if(escapeTimer > 0.0f){
            escapeTimer -=deltaTime;

            if(!move(moveDir, deltaTime, noiseMap)){
                wander(1.5f);
            }

            return {0,0};
        }
        stateTimer -= deltaTime;//Update the timer
        //Perform the perception search once
        PerceptionResult res = perceptionSearch(transform.position, eyesight, GRID_SIZE, spatialHash, circularOffsets, noiseMap);

        //Make decision on what you want to do
        if(hunger>HUNGER_THRESHOLD){
            //Find Food
            //Look to see if you can find some food in the eyesight radius
            if(res.foundCarrot){
                glm::vec3 dir = res.closestCarrotPos - transform.position;
                dir.y = 0;//Make sure since carrots are at some y offset
                //Move in the direction of food
                if(res.closestCarrotDistSq>0.25f){//Carrot is far
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade("Armature.001|Armature.001|Run");
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer);
                    }
                }else{
                    //Reached the carrot
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 1.0f);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    //Eat the Carrot
                    //Decrease Hunger
                    hunger -= randomFloat(0.7,1.6);
                    //Increase thirst
                    thirst += randomFloat(0.6, 0.9);
                    std::cout<<"Rabbit "<<this->locID<<" ate a carrot.\n";
                    return {1,res.closestCarrotLocID};
                }
            }else if(stateTimer <= 0.0f){
                //Look for the carrot randomly
                wander(1.5f);
            }
        }else if(thirst>THIRST_THRESHOLD){
            //Find Water
            //Look to see if there is a water source in eyesight
            if(res.foundWater){
                glm::vec3 dir = res.closestWaterPos - transform.position;
                dir.y = 0;
                //Move in the direction of water
                if(res.closestWaterDistSq > 0.25f){//Water is far go there
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade("Armature.001|Armature.001|Run");
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer);
                    }
                }else{
                    //Reached the water source
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 1.0f);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    //Drink water
                    //Decrease thirst
                    thirst -= randomFloat(1.2, 1.7);
                    std::cout<<"Rabbit "<<this->locID<<" drank water.\n";
                }
            }else if(stateTimer <= 0.0f){
                //Look for water randomly
                wander(1.5f);
            }
        }else if(reproductive_urge>REPRODUCTION_THRESHOLD){
            //Find Partner
            //Look to see if there is a female in eyesight
            if(res.foundFemale){
                glm::vec3 dir = res.closestFemalePos - transform.position;
                dir.y = 0;
                //Move in the direction of the female
                if(res.closestFemaleDistSq > 0.25f){//Female is far away
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade("Armature.001|Armature.001|Run");
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer);
                    }
                }else{
                    //Reached the female
                    STATE = 0;
                    stateTimer = randomFloat(1.5f, 2.0f);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    //Try to mate
                    triedMating = true;
                    return {2, res.closestFemaleLocID};
                }
            }else if(stateTimer <= 0.0f){
                //Look for female randomly
                wander(1.5f);
            }
        }else{
            //Just Wander around or do nothing
            if(stateTimer<0.0f){
                //Switch states
                if(randomFloat(0,1)>0.5f){
                    //Just Wander around
                    wander(1.5);
                }else{
                    STATE = 0;
                    stateTimer = randomFloat(0.75,2);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                }
            }
        }

        //Execute Movement EVERY FRAME
        if(STATE == 1){
            animator->crossFade("Armature.001|Armature.001|Run");

            if(!move(moveDir, deltaTime, noiseMap)){
                STATE = 0;
                stateTimer = 0.5f;
                animator->crossFade("Armature.001|Armature.001|Idle");
            }
        }else if(STATE == 0){
            animator->crossFade("Armature.001|Armature.001|Idle");
        }

        return {0,0};//Flag 0 means everything is okay
    }
};

struct FemaleRabbit : public Rabbit{
    
    //Female specific properties
    bool pregnant = false;
    float pregnancyTimer = 0.0f;

    FemaleRabbit(Mesh* mesh, Animator* animator, glm::mat4* model): Rabbit(mesh, animator, model){
        REPRODUCTION_THRESHOLD = randomFloat(4, 8);
    }

    std::pair<int,int> update(float deltaTime,const std::vector<float>& noiseMap, std::unordered_map<int, std::vector<std::pair<glm::vec4,int>>>& spatialHash, std::vector<GridOffset>& circularOffsets){
        float pregnancyProgress = pregnant? glm::clamp(1.0f - pregnancyTimer / gestation_period,0.0f, 1.0f): 0.0f;
        updateMetabolism(deltaTime, pregnancyProgress);
        this->reproductive_urge += pregnant?0:randomFloat(0.03, 0.06)*deltaTime;
        if(child){
            reproductive_urge = 0;
            childTimer -= deltaTime;
            if(childTimer <= 0.0f){
                child = false;
                std::cout<<"Rabbit "<<locID<<" grew up.\n";
                transform.scale = glm::vec3(0.003f);
                childTimer = 0.0f;
                *modelMatrix =glm::translate(glm::mat4(1.0f), transform.position) *glm::mat4_cast(transform.orientation) *glm::scale(glm::mat4(1.0f), transform.scale);
            }
        }
        if(pregnant){
            pregnancyTimer -= deltaTime;
            if(pregnancyTimer <= 0.0f){
                pregnant = false;
                pregnancyTimer = 0.0f;

                STATE = 0;
                escapeTimer = 0.0f;
                restTimer = randomFloat(2.0f, 3.0f);

                animator->crossFade("Armature.001|Armature.001|Idle");
                return {3,matePartnerID};
            }
        }
        if(triedMating){
            if(matedSuccessfully){
                reproductive_urge = 0;
                hunger += randomFloat(1,1.5);
                thirst += randomFloat(1.5, 2.3);
                restTimer = randomFloat(1.5f, 2.0f);
                STATE = 0;
                animator->crossFade("Armature.001|Armature.001|Idle");
                std::cout<<"Female Rabbit"<<this->locID<<" mated with Male Rabbit"<<matePartnerID<<"\n";
            }else{
                reproductive_urge *= 0.7f;
                escapeTimer = randomFloat(2.0f, 4.0f);
                wander(escapeTimer);
            }
        }
        triedMating = false;
        matedSuccessfully = false;
        if(restTimer > 0.0f){
            restTimer -= deltaTime;
            return {0, 0};
        }
        if(escapeTimer > 0.0f){
            escapeTimer -=deltaTime;

            if(!move(moveDir, deltaTime, noiseMap)){
                wander(1.5f);
            }

            return {0,0};
        }
        stateTimer -= deltaTime;//Update the timer
        //Perform the perception search once
        PerceptionResult res = perceptionSearch(transform.position, eyesight, GRID_SIZE, spatialHash, circularOffsets, noiseMap);

        //Make decision on what you want to do
        if(hunger>HUNGER_THRESHOLD){
            //Find Food
            //Look to see if you can find some food in the eyesight radius
            if(res.foundCarrot){
                glm::vec3 dir = res.closestCarrotPos - transform.position;
                dir.y = 0;//Make sure since carrots are at some y offset
                //Move in the direction of food
                if(res.closestCarrotDistSq>0.25f){//Carrot is far
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade("Armature.001|Armature.001|Run");
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer);
                    }
                }else{
                    //Reached the carrot
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 1.0f);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    //Eat the Carrot
                    //Decrease Hunger
                    hunger -= randomFloat(0.7,1.6);
                    //Increase thirst
                    thirst += randomFloat(0.6, 0.9);
                    std::cout<<"Rabbit "<<this->locID<<" ate a carrot.\n";
                    return {1,res.closestCarrotLocID};
                }
            }else if(stateTimer <= 0.0f){
                //Look for the carrot randomly
                wander(1.5f);
            }
        }else if(thirst>THIRST_THRESHOLD){
            //Find Water
            //Look to see if there is a water source in eyesight
            if(res.foundWater){
                glm::vec3 dir = res.closestWaterPos - transform.position;
                dir.y = 0;
                //Move in the direction of water
                if(res.closestWaterDistSq > 0.25f){//Water is far go there
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade("Armature.001|Armature.001|Run");
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer);
                    }
                }else{
                    //Reached the water source
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 1.0f);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    //Drink water
                    //Decrease thirst
                    thirst -= randomFloat(1.2, 1.7);
                    std::cout<<"Rabbit "<<this->locID<<" drank water.\n";
                }
            }else if(stateTimer <= 0.0f){
                //Look for water randomly
                wander(1.5f);
            }
        }else if(!pregnant && reproductive_urge>REPRODUCTION_THRESHOLD){
            //Find Partner
            //Look to see if there is a male in eyesight
            if(res.foundMale){
                glm::vec3 dir = res.closestMalePos - transform.position;
                dir.y = 0;
                //Move in the direction of the male
                if(res.closestMaleDistSq > 0.25f){//Male is far away
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade("Armature.001|Armature.001|Run");
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer);
                    }
                }else{
                    //Reached the male
                    STATE = 0;
                    stateTimer = randomFloat(1.5f, 2.0f);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    //Try to mate
                    triedMating = true;
                    return {2, res.closestMaleLocID};
                }
            }else if(stateTimer <= 0.0f){
                //Look for male randomly
                wander(1.5f);
            }
        }else{
            //Just Wander around or do nothing
            if(stateTimer<0.0f){
                //Switch states
                if(randomFloat(0,1)>0.5f){
                    //Just Wander around
                    wander(1.5);
                }else{
                    STATE = 0;
                    stateTimer = randomFloat(0.75,2);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                }
            }
        }

        //Execute Movement EVERY FRAME
        if(STATE == 1){
            animator->crossFade("Armature.001|Armature.001|Run");

            if(!move(moveDir, deltaTime, noiseMap)){
                STATE = 0;
                stateTimer = 0.5f;
                animator->crossFade("Armature.001|Armature.001|Idle");
            }
        }else if(STATE == 0){
            animator->crossFade("Armature.001|Armature.001|Idle");
        }

        return {0,0};//Flag 0 means everything is okay
    }
};
#endif