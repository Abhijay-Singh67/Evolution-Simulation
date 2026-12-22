#ifndef ANIMAL_KINGDOM_H
#define ANIMAL_KINGDOM_H
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include "skeletalAnimation.h"
#include "objects.h"
#include<random>
#include<cstdint>
#include<cfloat>
#include "gridSearch.h"

extern int GRID_SIZE;

enum class Species{
    Rabbit,
    Fox
};

struct AnimalHandle{
    Species species = Species::Rabbit;
    int index = -1;
    uint64_t generation = 0;
};

struct Genes{
    float speed = 0.0f;
    float eyesight = 0.0f;
    float attractiveness = 0.0f;
    float gestation_period = 0.0f;
};

struct BirthEvent{
    AnimalHandle mother;
    Genes fatherGenes;
    int numChildren;
};

struct MatingEvent{
    AnimalHandle male;
    AnimalHandle female;
};

struct HuntEvent{
    AnimalHandle fox;
    AnimalHandle prey;
};

struct ReproductionConfig{
    float minSpeed, maxSpeed;
    float minEyesight, maxEyesight;
    float minGestation, maxGestation;
    float minChildScale, maxChildScale;
    float minChildTime, maxChildTime;
    int minChildren, maxChildren;
    std::string idleAnim;
};

const ReproductionConfig rabbitReproduction = {
    1.0f, 8.0f, //Speed
    2.0f, 12.0f, //Eyesight
    3.0f, 8.0f, //Gestation
    0.0008f, 0.001f, //Child Scale
    10.0f, 15.0f, //Child Time
    1, 7, //Number of Children
    "Armature.001|Armature.001|Idle"
};

