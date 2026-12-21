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
#include "randomPool.h"
#include "gridSearch.h"
#include<unordered_set>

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

//Spatial Map
std::unordered_map<int,std::vector<std::pair<glm::vec4,int>>> spatialMap;

void computeSpatialMap(const std::vector<glm::vec4>& carrotInstanceData, const std::vector<MaleRabbit>& maleRabbits, const std::vector<FemaleRabbit>& femaleRabbits){
    spatialMap.clear();
    //Carrots
    for(unsigned int i=0; i<carrotInstanceData.size(); i++){
        glm::vec3 pos = glm::vec3(carrotInstanceData[i]);
        spatialMap[spatialHash(pos)].push_back({glm::vec4(pos,static_cast<int>(EntityType::Carrot)),carrotInstanceData[i].w});
    }
    for(unsigned int i=0; i<maleRabbits.size(); i++){
        glm::vec3 pos = maleRabbits[i].transform.position;
        spatialMap[spatialHash(pos)].push_back({glm::vec4(pos,static_cast<int>(EntityType::MaleRabbit)), i});
    }
    for(unsigned int i=0; i<femaleRabbits.size(); i++){
        glm::vec3 pos = femaleRabbits[i].transform.position;
        spatialMap[spatialHash(pos)].push_back({glm::vec4(pos,static_cast<int>(EntityType::FemaleRabbit)), i});
    }
}

