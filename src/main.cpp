#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <vector>
#include <ctime>
#include <algorithm>
#include "camera.h"
#include "shader.h"
#include "stb_image_write.h"
#include <sstream>
#include "hud.h"
#include "objects.h"
#include "perlin.h"
#include "meshLoader.h"
#include "poissonDiskSampling.h"
#include "skeletalAnimation.h"
#include <omp.h>
#include "animalKingdom.h"
#include "speciesManager.h"
#include "randomPool.h"
#include "gridSearch.h"
#include<unordered_set>
#include<set>

const int WINDOW_WIDTH = 1280;
const int WINDOW_HEIGHT = 720;

Camera camera(glm::vec3(32.0f, 20.0f, 75.0f),glm::vec3(0.0f, 1.0f, 0.0f),-90.0f, -30.0f);

float lastX = WINDOW_WIDTH / 2.0f;
float lastY = WINDOW_HEIGHT / 2.0f;
bool firstMouse = true;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

bool takeScreenshot = false;
bool pKeyWasPressed = false;
bool wireframe = false;
bool zKeyWasPressed = false;

//HUD DISPLAY
HudRenderer hud;
bool hudMode = false;

void framebuffer_size_callback(GLFWwindow* window, int width, int height);
void mouse_callback(GLFWwindow* window, double xposIn, double yposIn);
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset);
void processInput(GLFWwindow* window);
void saveScreenshot(GLFWwindow* window);
void key_callback(GLFWwindow* window, int key, int scancode, int action, int mods);
void char_callback(GLFWwindow* window, unsigned int codepoint);

//TERRAIN PARAMETERS
int GRID_SIZE=128;
int OCTAVES = 5;
float BASE_FREQUENCY = 0.025;
float LACUNARITY = 2;
float PERSISTENCE = 0.5;
float AMPLITUDE = 6.5f;
int WORLDSEED = 42;

using RabbitManager = SpeciesManager<MaleRabbit, FemaleRabbit>;
using FoxManager = SpeciesManager<MaleFox, FemaleFox>;

//Spatial Maps
using SpatialMap = std::unordered_map<int,std::vector<std::pair<glm::vec4,int>>>;
SpatialMap spatialMap;
SpatialMap preySpatialMap;

void computeSpatialMap(const std::vector<glm::vec4>& carrotInstanceData, RabbitManager& rabbits, FoxManager& foxes){
    spatialMap.clear();
    preySpatialMap.clear();

    //Carrots
    for(const auto& carrot:carrotInstanceData){
        glm::vec3 pos = glm::vec3(carrot);
        int hash = spatialHash(pos);
        if(hash<0) continue;
        spatialMap[hash].push_back({glm::vec4(pos,static_cast<int>(EntityType::Carrot)),static_cast<int>(carrot.w)});
        preySpatialMap[hash].push_back({glm::vec4(pos,static_cast<int>(EntityType::Carrot)),static_cast<int>(carrot.w)});
    }

    //Rabbits
    for(int i:rabbits.indices()){
        AnimalHandle h = rabbits.handle(i);
        auto* rabbit = rabbits.get(h);
        if(!rabbit || rabbit->dead) continue;

        int hash = spatialHash(rabbit->transform.position);
        if(hash<0) continue;
        bool male = rabbits.getMale(h)!=nullptr;
        EntityType type = male?EntityType::MaleRabbit:EntityType::FemaleRabbit;

        //Foxes should be able to find all living rabbits
        glm::vec4 data(rabbit->transform.position, static_cast<int>(type));
        preySpatialMap[hash].push_back({data,i});

        //Rabbit mating searches should only find available partners
        if(rabbit->child || rabbit->restTimer>0.0f || rabbit->escapeTimer>0.0f || rabbit->reproductive_urge<=rabbit->REPRODUCTION_THRESHOLD) continue;
        auto* female = rabbits.getFemale(h);
        if(female && female->pregnant) continue;
        spatialMap[hash].push_back({data,i});
    }

    //Foxes
    for(int i:foxes.indices()){
        AnimalHandle h = foxes.handle(i);
        Animal* fox = foxes.get(h);
        if(!fox || fox->dead) continue;
        int hash = spatialHash(fox->transform.position);
        if(hash<0) continue;
        bool male = foxes.getMale(h)!=nullptr;
        EntityType type = male?EntityType::MaleWolf:EntityType::FemaleWolf;
        glm::vec4 data(fox->transform.position,static_cast<int>(type));
        //Rabbits should be able to detect all living foxes
        spatialMap[hash].push_back({data,i});
        //Only available foxes should be considered for mating
        if(fox->child || fox->restTimer>0.0f || fox->escapeTimer>0.0f || fox->reproductive_urge<=fox->REPRODUCTION_THRESHOLD) continue;
        auto* female = foxes.getFemale(h);
        if(female && female->pregnant) continue;
        preySpatialMap[hash].push_back({data,i});
    }
}