const ReproductionConfig foxReproduction = {
    4.5f, 10.0f, //Speed
    3.0f, 12.0f, //Eyesight
    8.0f, 14.0f, //Gestation
    0.35f, 0.45f, //Child Scale
    15.0f, 25.0f, //Child Time
    1, 3, //Number of Children
    "Fox_idle"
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

struct Animal{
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
    float HUNGER_DEATH_THRESHOLD;
    bool child = false;
    float childTimer = 0.0f;
    bool dead = false;

    //Genes
    float speed;
    float eyesight;
    float attractiveness;
    float gestation_period;

    //Other Variables
    int STATE = 0; // 0-> IDLE, 1->MOVING, 2->DEAD
    float stateTimer = 0.0f;
    glm::vec3 moveDir = glm::vec3(0,0,-1);
    int locID = -1;
    float escapeTimer = 0.0f;
    bool triedMating = false;
    bool matedSuccessfully = false;
    AnimalHandle matePartner;
    float restTimer = 0.0f;
    float deathTimer = 0.0f;

    Animal(Mesh* mesh, Animator* animator, glm::mat4* model): mesh(mesh), animator(animator), modelMatrix(model){
        decomposeTRS(*modelMatrix, transform.position, transform.orientation, transform.scale);
    }

    void wander(float time, const std::string& wanderAnim, int state){
        //Choose a random direction to move in
        STATE = state; //Set state 
        stateTimer = time; //Stay in run for 1.75s
        float theta  = randomFloat(0.0f, 6.2831853f);
        moveDir = glm::vec3(std::cos(theta), 0.0f, std::sin(theta));
        animator->crossFade(wanderAnim);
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

    bool fleeFromPredator(glm::vec3 predatorPos, float deltaTime, const std::vector<float>& noiseMap, const std::string& runAnim, const std::string& idleAnim){
        //Calculate the direction away from the predator
        glm::vec3 dir = transform.position - predatorPos;
        dir.y = 0.0f;

        //Handle overlapping positions
        if(glm::dot(dir,dir)<1e-6f){
            float theta = randomFloat(0.0f, 6.2831853f);
            dir = glm::vec3(std::cos(theta),0.0f,std::sin(theta));
        }else{
            dir = glm::normalize(dir);
        }

        //Cancel any ongoing rest
        restTimer = 0.0f;
        escapeTimer = 3.0f;
        stateTimer = 0.0f;

        //Try alternative directions if terrain blocks the escape
        const float angles[] = {0.0f,30.0f,-30.0f,60.0f,-60.0f,90.0f,-90.0f};

        for(float angle:angles){
            float theta = glm::radians(angle);

            glm::vec3 newDir = glm::vec3(dir.x*std::cos(theta)-dir.z*std::sin(theta),0.0f,dir.x*std::sin(theta)+dir.z*std::cos(theta));

            if(move(newDir,deltaTime,noiseMap)){
                moveDir = newDir;
                STATE = 1;
                animator->crossFade(runAnim);
                return true;
            }
        }

        //Unable to escape in any safe direction
        moveDir = dir;
        STATE = 0;
        animator->crossFade(idleAnim);
        return false;
    }
};
struct MaleRabbit : public Animal{

    std::string idle = "Armature.001|Armature.001|Idle";
    std::string run = "Armature.001|Armature.001|Run";
    std::string death =  "Armature.001|Armature.001|Die";

    MaleRabbit(Mesh* mesh, Animator* animator, glm::mat4* model): Animal(mesh, animator, model){
        REPRODUCTION_THRESHOLD = randomFloat(3, 5);
        HUNGER_DEATH_THRESHOLD = randomFloat(5, 6.5f);
        //Initialize the state randomly
        this->hunger = randomFloat(0, 1);
        this->thirst = randomFloat(0, 1);
        this->reproductive_urge = randomFloat(0, 1);
        //Initialize the genes randomly
        this->speed = randomFloat(3.0f, 5.0f);
        this->eyesight = randomFloat(4.0f ,6.0f);
        this->attractiveness = randomFloat(0.0f, 10.0f);
        this->gestation_period = randomFloat(3, 8);
    }

    std::pair<int,int> update(float deltaTime,const std::vector<float>& noiseMap, std::unordered_map<int, std::vector<std::pair<glm::vec4,int>>>& spatialHash, std::vector<GridOffset>& circularOffsets){
        if(dead){
            deathTimer -= deltaTime;
            if(deathTimer<=0.0f) return {4,locID};
            return {0,0};//Allow the death animation to finish
        }
        updateMetabolism(deltaTime);
        this->reproductive_urge += randomFloat(0.05, 0.08)*deltaTime;
        if(hunger > HUNGER_DEATH_THRESHOLD){
            STATE = 2;
            animator->crossFade(death, 0.25F, false);
            deathTimer = randomFloat(3, 5);
            dead = true;
            return {0,0};
        }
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
                std::cout<<"Male Rabbit"<<this->locID<<" mated with Female Rabbit "<<matePartner.index<<"\n";
            }else{
                reproductive_urge *= 0.7f;
                escapeTimer = randomFloat(2.0f, 4.0f);
                wander(escapeTimer, run,1);
            }
        }
        triedMating = false;
        matedSuccessfully = false;
        //Perform the perception search once
        PerceptionResult res = perceptionSearch(transform.position, eyesight, GRID_SIZE, spatialHash, circularOffsets, noiseMap);

        //Check for predators
        if(res.foundMaleWolf || res.foundFemaleWolf){
            bool femaleCloser = res.foundFemaleWolf && (!res.foundMaleWolf || res.closestFemaleWolfDistSq < res.closestMaleWolfDistSq);
            glm::vec3 predatorPos = femaleCloser?res.closestFemaleWolfPos:res.closestMaleWolfPos;

            //Run away from the closest predator
            fleeFromPredator(predatorPos,deltaTime,noiseMap,run,idle);
            return {0,0};
        }

        //Continue escaping even after losing sight of the predator
        if(escapeTimer > 0.0f){
            escapeTimer -= deltaTime;

            if(!move(moveDir,deltaTime,noiseMap)){
                wander(1.5f,run,1);
            }else{
                STATE = 1;
                animator->crossFade(run);
            }

            return {0,0};
        }

        //Rest after performing an activity
        if(restTimer > 0.0f){
            restTimer -= deltaTime;
            return {0,0};
        }

        //Update the timer
        stateTimer -= deltaTime;

        //Check for predators
        if(res.foundMaleWolf || res.foundFemaleWolf){
            glm::vec3 rel_pos;
            if(res.closestFemaleWolfDistSq < res.closestMaleWolfDistSq){
                rel_pos = res.closestFemaleWolfPos - transform.position;
            }else{
                rel_pos = res.closestMaleWolfPos - transform.position;
            }
            glm::vec3 dir = randomVector();
            rel_pos.y=0;
            dir.y=0;
            if(glm::dot(rel_pos,dir)>0) dir = -dir;
            //Run away from the fox
            moveDir = dir;
            STATE = 1;
            escapeTimer = randomFloat(2,4);
            animator->crossFade("Armature.001|Armature.001|Run");
            if(!move(moveDir, deltaTime, noiseMap)){
                STATE = 0;
                stateTimer = 0.1f;
                animator->crossFade("Armature.001|Armature.001|Idle");
            }
            return {0,0};
        }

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
                        wander(escapeTimer, run,1);
                    }
                }else{
                    //Reached the carrot
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 1.0f);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    //Request the carrot, the simulation will apply the hunger and thirst changes
                    return {1,res.closestCarrotLocID};
                }
            }else if(stateTimer <= 0.0f){
                //Look for the carrot randomly
                wander(1.5f, run,1);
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
                        wander(escapeTimer, run,1);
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
                wander(1.5f, run,1);
            }
        }else if(reproductive_urge>REPRODUCTION_THRESHOLD){
            //Find Partner
            //Look to see if there is a female in eyesight
            if(res.foundFemaleRabbit){
                glm::vec3 dir = res.closestFemaleRabbitPos - transform.position;
                dir.y = 0;
                //Move in the direction of the female
                if(res.closestFemaleRabbitDistSq > 0.25f){//Female is far away
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade("Armature.001|Armature.001|Run");
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer, run,1);
                    }
                }else{
                    //Reached the female
                    STATE = 0;
                    stateTimer = randomFloat(1.5f, 2.0f);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    //Try to mate
                    triedMating = true;
                    return {2, res.closestFemaleRabbitLocID};
                }
            }else if(stateTimer <= 0.0f){
                //Look for female randomly
                wander(1.5f, run,1);
            }
        }else{
            //Just Wander around or do nothing
            if(stateTimer<0.0f){
                //Switch states
                if(randomFloat(0,1)>0.5f){
                    //Just Wander around
                    wander(1.5f, run,1);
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

struct FemaleRabbit : public Animal{

    std::string idle = "Armature.001|Armature.001|Idle";
    std::string run = "Armature.001|Armature.001|Run";
    std::string death = "Armature.001|Armature.001|Die";
    
    //Female specific properties
    bool pregnant = false;
    float pregnancyTimer = 0.0f;
    Genes fatherGenes;//Store the genes at conception even if the father dies

    FemaleRabbit(Mesh* mesh, Animator* animator, glm::mat4* model): Animal(mesh, animator, model){
        REPRODUCTION_THRESHOLD = randomFloat(4, 8);
        HUNGER_DEATH_THRESHOLD = randomFloat(5, 6.5f);
        //Initialize the state randomly
        this->hunger = randomFloat(0, 1);
        this->thirst = randomFloat(0, 1);
        this->reproductive_urge = randomFloat(0, 1);
        //Initialize the genes randomly
        this->speed = randomFloat(3.0f, 5.0f);
        this->eyesight = randomFloat(4.0f ,6.0f);
        this->attractiveness = randomFloat(0.0f, 10.0f);
        this->gestation_period = randomFloat(3, 8);
    }

    std::pair<int,int> update(float deltaTime,const std::vector<float>& noiseMap, std::unordered_map<int, std::vector<std::pair<glm::vec4,int>>>& spatialHash, std::vector<GridOffset>& circularOffsets){
        if(dead){
            deathTimer -= deltaTime;
            if(deathTimer<=0.0f) return {4,locID};
            return {0,0};//Allow the death animation to finish
        }
        float pregnancyProgress = pregnant? glm::clamp(1.0f - pregnancyTimer / gestation_period,0.0f, 1.0f): 0.0f;
        updateMetabolism(deltaTime, pregnancyProgress);
        this->reproductive_urge += pregnant?0:randomFloat(0.03, 0.06)*deltaTime;
        if(hunger > HUNGER_DEATH_THRESHOLD){
            STATE = 2;
            animator->crossFade(death, 0.25F, false);
            deathTimer = randomFloat(3, 5);
            dead = true;
            return {0,0};
        }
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
                return {3,0};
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
                std::cout<<"Female Rabbit"<<this->locID<<" mated with Male Rabbit"<<matePartner.index<<"\n";
            }else{
                reproductive_urge *= 0.7f;
                escapeTimer = randomFloat(2.0f, 4.0f);
                wander(escapeTimer, run,1);
            }
        }
        triedMating = false;
        matedSuccessfully = false;

        //Perform the perception search once
        PerceptionResult res = perceptionSearch(transform.position, eyesight, GRID_SIZE, spatialHash, circularOffsets, noiseMap);

        //Check for predators
        if(res.foundMaleWolf || res.foundFemaleWolf){
            bool femaleCloser = res.foundFemaleWolf && (!res.foundMaleWolf || res.closestFemaleWolfDistSq < res.closestMaleWolfDistSq);
            glm::vec3 predatorPos = femaleCloser?res.closestFemaleWolfPos:res.closestMaleWolfPos;

            //Run away from the closest predator
            fleeFromPredator(predatorPos,deltaTime,noiseMap,run,idle);
            return {0,0};
        }

        //Continue escaping even after losing sight of the predator
        if(escapeTimer > 0.0f){
            escapeTimer -= deltaTime;

            if(!move(moveDir,deltaTime,noiseMap)){
                wander(1.5f,run,1);
            }else{
                STATE = 1;
                animator->crossFade(run);
            }

            return {0,0};
        }

        //Rest after performing an activity
        if(restTimer > 0.0f){
            restTimer -= deltaTime;
            return {0,0};
        }

        //Update the timer
        stateTimer -= deltaTime;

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
                        wander(escapeTimer, run,1);
                    }
                }else{
                    //Reached the carrot
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 1.0f);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    //Request the carrot, the simulation will apply the hunger and thirst changes
                    return {1,res.closestCarrotLocID};
                }
            }else if(stateTimer <= 0.0f){
                //Look for the carrot randomly
                wander(1.5f, run,1);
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
                        wander(escapeTimer, run,1);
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
                wander(1.5f, run,1);
            }
        }else if(!pregnant && reproductive_urge>REPRODUCTION_THRESHOLD){
            //Find Partner
            //Look to see if there is a male in eyesight
            if(res.foundMaleRabbit){
                glm::vec3 dir = res.closestMaleRabbitPos - transform.position;
                dir.y = 0;
                //Move in the direction of the male
                if(res.closestMaleRabbitDistSq > 0.25f){//Male is far away
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade("Armature.001|Armature.001|Run");
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer, run,1);
                    }
                }else{
                    //Reached the male
                    STATE = 0;
                    stateTimer = randomFloat(1.5f, 2.0f);
                    animator->crossFade("Armature.001|Armature.001|Idle");
                    //Try to mate
                    triedMating = true;
                    return {2, res.closestMaleRabbitLocID};
                }
            }else if(stateTimer <= 0.0f){
                //Look for male randomly
                wander(1.5f, run,1);
            }
        }else{
            //Just Wander around or do nothing
            if(stateTimer<0.0f){
                //Switch states
                if(randomFloat(0,1)>0.5f){
                    //Just Wander around
                    wander(1.5, run,1);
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

struct MaleFox : public Animal{
    std::string walk = "Fox_walk";
    std::string sleep = "Fox_sleep";
    std::string sit = "Fox_sit";
    std::string run = "Fox_run";
    std::string jump = "Fox_jump_Butterfly";
    std::string idle = "Fox_idle";
    MaleFox(Mesh* mesh, Animator* animator, glm::mat4* model) : Animal(mesh, animator, model){
        //Initialize the initial state
        this->hunger = randomFloat(1,2);
        this->thirst = randomFloat(0,1);
        this->reproductive_urge = randomFloat(0,1);
        //setup the THRESHOLDS
        this->HUNGER_THRESHOLD = randomFloat(4.5,5.5);
        this->THIRST_THRESHOLD = randomFloat(2.8,3.5);
        this->REPRODUCTION_THRESHOLD = randomFloat(5,8);
        this->HUNGER_DEATH_THRESHOLD = randomFloat(12, 15);
        //genes
        this->speed = randomFloat(5.5,7);
        this->eyesight = randomFloat(5,7);
        this->attractiveness = randomFloat(0,10);
        this->gestation_period = randomFloat(8,14);
    }

    std::pair<int,int> update(float deltaTime,const std::vector<float>& noiseMap, std::unordered_map<int, std::vector<std::pair<glm::vec4,int>>>& spatialHash, std::vector<GridOffset>& circularOffsets){
        if(dead){
            deathTimer -= deltaTime;
            if(deathTimer<=0.0f) return {4,locID};
            return {0,0};//Allow the death animation to finish
        }
        updateMetabolism(deltaTime);
        this->reproductive_urge += randomFloat(0.03f, 0.05f)*deltaTime;
        if(hunger > HUNGER_DEATH_THRESHOLD){
            STATE = 3;
            animator->crossFade(sit, 0.25F, false);
            deathTimer = randomFloat(3, 5);
            dead = true;
            return {0,0};
        }
        if(child){
            reproductive_urge = 0;
            childTimer -= deltaTime;
            if(childTimer <= 0.0f){
                child = false;
                std::cout<<"Fox "<<locID<<" grew up.\n";
                transform.scale = glm::vec3(1.0f);
                childTimer = 0.0f;
                *modelMatrix =glm::translate(glm::mat4(1.0f), transform.position) *glm::mat4_cast(transform.orientation) *glm::scale(glm::mat4(1.0f), transform.scale);
            }
        }
        if(triedMating){
            if(matedSuccessfully){
                reproductive_urge = 0.0f;
                hunger += randomFloat(1.8f, 2.5f);
                thirst += randomFloat(0.6f, 1.0f);

                restTimer = randomFloat(2.0f, 3.0f);
                STATE = 0;
                animator->crossFade(idle);

                std::cout<<"Male Fox "<<locID<<" mated with Female Fox "<<matePartner.index<<"\n";
            }else{
                reproductive_urge *= 0.7f;
                escapeTimer = randomFloat(2.0f, 4.0f);
                wander(escapeTimer, walk, 1);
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
                wander(1.5f, walk,1);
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
            if(res.foundMaleRabbit || res.foundFemaleRabbit){
                //Determine the closer rabbit
                float maleDist = FLT_MAX, femaleDist = FLT_MAX;
                if(res.foundMaleRabbit) maleDist = res.closestMaleRabbitDistSq;
                if(res.foundFemaleRabbit) femaleDist = res.closestFemaleRabbitDistSq;
                bool maleCloser = maleDist<femaleDist;
                glm::vec3 dir = maleCloser?res.closestMaleRabbitPos:res.closestFemaleRabbitPos - transform.position;
                dir.y = 0;//Make sure since rabbit can be at some y offset
                //Move in the direction of food
                if((maleCloser?maleDist:femaleDist)>0.25f){//Rabbit is far
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade(run);
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer, run,2);
                    }
                }else{
                    //Reached the rabbit
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 1.0f);
                    animator->crossFade(idle);
                    //Request the rabbit, only apply the reward after the hunt is resolved
                    if(maleCloser){
                        return {1,res.closestMaleRabbitLocID};
                    }else{
                        return {2,res.closestFemaleRabbitLocID};
                    }
                }
            }else if(stateTimer <= 0.0f){
                //Look for the rabbit randomly
                wander(1.5f, walk,1);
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
                    animator->crossFade(walk);
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer, walk,1);
                    }
                }else{
                    //Reached the water source
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 1.0f);
                    animator->crossFade(idle);
                    //Drink water
                    //Decrease thirst
                    thirst -= randomFloat(1.2, 1.7);
                    std::cout<<"Fox "<<this->locID<<" drank water.\n";
                }
            }else if(stateTimer <= 0.0f){
                //Look for water randomly
                wander(1.5f, walk,1);
            }
        }else if(reproductive_urge>REPRODUCTION_THRESHOLD){
            //Find Partner
            //Look to see if there is a female in eyesight
            if(res.foundFemaleWolf){
                glm::vec3 dir = res.closestFemaleWolfPos - transform.position;
                dir.y = 0;
                //Move in the direction of the female
                if(res.closestFemaleWolfDistSq > 0.25f){//Female is far away
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade(run);
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer, run,2);
                    }
                }else{
                    //Reached the female
                    STATE = 0;
                    stateTimer = randomFloat(1.5f, 2.0f);
                    animator->crossFade(idle);
                    //Try to mate
                    triedMating = true;
                    return {5, res.closestFemaleWolfLocID};//Fox mating request
                }
            }else if(stateTimer <= 0.0f){
                //Look for female randomly
                wander(1.5f, walk,1);
            }
        }else{
            //Do whatever you want
            if(stateTimer<0.0f){
                //Switch states
                float rand = randomFloat(0,4);
                if(rand>3){
                    //Just wander around
                    wander(1.5f, walk, 1);
                }else if(rand>2){
                    //Sit
                    restTimer = 2.0f;
                    animator->crossFade(sit);
                }else if(rand>1){
                    //Jump
                    restTimer = 6.0f;
                    animator->crossFade(jump);
                }else{
                    //Idle
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 2);
                    animator->crossFade(idle);
                }
            }
        }

        //Execute Movement EVERY FRAME
        if(STATE == 1){
            animator->crossFade(walk);

            if(!move(moveDir, deltaTime, noiseMap)){
                STATE = 0;
                stateTimer = 0.5f;
                animator->crossFade(idle);
            }
        }else if(STATE==2){
            animator->crossFade(run);

            if(!move(moveDir, deltaTime, noiseMap)){
                STATE = 0;
                stateTimer = 0.5f;
                animator->crossFade(idle);
            }
        }else if(STATE == 0){
            animator->crossFade(idle);
        }

        return {0,0};//Flag 0 means everything is okay
    }

    void updateMetabolism(float deltaTime, float pregnancyProgress = 0.0f){
        float speedFactor = speed / 4.0f;
        speedFactor *= speedFactor;
        float activity = (STATE == 1) ? 1.0f : 0.0f;
        float growth = child ? 1.0f : 0.0f;
        float hungerRate = 0.08f + 0.025f * activity * speedFactor + 0.08f * growth+ 0.25f * pregnancyProgress;
        float thirstRate = 0.018f+ 0.008f * activity * speedFactor+ 0.02f * growth+ 0.08f * pregnancyProgress;
        hunger += hungerRate * deltaTime;
        thirst += thirstRate * deltaTime;
    }
};