bool tryMating(MaleRabbit& male, FemaleRabbit& female){
    float alpha = 0.5f;
    float attraction = (male.attractiveness*female.attractiveness)/100.0f;
    float hm = std::max(0.0f, male.hunger)/male.HUNGER_THRESHOLD;
    float hf = std::max(0.0f, female.hunger)/female.HUNGER_THRESHOLD;
    float fitness = std::exp(-alpha * (hm*hm + hf*hf));
    float probability = attraction * fitness;
    return randomFloat(0,1) < probability;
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
    std::cout<<std::endl;
    meshlodah.loadFBX("rabbit.fbx",rabbitVertices, rabbitIndices,rabbitMaterials, true);
    Mesh rabbit = Mesh(rabbitVertices, rabbitIndices);
    //Setting up the materials buffer
    glBindVertexArray(rabbit.vao);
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
    glBindVertexArray(rabbit.vao);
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

    //Make multiple Rabbits
    int RABBIT_COUNT = 100; //Initial Rabbit Population
    const int BONE_COUNT = rabbitAnimation.skeleton->skeleton.boneMap.size();
    std::vector<glm::mat4> allBoneMatrices(RABBIT_COUNT * BONE_COUNT, glm::mat4(1.0f));
    //Add different animators for all rabbits
    std::vector<Animator> rabbitAnimators;
    rabbitAnimators.reserve(RABBIT_COUNT);
    //Add different model matrices for all rabbits
    std::vector<glm::mat4> allModelMatrices;
    allModelMatrices.reserve(RABBIT_COUNT);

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
    
    //For safety we clamp the number of rabbits by the number of found points
    RABBIT_COUNT = std::min(RABBIT_COUNT, (int)spawnPoints.size());
    //Add male rabbit structs
    std::vector<MaleRabbit> maleRabbits;
    maleRabbits.reserve(RABBIT_COUNT/2);
    //Add female rabbit structs
    std::vector<FemaleRabbit> femaleRabbits;
    femaleRabbits.reserve(RABBIT_COUNT - RABBIT_COUNT/2);

    //Make an entity SSBO index map
    //This puts the index of the SSBO data at the instance location in the vector
    std::vector<int> maleIndexMap;
    std::vector<int> femaleIndexMap;
    maleIndexMap.reserve(RABBIT_COUNT/2);
    femaleIndexMap.reserve(RABBIT_COUNT- RABBIT_COUNT/2);
    //Make the random position pool for the rabbits
    RandomIdPool rabbitPool = RandomIdPool(spawnPoints.size());
    std::vector<int> locIDs;
    locIDs.reserve(RABBIT_COUNT);
    //Put all the initial model matrices and animators in their vectors
    for(unsigned int i=0; i<RABBIT_COUNT/2; i++){
        int locID = rabbitPool.acquire(gen);
        locIDs.push_back(locID);
        glm::vec3 p = glm::vec3(spawnPoints[locID].x, 0, spawnPoints[locID].y);
        glm::mat4 T = glm::translate(glm::mat4(1.0f), p);
        glm::mat4 S = glm::scale(glm::mat4(1.0f), glm::vec3(0.003f));
        allModelMatrices.push_back(T * S);
        rabbitAnimators.emplace_back(rabbitAnimation);
        rabbitAnimators.back().play("Armature.001|Armature.001|Idle");
        maleIndexMap.push_back(allModelMatrices.size()-1);
    }
    for(unsigned int i=0; i<RABBIT_COUNT - RABBIT_COUNT/2; i++){
        int locID = rabbitPool.acquire(gen);
        locIDs.push_back(locID);
        glm::vec3 p = glm::vec3(spawnPoints[locID].x, 0, spawnPoints[locID].y);
        glm::mat4 T = glm::translate(glm::mat4(1.0f), p);
        glm::mat4 S = glm::scale(glm::mat4(1.0f), glm::vec3(0.003f));
        allModelMatrices.push_back(T * S);
        rabbitAnimators.emplace_back(rabbitAnimation);
        rabbitAnimators.back().play("Armature.001|Armature.001|Idle");
        femaleIndexMap.push_back(allModelMatrices.size()-1);
    }
    //Setup the Rabbit Structs
    for(const unsigned int i : maleIndexMap){
        maleRabbits.emplace_back(&rabbit, &rabbitAnimators[i], &allModelMatrices[i]);
        maleRabbits.back().locID = locIDs[i];
    }

    for(const unsigned int i : femaleIndexMap){
        femaleRabbits.emplace_back(&rabbit, &rabbitAnimators[i], &allModelMatrices[i]);
        femaleRabbits.back().locID = locIDs[i];
    }
    //Setup the SSBOs
    unsigned int boneSSBO;
    glGenBuffers(1, &boneSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, boneSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, allBoneMatrices.size()*sizeof(glm::mat4), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, boneSSBO);
    unsigned int modelSSBO;
    glGenBuffers(1, &modelSSBO);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, modelSSBO);
    glBufferData(GL_SHADER_STORAGE_BUFFER, allModelMatrices.size()*sizeof(glm::mat4), nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, modelSSBO);
    //Setup the entity index maps
    glBindVertexArray(rabbit.vao);
    unsigned int maleMap;
    glGenBuffers(1, &maleMap);
    glBindBuffer(GL_ARRAY_BUFFER, maleMap);
    glBufferData(GL_ARRAY_BUFFER, maleIndexMap.size()*sizeof(int), maleIndexMap.data(), GL_DYNAMIC_DRAW);
    glVertexAttribIPointer(5, 1, GL_INT, sizeof(int), (void*)0);
    glEnableVertexAttribArray(5);
    glVertexAttribDivisor(5, 1);
    unsigned int femaleMap;
    glGenBuffers(1, &femaleMap);
    glBindBuffer(GL_ARRAY_BUFFER, femaleMap);
    glBufferData(GL_ARRAY_BUFFER, femaleIndexMap.size()*sizeof(int), femaleIndexMap.data(), GL_DYNAMIC_DRAW);
    glVertexAttribIPointer(6, 1, GL_INT, sizeof(int), (void*)0);
    glEnableVertexAttribArray(6);
    glVertexAttribDivisor(6, 1);
    glBindVertexArray(0);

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
    int numCarrots = RABBIT_COUNT;//Always maintain number of carrots equivalent to the number of rabbits
    numCarrots = std::min(numCarrots, (int)spawnPoints.size());//For safety always clamp the carrots by number of available locations
    std::vector<glm::vec4> carrotInstanceData;
    //Put the carrot spawn positions and their pool IDs in the vector
    carrotInstanceData.reserve(numCarrots);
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
    glBufferData(GL_ARRAY_BUFFER, carrotInstanceData.size()*sizeof(glm::vec4), carrotInstanceData.data(), GL_DYNAMIC_DRAW);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(glm::vec4), (void*)0);
    glEnableVertexAttribArray(3);
    glVertexAttribDivisor(3, 1);
    glBindVertexArray(0);
    //Make the Shader
    Shader carrotShader = Shader("src/carrot.vs", "src/carrot.fs");

    //Hashing the Locations needed to lookup
    //Making the circular offsets for hash lookup
    auto circularOffsets = buildCircularOffsets(static_cast<int>(std::ceil(6.0f + 1.41421356237f))); // ceil(8.5f)
    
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
        computeSpatialMap(carrotInstanceData, maleRabbits, femaleRabbits);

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

        rabbitShader.use();
        rabbitShader.setMat4("projection", projection);
        rabbitShader.setMat4("view", camera.GetViewMatrix());
        rabbitShader.setInt("bonesPerInstance", BONE_COUNT);
        rabbitShader.setMat4("globalMeshTransform", rabbitAnimation.skeleton->meshGlobalTransform);

        //Setup the final matrices based on the state of the animators
        #pragma omp parallel for
        for (int i = 0; i < RABBIT_COUNT; i++) {

            rabbitAnimators[i].update(deltaTime);

            const auto& matrices =
                rabbitAnimators[i].getBoneMatrices();

            std::copy(
                matrices.begin(),
                matrices.end(),
                allBoneMatrices.begin() + i * BONE_COUNT
            );
        }
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, boneSSBO);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, allBoneMatrices.size()*sizeof(glm::mat4), allBoneMatrices.data());
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, modelSSBO);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, allModelMatrices.size()*sizeof(glm::mat4), allModelMatrices.data());
        glBindVertexArray(rabbit.vao);
        //Draw Male Rabbits
        glEnableVertexAttribArray(5);
        glDisableVertexAttribArray(6);
        rabbitShader.setInt("isMale", 1);
        glDrawElementsInstanced(GL_TRIANGLES, rabbit.indices.size(), GL_UNSIGNED_INT, nullptr, maleRabbits.size());
        //Draw Female Rabbits
        glDisableVertexAttribArray(5);
        glEnableVertexAttribArray(6);
        rabbitShader.setInt("isMale", 0);
        glDrawElementsInstanced(GL_TRIANGLES, rabbit.indices.size(), GL_UNSIGNED_INT, nullptr, femaleRabbits.size());
        glBindVertexArray(0);

        //Issue the draw call for the carrots
        carrotShader.use();
        carrotShader.setMat4("projection", projection);
        carrotShader.setMat4("view", camera.GetViewMatrix());
        carrotShader.setFloat("scale", 0.005f);
        glBindVertexArray(carrot.vao);
        glDrawElementsInstanced(GL_TRIANGLES, carrot.indices.size(), GL_UNSIGNED_INT, nullptr, numCarrots);
        glBindVertexArray(0);

        //For the next frame
        //Update the states for all rabbits
        std::unordered_set<int> removeCarrots;
        //Update the states for male rabbits
        for(auto& rabbit: maleRabbits){
            auto flag = rabbit.update(deltaTime, noiseMap, spatialMap, circularOffsets);
            if(flag.first==1){//Delete the carrot
                removeCarrots.insert(flag.second);
            }else if(flag.first==2){//Try to mate with the rabbit
                if(tryMating(rabbit, femaleRabbits[flag.second])){
                    //If they successfully mate
                    rabbit.matedSuccessfully = true;
                }
            }
        }
        //Update the states for female rabbits
        for(auto& rabbit: femaleRabbits){
            auto flag = rabbit.update(deltaTime, noiseMap, spatialMap, circularOffsets);
            if(flag.first==1){//Delete the carrot
                removeCarrots.insert(flag.second);
            }else if(flag.first==2){//Try to mate with the rabbit
                if(tryMating(maleRabbits[flag.second], rabbit)){
                    //If they successfully mate
                    rabbit.matedSuccessfully = true;
                }
            }
        }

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
        int toSpawn = numCarrots - carrotInstanceData.size();
        for(unsigned int i=0; i<toSpawn; i++){
            int locID = carrotPool.acquire(gen);
            glm::vec3 spawnPoint = glm::vec3(spawnPoints[locID].x, -0.2f, spawnPoints[locID].y);
            carrotInstanceData.push_back(glm::vec4(spawnPoint, locID));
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