bool tryMating(const Animal& male, const Animal& female){
    float alpha = 0.5f;
    float attraction = (male.attractiveness*female.attractiveness)/100.0f;
    float hm = std::max(0.0f, male.hunger)/male.HUNGER_THRESHOLD;
    float hf = std::max(0.0f, female.hunger)/female.HUNGER_THRESHOLD;
    float fitness = std::exp(-alpha*(hm*hm + hf*hf));
    float probability = attraction*fitness;
    return randomFloat(0,1)<probability;
}

template<typename Male, typename Female>
bool resolveMating(Male& male, Female& female, AnimalHandle maleHandle, AnimalHandle femaleHandle){
    if(maleHandle.species!=femaleHandle.species) return false;
    if(male.dead || female.dead || male.child || female.child || female.pregnant) return false;

    if(male.restTimer>0.0f || female.restTimer>0.0f) return false;
    if(male.escapeTimer>0.0f || female.escapeTimer>0.0f) return false;

    if(male.reproductive_urge<=male.REPRODUCTION_THRESHOLD || female.reproductive_urge<=female.REPRODUCTION_THRESHOLD) return false;

    //Check Actual Distance
    glm::vec3 diff = male.transform.position - female.transform.position;
    diff.y = 0;
    if(glm::dot(diff,diff)>0.25f) return false;

    //Determine whether mating was successful
    if(!tryMating(male,female)) return false;

    //Store Mate Handles
    male.matePartner = femaleHandle;
    female.matePartner = maleHandle;

    //Store the Father's Genes
    female.fatherGenes = {male.speed, male.eyesight, male.attractiveness, male.gestation_period};

    male.triedMating = true;
    female.triedMating = true;

    male.matedSuccessfully = true;
    female.matedSuccessfully = true;

    //Prevent further attempts in the same frame
    male.restTimer = 1.5f;
    female.restTimer = 1.5f;

    male.STATE = 0;
    female.STATE = 0;

    //Initialize Pregnancy
    female.pregnant = true;
    female.pregnancyTimer = female.gestation_period;

    return true;
}

template<typename Manager>
void resolveMatingEvents(Manager& animals, const std::vector<MatingEvent>& matingEvents){
    std::set<std::pair<int,int>> attemptedPairs;

    for(const auto& event:matingEvents){
        auto* male = animals.getMale(event.male);
        auto* female = animals.getFemale(event.female);

        if(!male || !female) continue;

        //Prevent repeated attempts between the same pair
        if(!attemptedPairs.emplace(event.male.index,event.female.index).second) continue;

        resolveMating(*male,*female,event.male,event.female);
    }
}

template<typename Manager>
void resolveBirthEvents(Manager& animals, const std::vector<BirthEvent>& birthEvents, const std::vector<float>& noiseMap, const ReproductionConfig& config){
    for(const auto& b:birthEvents){
        auto* mother = animals.getFemale(b.mother);

        if(!mother || mother->dead) continue;

        int childrenBorn = 0;

        for(int i=0; i<b.numChildren; i++){
            if(!animals.hasFree()) break;

            //Spawn the Child near its Mother
            glm::vec3 p = mother->transform.position;
            glm::vec3 offset(randomFloat(-0.5f,0.5f), 0.0f, randomFloat(-0.5f,0.5f));

            if(validPosition(p+offset, noiseMap)) p += offset;

            //Determine Gender and Scale
            bool male = randomFloat(0,1)>0.5f;
            float scale = randomFloat(config.minChildScale,config.maxChildScale);

            //Create the Child
            AnimalHandle h = animals.spawn(male,p,scale,config.idleAnim);
            auto* child = animals.get(h);
            if(!child) break;

            //Inherit Genes
            child->speed = inheritedTraitValue(b.fatherGenes.speed,mother->speed,mother->gestation_period,config.minSpeed,config.maxSpeed,config);
            child->eyesight = inheritedTraitValue(b.fatherGenes.eyesight,mother->eyesight,mother->gestation_period,config.minEyesight,config.maxEyesight,config);
            child->attractiveness = inheritedTraitValue(b.fatherGenes.attractiveness,mother->attractiveness,mother->gestation_period,0.0f,10.0f,config);
            child->gestation_period = inheritGestation(b.fatherGenes.gestation_period,mother->gestation_period,config);

            //Initialize Child State
            child->reproductive_urge = 0.0f;
            child->child = true;
            child->childTimer = randomFloat(config.minChildTime,config.maxChildTime);

            childrenBorn++;
        }

        std::cout<<(b.mother.species==Species::Rabbit?"Rabbit ":"Fox ")<<mother->locID<<" gave birth to "<<childrenBorn<<" children.\n";
    }
}