struct FemaleFox : public Animal{
    std::string walk = "Fox_walk";
    std::string sleep = "Fox_sleep";
    std::string sit = "Fox_sit";
    std::string run = "Fox_run";
    std::string jump = "Fox_jump_Butterfly";
    std::string idle = "Fox_idle";

    //Female specific properties
    bool pregnant = false;
    float pregnancyTimer = 0.0f;
    Genes fatherGenes;
    FemaleFox(Mesh* mesh, Animator* animator, glm::mat4* model) : Animal(mesh, animator, model){
        //Initialize the initial state
        this->hunger = randomFloat(1,2);
        this->thirst = randomFloat(0,1);
        this->reproductive_urge = randomFloat(0,1);
        //setup the THRESHOLDS
        this->HUNGER_THRESHOLD = randomFloat(4.5,5.5);
        this->THIRST_THRESHOLD = randomFloat(2.8,3.5);
        this->REPRODUCTION_THRESHOLD = randomFloat(7,12);
        this->HUNGER_DEATH_THRESHOLD = randomFloat(12, 15);
        //genes
        this->speed = randomFloat(5.5,7);
        this->eyesight = randomFloat(5,7);
        this->attractiveness = randomFloat(0,10);
        this->gestation_period = randomFloat(8,14);
    }