float inheritedTraitValue(float fatherGene, float motherGene, float gestation, float minValue, float maxValue, const ReproductionConfig& config){
    float g = std::clamp((gestation-config.minGestation)/(config.maxGestation-config.minGestation), 0.0f, 1.0f);
    float D = 0.8f + 0.4f*g;

    std::normal_distribution<float> mutation(0.0f, 0.05f);
    float inherited = (fatherGene + motherGene)*0.5f;

    return std::clamp(inherited*D*(1.0f + mutation(gen)), minValue, maxValue);
}

float inheritGestation(float fatherGene, float motherGene, const ReproductionConfig& config){
    std::normal_distribution<float> mutation(0.0f, 0.5f);

    return std::clamp((fatherGene + motherGene)*0.5f + mutation(gen), config.minGestation, config.maxGestation);
}

int main() {
    if (!glfwInit()) {
        std::cout << "Failed to initialize GLFW" << std::endl;
        return -1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "LearnOpenGL", NULL, NULL);
    if (window == NULL) {
        std::cout << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetKeyCallback(window, key_callback);
    glfwSetCharCallback(window, char_callback);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD" << std::endl;
        glfwTerminate();
        return -1;
    }

    std::vector<glm::vec3> vertices;
    std::vector<unsigned int> indices;

    FractalBrownianMotion fbm = FractalBrownianMotion(OCTAVES, BASE_FREQUENCY, PERSISTENCE, LACUNARITY, WORLDSEED);

    //Generate the NoiseMap for the plane
    std::vector<float> noiseMap;
    std::pair<int,int> diff[4] = {{0,0},{0,1},{1,0},{1,1}};
    for(int z=0; z<GRID_SIZE; z++){
        for(int x=0; x<GRID_SIZE; x++){
            float noise = AMPLITUDE*fbm.evaluate(x,z)+1.25f;
            noiseMap.push_back(noise);
            for(const auto& [i,j]:diff){
                vertices.push_back(glm::vec3(x+i,noise,z+j));
            }
        }
    }

    //Generate the indices
    for(int z=0; z<GRID_SIZE; z++){
        for(int x=0; x<GRID_SIZE; x++){
            int vertex = 4*(GRID_SIZE*z+x);
            //Top Triangle
            indices.push_back(vertex);
            indices.push_back(vertex+1);
            indices.push_back(vertex+2);
            //Bottom Triangle
            indices.push_back(vertex+1);
            indices.push_back(vertex+3);
            indices.push_back(vertex+2);
        }
    }

    //Add vertical faces at interface of Water and Land
    //Iterating over one cell at a time
    for(int z=0; z<GRID_SIZE; z++){
        for(int x=0; x<GRID_SIZE; x++){
            int cell = 4*(GRID_SIZE*z+x);
            int rightCell = 4*(GRID_SIZE*z+x+1);
            int bottomCell = 4*(GRID_SIZE*(z+1)+x);
            //Generate Vertical Faces
            //Connect current with right cell
            if(x<GRID_SIZE-1){
                int a = cell+2, b = cell+3, c = rightCell, d = rightCell+1;
                //Top Triangle
                indices.push_back(a);
                indices.push_back(b);
                indices.push_back(c);
                //Bottom Triangle
                indices.push_back(b);
                indices.push_back(d);
                indices.push_back(c);
            }
            if(z<GRID_SIZE-1){
                //Connect current with bottom cell
                int a = cell+1, b = bottomCell, c = cell+3, d = bottomCell+2;
                //Top Triangle
                indices.push_back(a);
                indices.push_back(b);
                indices.push_back(c);
                //Bottom Triangle
                indices.push_back(b);
                indices.push_back(d);
                indices.push_back(c);
            }    
        }
    }

    Mesh plane = Mesh(vertices, indices, true);
    Object Plane = Object(plane,glm::vec3(0.0f),glm::vec3(0.0f),glm::vec3(1.0f));

    //Create the Mesh Loader
    MeshLoader meshlodah = MeshLoader();

    //Tree Object
    std::vector<glm::vec3> treeVertices;
    std::vector<unsigned int> treeIndices;
    std::vector<unsigned int> treeMaterials;

    meshlodah.loadFBX("tree.fbx",treeVertices, treeIndices, treeMaterials);
    Mesh tree = Mesh(treeVertices, treeIndices);

    //Generate the valid positions for the trees
    std::vector<glm::vec2> points;
    PoissonDiskSampling::generatePoints(points, GRID_SIZE, GRID_SIZE, 25.0f, 30, WORLDSEED);
    //Remove the points that fall in water
    points.erase(
        std::remove_if(points.begin(), points.end(),
            [&](const glm::vec2& p) {
                int x = std::floor(p.x);
                int z = std::floor(p.y);

                return noiseMap[GRID_SIZE * z + x] < 0.0f;
            }),
        points.end()
    );
    //Bind the material list to the tree VAO
    glBindVertexArray(tree.vao);
    unsigned int treeMatBuffer;
    glGenBuffers(1, &treeMatBuffer);
    glBindBuffer(GL_ARRAY_BUFFER, treeMatBuffer);
    glBufferData(GL_ARRAY_BUFFER, treeMaterials.size()*sizeof(unsigned int), treeMaterials.data(), GL_STATIC_DRAW);
    glVertexAttribIPointer(2, 1, GL_UNSIGNED_INT, sizeof(unsigned int), (void*)0);
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
    //Send in the positions of the trees
    unsigned int pos;
    glBindVertexArray(tree.vao);
    glGenBuffers(1, &pos);
    glBindBuffer(GL_ARRAY_BUFFER, pos);
    glBufferData(GL_ARRAY_BUFFER, points.size()*sizeof(glm::vec2), points.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(glm::vec2), (void*)0);
    glEnableVertexAttribArray(3);
    glVertexAttribDivisor(3, 1);
    glBindVertexArray(0);

    Shader shader("src/shader.vs", "src/shader.fs", false);
    Shader treeShader("src/tree.vs","src/tree.fs", false);

    //Intialize the HUD
    hud.init();

    //Load the Rabbit
    std::vector<glm::vec3> rabbitVertices;
    std::vector<unsigned int> rabbitIndices;
    std::vector<unsigned int> rabbitMaterials;
    meshlodah.loadFBX("rabbit.fbx",rabbitVertices, rabbitIndices,rabbitMaterials, true);
    Mesh rabbitMesh = Mesh(rabbitVertices, rabbitIndices);
    //Setting up the materials buffer
    glBindVertexArray(rabbitMesh.vao);
    unsigned int rabbitMatBuffer;
    glGenBuffers(1, &rabbitMatBuffer);
    glBindBuffer(GL_ARRAY_BUFFER, rabbitMatBuffer);
    glBufferData(GL_ARRAY_BUFFER, rabbitMaterials.size()*sizeof(unsigned int), rabbitMaterials.data(), GL_STATIC_DRAW);
    glVertexAttribIPointer(2, 1, GL_UNSIGNED_INT, sizeof(unsigned int), (void*)0);
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
    //Making the rabbit shader
    Shader rabbitShader = Shader("src/rabbit.vs", "src/rabbit.fs", false);
    //Make the Rabbit Animation Object
    AnimationObject rabbitAnimation = AnimationObject("rabbit.fbx");
    //Now lets send the boneData as a Buffer
    glBindVertexArray(rabbitMesh.vao);
    unsigned int boneVBO;
    glGenBuffers(1, &boneVBO);
    glBindBuffer(GL_ARRAY_BUFFER, boneVBO);
    glBufferData(GL_ARRAY_BUFFER, rabbitAnimation.skeleton->vertexData.size()*sizeof(VertexBoneData), rabbitAnimation.skeleton->vertexData.data(), GL_STATIC_DRAW);
    // Bone IDs
    glVertexAttribIPointer(3,4,GL_INT,sizeof(VertexBoneData),(void*)offsetof(VertexBoneData, boneIDs));
    glEnableVertexAttribArray(3);
    // Bone weights
    glVertexAttribPointer(4,4,GL_FLOAT,GL_FALSE,sizeof(VertexBoneData),(void*)offsetof(VertexBoneData, weights));
    glEnableVertexAttribArray(4);

    //Generate different spawn Locations
    std::vector<glm::vec2> spawnPoints;
    PoissonDiskSampling::generatePoints(spawnPoints, GRID_SIZE, GRID_SIZE, 3.0f, 30, WORLDSEED);
    //Remove the points that fall in water
    spawnPoints.erase(
        std::remove_if(spawnPoints.begin(), spawnPoints.end(),
            [&](const glm::vec2& p) {
                int x = std::floor(p.x);
                int z = std::floor(p.y);

                return noiseMap[GRID_SIZE * z + x] < 0.0f;
            }),
        spawnPoints.end()
    );

    //Make multiple Rabbits
    int MAX_RABBIT_COUNT = static_cast<int>(spawnPoints.size());
    int INITIAL_RABBIT_COUNT = std::min(100, MAX_RABBIT_COUNT);
    RabbitManager rabbits(Species::Rabbit, rabbitMesh, rabbitAnimation, MAX_RABBIT_COUNT, 0, 1);

    //Choose unique positions for the initial rabbit population
    RandomIdPool rabbitSpawnPool(spawnPoints.size());
    for(int i=0; i<INITIAL_RABBIT_COUNT; i++){
        int locID = rabbitSpawnPool.acquire(gen);
        glm::vec3 p(spawnPoints[locID].x, 0, spawnPoints[locID].y);
        rabbits.spawn(i<INITIAL_RABBIT_COUNT/2, p, 0.003f, "Armature.001|Armature.001|Idle");
    }

    //Load the Foxes
    std::vector<glm::vec3> foxVertices;
    std::vector<unsigned int> foxIndices;
    std::vector<unsigned int> foxMaterials;
    meshlodah.loadFBX("fox.fbx",foxVertices, foxIndices, foxMaterials, true);
    Mesh foxMesh = Mesh(foxVertices, foxIndices);
    //Setting up the materials buffer
    glBindVertexArray(foxMesh.vao);
    unsigned int foxMatBuffer;
    glGenBuffers(1, &foxMatBuffer);
    glBindBuffer(GL_ARRAY_BUFFER, foxMatBuffer);
    glBufferData(GL_ARRAY_BUFFER, foxMaterials.size()*sizeof(unsigned int), foxMaterials.data(), GL_STATIC_DRAW);
    glVertexAttribIPointer(2, 1, GL_UNSIGNED_INT, sizeof(unsigned int), (void*)0);
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
    //Making the rabbit shader
    Shader  foxShader = Shader("src/fox.vs", "src/fox.fs", false);
    //Make the Rabbit Animation Object
    AnimationObject foxAnimation = AnimationObject("fox.fbx");
    //Now lets send the boneData as a Buffer
    glBindVertexArray(foxMesh.vao);
    unsigned int foxBoneVBO;
    glGenBuffers(1, &foxBoneVBO);
    glBindBuffer(GL_ARRAY_BUFFER, foxBoneVBO);
    glBufferData(GL_ARRAY_BUFFER, foxAnimation.skeleton->vertexData.size()*sizeof(VertexBoneData), foxAnimation.skeleton->vertexData.data(), GL_STATIC_DRAW);
    // Bone IDs
    glVertexAttribIPointer(3,4,GL_INT,sizeof(VertexBoneData),(void*)offsetof(VertexBoneData, boneIDs));
    glEnableVertexAttribArray(3);
    // Bone weights
    glVertexAttribPointer(4,4,GL_FLOAT,GL_FALSE,sizeof(VertexBoneData),(void*)offsetof(VertexBoneData, weights));
    glEnableVertexAttribArray(4);

    //Make multiple Foxes
    int MAX_FOX_COUNT = static_cast<int>(spawnPoints.size());
    int INITIAL_FOX_COUNT = std::min(5, MAX_FOX_COUNT);
    FoxManager foxes(Species::Fox, foxMesh, foxAnimation, MAX_FOX_COUNT, 2, 3);
    //Choose unique positions for the initial fox population
    RandomIdPool foxSpawnPool(spawnPoints.size());
    for(int i=0; i<INITIAL_FOX_COUNT; i++){
        int locID = foxSpawnPool.acquire(gen);
        glm::vec3 p(spawnPoints[locID].x, 0, spawnPoints[locID].y);
        foxes.spawn(i<INITIAL_FOX_COUNT/2, p, 1.0f, "Fox_idle");
    }

    //Spawn and distribute Carrots
    //Make the carrots
    std::vector<glm::vec3> carrotVertices;
    std::vector<unsigned int> carrotIndices;
    std::vector<unsigned int> carrotMaterials;
    meshlodah.loadFBX("carrot.fbx", carrotVertices, carrotIndices, carrotMaterials, false); 
    Mesh carrot = Mesh(carrotVertices, carrotIndices);
    //Put the material values in a buffer
    glBindVertexArray(carrot.vao);
    unsigned int carrotMat;
    glGenBuffers(1, &carrotMat);
    glBindBuffer(GL_ARRAY_BUFFER, carrotMat);
    glBufferData(GL_ARRAY_BUFFER, carrotMaterials.size()*sizeof(unsigned int), carrotMaterials.data(), GL_STATIC_DRAW);
    glVertexAttribIPointer(2, 1, GL_UNSIGNED_INT, sizeof(unsigned int), (void*)0);
    glEnableVertexAttribArray(2);
    glBindVertexArray(0);
    //Generate a list of points for carrots to spawn at
    //We reuse the rabbit spawning points
    //Allocate random carrot location pool
    RandomIdPool carrotPool(spawnPoints.size());
    int numCarrots = rabbits.size();//Always maintain number of carrots equivalent to the number of rabbits
    numCarrots = std::min(numCarrots, (int)spawnPoints.size());//For safety always clamp the carrots by number of available locations
    std::vector<glm::vec4> carrotInstanceData;
    carrotInstanceData.reserve(MAX_RABBIT_COUNT);
    //Put the carrot spawn positions and their pool IDs in the vector
    for(unsigned int i=0; i<numCarrots; i++){
        int locID = carrotPool.acquire(gen);
        glm::vec3 spawnPoint = glm::vec3(spawnPoints[locID].x, -0.2f, spawnPoints[locID].y);
        carrotInstanceData.push_back(glm::vec4(spawnPoint, locID));
    }
    //Send the instanceData as a buffer
    unsigned int carrotPos;
    glBindVertexArray(carrot.vao);
    glGenBuffers(1, &carrotPos);
    glBindBuffer(GL_ARRAY_BUFFER, carrotPos);
    glBufferData(GL_ARRAY_BUFFER, MAX_RABBIT_COUNT*sizeof(glm::vec4), nullptr, GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, carrotInstanceData.size()*sizeof(glm::vec4),carrotInstanceData.data());
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(glm::vec4), (void*)0);
    glEnableVertexAttribArray(3);
    glVertexAttribDivisor(3, 1);
    glBindVertexArray(0);
    //Make the Shader
    Shader carrotShader = Shader("src/carrot.vs", "src/carrot.fs");

    //Hashing the Locations needed to lookup
    //Making the circular offsets for hash lookup
    auto circularOffsets = buildCircularOffsets(static_cast<int>(std::ceil(12.0f + 1.41421356237f))); // ceil(8.5f)
    
    //For deltatime calculations
    lastFrame = static_cast<float>(glfwGetTime());
    while(!glfwWindowShouldClose(window)){
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        glfwPollEvents();
        processInput(window);

        glClearColor(0.1f, 0.1f, 0.15f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glPolygonMode(GL_FRONT_AND_BACK, wireframe ? GL_LINE : GL_FILL);

        //Compute the spatial Map for this pass
        computeSpatialMap(carrotInstanceData, rabbits, foxes);

        //Issue the Draw Calls
        shader.use();
        glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom),
            static_cast<float>(WINDOW_WIDTH) / static_cast<float>(WINDOW_HEIGHT), 0.1f, 10000.0f);
        shader.setMat4("projection", projection);
        shader.setMat4("view", camera.GetViewMatrix());
        shader.setMat4("model",Plane.getModel());
        Plane.draw();

        treeShader.use();
        treeShader.setMat4("projection", projection);
        treeShader.setMat4("view", camera.GetViewMatrix());
        glBindVertexArray(tree.vao);
        glDrawElementsInstanced(GL_TRIANGLES, tree.indices.size(), GL_UNSIGNED_INT, (void*)0, points.size());
        glBindVertexArray(0);

        //Draw all Rabbits
        rabbitShader.use();
        rabbitShader.setMat4("projection", projection);
        rabbitShader.setMat4("view", camera.GetViewMatrix());
        rabbitShader.setInt("bonesPerInstance", rabbits.boneCount());
        rabbitShader.setMat4("globalMeshTransform", rabbitAnimation.skeleton->meshGlobalTransform);
        rabbits.draw(deltaTime);

        //Draw all Foxes
        foxShader.use();
        foxShader.setMat4("projection", projection);
        foxShader.setMat4("view", camera.GetViewMatrix());
        foxShader.setInt("bonesPerInstance", foxes.boneCount());
        foxes.draw(deltaTime);

        //Issue the draw call for the carrots
        carrotShader.use();
        carrotShader.setMat4("projection", projection);
        carrotShader.setMat4("view", camera.GetViewMatrix());
        carrotShader.setFloat("scale", 0.005f);
        glBindVertexArray(carrot.vao);
        glDrawElementsInstanced(GL_TRIANGLES, carrot.indices.size(), GL_UNSIGNED_INT, nullptr, carrotInstanceData.size());
        glBindVertexArray(0);

        //For the next frame
        std::unordered_set<int> removeCarrots;
        std::vector<AnimalHandle> rabbitDeaths;
        std::vector<AnimalHandle> foxDeaths;
        std::vector<MatingEvent> matingEvents;
        std::vector<BirthEvent> birthEvents;
        std::vector<HuntEvent> huntEvents;

        //Update the states for all rabbits
        for(int i:rabbits.indices()){
            AnimalHandle h = rabbits.handle(i);
            auto* male = rabbits.getMale(h);
            auto* female = rabbits.getFemale(h);
            Animal* rabbit = rabbits.get(h);
            auto flag = male?male->update(deltaTime, noiseMap, spatialMap, circularOffsets):female->update(deltaTime, noiseMap, spatialMap, circularOffsets);

            if(flag.first==1){//Eat the carrot only if no other rabbit has claimed it
                if(removeCarrots.insert(flag.second).second){
                    rabbit->hunger -= randomFloat(0.7f,1.6f);
                    rabbit->thirst += randomFloat(0.6f,0.9f);
                    std::cout<<"Rabbit "<<rabbit->locID<<" ate a carrot.\n";
                }
            }else if(flag.first==2){//Try to mate
                AnimalHandle partner = rabbits.handle(flag.second);
                if(male){
                    matingEvents.push_back({h,partner});
                }else{
                    matingEvents.push_back({partner,h});
                }
            }else if(flag.first==3 && female){//Give Birth
                birthEvents.push_back({h,female->fatherGenes,randomInt(rabbitReproduction.minChildren,rabbitReproduction.maxChildren)});
            }else if(flag.first==4){//Death animation finished
                rabbitDeaths.push_back(h);
            }
        }

        //Update the states for all Foxes
        for(int i:foxes.indices()){
            AnimalHandle h = foxes.handle(i);
            auto* male = foxes.getMale(h);
            auto* female = foxes.getFemale(h);
            Animal* fox = foxes.get(h);
            if(!fox) continue;
            auto flag = male?male->update(deltaTime,noiseMap,preySpatialMap,circularOffsets):female->update(deltaTime,noiseMap,preySpatialMap,circularOffsets);
            if(flag.first==1 || flag.first==2){//Hunt Rabbit
                AnimalHandle prey = rabbits.handle(flag.second);
                if(flag.first==1 && rabbits.getMale(prey)){
                    huntEvents.push_back({h,prey});
                }else if(flag.first==2 && rabbits.getFemale(prey)){
                    huntEvents.push_back({h,prey});
                }
            }else if(flag.first==5){//Try to Mate
                AnimalHandle partner = foxes.handle(flag.second);
                if(male){
                    matingEvents.push_back({h,partner});
                }else{
                    matingEvents.push_back({partner,h});
                }
            }else if(flag.first==3 && female){//Give Birth
                birthEvents.push_back({h,female->fatherGenes,randomInt(foxReproduction.minChildren,foxReproduction.maxChildren)});
            }else if(flag.first==4){//Death Animation Finished
                foxDeaths.push_back(h);
            }
        }

        //Remove the animals whose death animations have finished
        for(const auto& h:rabbitDeaths) rabbits.remove(h);
        for(const auto& h:foxDeaths) foxes.remove(h);

        //Resolve hunts before reproduction so dead rabbits cannot mate or give birth
        for(const auto& event:huntEvents){
            auto* fox = foxes.get(event.fox);
            auto* prey = rabbits.get(event.prey);
            if(!fox || !prey || fox->dead || prey->dead) continue;

            //Check the actual positions instead of the old snapshot positions
            glm::vec3 diff = prey->transform.position - fox->transform.position;
            diff.y = 0.0f;
            if(glm::dot(diff,diff)>0.25f) continue;

            //Reward only the first fox that successfully removes the prey
            if(rabbits.remove(event.prey)){
                fox->hunger -= randomFloat(4.8f,5.8f);
                fox->thirst += randomFloat(0.2f,0.4f);
                std::cout<<"Fox "<<fox->locID<<" ate a rabbit.\n";
            }
        }

        //Resolve the mating events
        resolveMatingEvents(rabbits,matingEvents);
        resolveMatingEvents(foxes,matingEvents);

        //Resolve Birth Events
        resolveBirthEvents(rabbits,birthEvents,noiseMap,rabbitReproduction);
        resolveBirthEvents(foxes,birthEvents,noiseMap,foxReproduction);

        //Remove the carrots from the instance and the pool
        carrotInstanceData.erase(std::remove_if(carrotInstanceData.begin(),carrotInstanceData.end(),
                [&](const glm::vec4& carrot){
                    return removeCarrots.count(
                        static_cast<int>(carrot.w)
                    ) > 0;
                }
            ),
            carrotInstanceData.end()
        );
        for(int i:removeCarrots){
            carrotPool.release(i);
        }
        //Spawn new carrots to match rabbit population
        numCarrots = std::min(rabbits.size(),static_cast<int>(spawnPoints.size()));
        while(carrotInstanceData.size() <
            static_cast<size_t>(numCarrots) &&
            carrotPool.hasFree()){
            int locID = carrotPool.acquire(gen);
            glm::vec3 spawnPoint(spawnPoints[locID].x,-0.2f,spawnPoints[locID].y);
            carrotInstanceData.emplace_back(spawnPoint, locID);
        }
        //Send the new data to the VBO
        glBindBuffer(GL_ARRAY_BUFFER, carrotPos);
        glBufferSubData(GL_ARRAY_BUFFER, 0, carrotInstanceData.size()*sizeof(glm::vec4), carrotInstanceData.data());

        hud.beginFrame(window);
        std::ostringstream fps;
        fps<<"FPS: "<< int(1/deltaTime);
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);
        hud.drawText(fps.str(),10,10,2.0f,glm::vec4(1.0f),WINDOW_WIDTH,WINDOW_HEIGHT);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        hud.endFrame();
        if (takeScreenshot) saveScreenshot(window);
        takeScreenshot = false;

        glfwSwapBuffers(window);
    }
    rabbits.cleanup();
    foxes.cleanup();
    hud.cleanup();
    glfwTerminate();
    return 0;
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

void processInput(GLFWwindow* window) {

    if (hudMode || hud.wantsKeyboard())
        return;

    bool zKeyIsPressed =
        glfwGetKey(window, GLFW_KEY_Z) == GLFW_PRESS;

    if (zKeyIsPressed && !zKeyWasPressed)
        wireframe = !wireframe;

    zKeyWasPressed = zKeyIsPressed;

    bool pKeyIsPressed =
        glfwGetKey(window, GLFW_KEY_P) == GLFW_PRESS;

    if (pKeyIsPressed && !pKeyWasPressed)
        takeScreenshot = true;

    pKeyWasPressed = pKeyIsPressed;

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.ProcessKeyboard(FORWARD, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.ProcessKeyboard(BACKWARD, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.ProcessKeyboard(LEFT, deltaTime);

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.ProcessKeyboard(RIGHT, deltaTime);
}

void mouse_callback(GLFWwindow* window,
                    double xposIn, double yposIn) {

    if (hudMode) {
        firstMouse = true;
        return;
    }

    float xpos = static_cast<float>(xposIn);
    float ypos = static_cast<float>(yposIn);

    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;

    lastX = xpos;
    lastY = ypos;

    camera.ProcessMouseMovement(xoffset, yoffset);
}

void scroll_callback(GLFWwindow* window,
                     double xoffset, double yoffset) {

    if (hudMode)
        return;

    camera.ProcessMouseScroll(
        static_cast<float>(yoffset));
}

void saveScreenshot(GLFWwindow* window) {
    int w, h;
    glfwGetFramebufferSize(window, &w, &h);

    std::vector<unsigned char> pixels(w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    char name[64];
    std::time_t t = std::time(nullptr);
    std::strftime(name, sizeof(name), "screenshot_%Y%m%d_%H%M%S.png", std::localtime(&t));

    stbi_flip_vertically_on_write(1);
    if (stbi_write_png(name, w, h, 3, pixels.data(), w * 3))
        std::cout << "Saved " << name << std::endl;
    else
        std::cout << "Failed to save screenshot" << std::endl;
}

void key_callback(GLFWwindow* window, int key,
                  int scancode, int action, int mods) {

    // Toggle between camera and HUD mode
    if (key == GLFW_KEY_TAB && action == GLFW_PRESS) {
        hudMode = !hudMode;

        firstMouse = true;

        glfwSetInputMode(window, GLFW_CURSOR,
            hudMode ? GLFW_CURSOR_NORMAL
                    : GLFW_CURSOR_DISABLED);

        return;
    }

    // Give the HUD priority over keyboard input
    if (hudMode && hud.onKey(key, action, mods))
        return;

    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);
}

void char_callback(GLFWwindow* window,
                   unsigned int codepoint) {
    if (hudMode)
        hud.onChar(codepoint);
}