    std::pair<int,int> update(float deltaTime,const std::vector<float>& noiseMap, std::unordered_map<int, std::vector<std::pair<glm::vec4,int>>>& spatialHash, std::vector<GridOffset>& circularOffsets){
        if(dead){
            deathTimer -= deltaTime;
            if(deathTimer<=0.0f) return {4,locID};
            return {0,0};//Allow the death animation to finish
        }
        //Update the metabolism based on pregnancy
        float pregnancyProgress = pregnant?glm::clamp(1.0f - pregnancyTimer/gestation_period, 0.0f, 1.0f):0.0f;
        updateMetabolism(deltaTime, pregnancyProgress);

        //Increase reproductive urge only when not pregnant
        if(!pregnant && !child){
            reproductive_urge += randomFloat(0.02f, 0.04f)*deltaTime;
        }
        if(hunger > HUNGER_DEATH_THRESHOLD){
            STATE = 3;
            animator->crossFade(sit, 0.25F, false);
            deathTimer = randomFloat(3, 5);
            dead = true;
            return {0,0};
        }
        if(child){
            reproductive_urge = 0;
            childTimer -= deltaTime;
            if(childTimer <= 0.0f){
                child = false;
                std::cout<<"Fox "<<locID<<" grew up.\n";
                transform.scale = glm::vec3(1.0f);
                childTimer = 0.0f;
                *modelMatrix =glm::translate(glm::mat4(1.0f), transform.position) *glm::mat4_cast(transform.orientation) *glm::scale(glm::mat4(1.0f), transform.scale);
            }
        }
        if(triedMating){
            if(matedSuccessfully){
                reproductive_urge = 0.0f;
                hunger += randomFloat(1.8f, 2.5f);
                thirst += randomFloat(0.6f, 1.0f);

                restTimer = randomFloat(2.0f, 3.0f);
                STATE = 0;
                animator->crossFade(idle);

                std::cout<<"Female Fox "<<locID<<" mated with Male Fox "<<matePartner.index<<"\n";
            }else{
                reproductive_urge *= 0.7f;
                escapeTimer = randomFloat(2.0f, 4.0f);
                wander(escapeTimer, walk, 1);
            }
        }

        triedMating = false;
        matedSuccessfully = false;
        //Handle Pregnancy
        if(pregnant){
            pregnancyTimer -= deltaTime;

            if(pregnancyTimer<=0.0f){
                pregnant = false;
                pregnancyTimer = 0.0f;

                reproductive_urge = 0.0f;
                hunger += randomFloat(0.8f, 1.2f);
                thirst += randomFloat(0.4f, 0.7f);

                STATE = 0;
                escapeTimer = 0.0f;
                restTimer = randomFloat(3.0f, 5.0f);

                animator->crossFade(idle);

                return {3,0};//Give Birth
            }
        }
        if(restTimer > 0.0f){
            restTimer -= deltaTime;
            return {0, 0};
        }
        if(escapeTimer > 0.0f){
            escapeTimer -=deltaTime;
            if(!move(moveDir, deltaTime, noiseMap)){
                wander(1.5f, walk,1);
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
            if(res.foundMaleRabbit || res.foundFemaleRabbit){
                //Determine the closer rabbit
                float maleDist = FLT_MAX, femaleDist = FLT_MAX;
                if(res.foundMaleRabbit) maleDist = res.closestMaleRabbitDistSq;
                if(res.foundFemaleRabbit) femaleDist = res.closestFemaleRabbitDistSq;
                bool maleCloser = maleDist<femaleDist;
                glm::vec3 dir = maleCloser?res.closestMaleRabbitPos:res.closestFemaleRabbitPos - transform.position;
                dir.y = 0;//Make sure since rabbit can be at some y offset
                //Move in the direction of food
                if((maleCloser?maleDist:femaleDist)>0.25f){//Rabbit is far
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade(run);
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer, run,2);
                    }
                }else{
                    //Reached the rabbit
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 1.0f);
                    animator->crossFade(idle);
                    //Request the rabbit, only apply the reward after the hunt is resolved
                    if(maleCloser){
                        return {1,res.closestMaleRabbitLocID};
                    }else{
                        return {2,res.closestFemaleRabbitLocID};
                    }
                }
            }else if(stateTimer <= 0.0f){
                //Look for the rabbit randomly
                wander(1.5f, walk,1);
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
                    animator->crossFade(walk);
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer, walk,1);
                    }
                }else{
                    //Reached the water source
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 1.0f);
                    animator->crossFade(idle);
                    //Drink water
                    //Decrease thirst
                    thirst -= randomFloat(1.2, 1.7);
                    std::cout<<"Fox "<<this->locID<<" drank water.\n";
                }
            }else if(stateTimer <= 0.0f){
                //Look for water randomly
                wander(1.5f, walk,1);
            }
        }else if(reproductive_urge>REPRODUCTION_THRESHOLD){
            //Find Partner
            //Look to see if there is a male in eyesight
            if(res.foundMaleWolf){
                glm::vec3 dir = res.closestMaleWolfPos - transform.position;
                dir.y = 0;
                //Move in the direction of the male
                if(res.closestMaleWolfDistSq > 0.25f){//male is far away
                    moveDir = glm::normalize(dir);
                    STATE = 1;
                    animator->crossFade(run);
                    glm::vec3 newPos = transform.position + moveDir * speed * deltaTime;
                    if(!validPosition(newPos, noiseMap)){
                        escapeTimer = randomFloat(2.0f, 4.0f);
                        wander(escapeTimer, run,2);
                    }
                }else{
                    //Reached the male
                    STATE = 0;
                    stateTimer = randomFloat(1.5f, 2.0f);
                    animator->crossFade(idle);
                    //Try to mate
                    triedMating = true;
                    return {5, res.closestMaleWolfLocID};//Fox mating request
                }
            }else if(stateTimer <= 0.0f){
                //Look for male randomly
                wander(1.5f, walk,1);
            }
        }else{
            //Do whatever you want
            if(stateTimer<0.0f){
                //Switch states
                float rand = randomFloat(0,4);
                if(rand>3){
                    //Just wander around
                    wander(1.5f, walk, 1);
                }else if(rand>2){
                    //Sit
                    restTimer = 2.0f;
                    animator->crossFade(sit);
                }else if(rand>1){
                    //Jump
                    restTimer = 6.0f;
                    animator->crossFade(jump);
                }else{
                    //Idle
                    STATE = 0;
                    stateTimer = randomFloat(0.75f, 2);
                    animator->crossFade(idle);
                }
            }
        }

        //Execute Movement EVERY FRAME
        if(STATE == 1){
            animator->crossFade(walk);

            if(!move(moveDir, deltaTime, noiseMap)){
                STATE = 0;
                stateTimer = 0.5f;
                animator->crossFade(idle);
            }
        }else if(STATE==2){
            animator->crossFade(run);

            if(!move(moveDir, deltaTime, noiseMap)){
                STATE = 0;
                stateTimer = 0.5f;
                animator->crossFade(idle);
            }
        }else if(STATE == 0){
            animator->crossFade(idle);
        }

        return {0,0};//Flag 0 means everything is okay
    }

    void updateMetabolism(float deltaTime, float pregnancyProgress = 0.0f){
        float speedFactor = speed / 4.0f;
        speedFactor *= speedFactor;
        float activity = (STATE == 1) ? 1.0f : 0.0f;
        float growth = child ? 1.0f : 0.0f;
        float hungerRate = 0.08f + 0.025f * activity * speedFactor + 0.08f * growth+ 0.25f * pregnancyProgress;
        float thirstRate = 0.018f+ 0.008f * activity * speedFactor+ 0.02f * growth+ 0.08f * pregnancyProgress;
        hunger += hungerRate * deltaTime;
        thirst += thirstRate * deltaTime;
    }
};
#endif