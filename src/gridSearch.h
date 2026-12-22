#ifndef GRID_SEARCH_H
#define GRID_SEARCH_H

#include <glm/glm.hpp>
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cfloat>
#include <utility>

//Different types of entities in the world
enum class EntityType : int {
    Carrot = 0,
    MaleWolf = 1,
    FemaleWolf = 2,
    MaleRabbit = 3,
    FemaleRabbit = 4
};

struct GridOffset {
    int dx, dz, distSq;
};

//Generate the circular offsets for the maximum possible eyesight
inline std::vector<GridOffset> buildCircularOffsets(int maxRadius){
    std::vector<GridOffset> offsets;
    int rSq = maxRadius * maxRadius;

    //Find all the cells that lie within the circle
    for(int dz = -maxRadius; dz <= maxRadius; dz++){
        for(int dx = -maxRadius; dx <= maxRadius; dx++){
            int d2 = dx*dx + dz*dz;
            if(d2 <= rSq){
                offsets.push_back({dx, dz, d2});
            }
        }
    }

    //Sort the offsets according to their distance from the centre
    std::sort(offsets.begin(), offsets.end(),
        [](const GridOffset& a, const GridOffset& b){
            return a.distSq < b.distSq;
        });

    return offsets;
}

//Store the results of the perception search
struct PerceptionResult {
    bool foundCarrot = false;
    glm::vec3 closestCarrotPos = glm::vec3(0.0f);
    float closestCarrotDistSq = FLT_MAX;
    int closestCarrotLocID = -1;

    bool foundMaleWolf = false;
    glm::vec3 closestMaleWolfPos = glm::vec3(0.0f);
    float closestMaleWolfDistSq = FLT_MAX;
    int closestMaleWolfLocID = -1;

    bool foundFemaleWolf = false;
    glm::vec3 closestFemaleWolfPos = glm::vec3(0.0f);
    float closestFemaleWolfDistSq = FLT_MAX;
    int closestFemaleWolfLocID = -1;

    bool foundWater = false;
    glm::vec3 closestWaterPos = glm::vec3(0.0f);
    float closestWaterDistSq = FLT_MAX;

    bool foundMaleRabbit = false;
    glm::vec3 closestMaleRabbitPos = glm::vec3(0.0f);
    float closestMaleRabbitDistSq = FLT_MAX;
    int closestMaleRabbitLocID = -1;

    bool foundFemaleRabbit = false;
    glm::vec3 closestFemaleRabbitPos = glm::vec3(0.0f);
    float closestFemaleRabbitDistSq = FLT_MAX;
    int closestFemaleRabbitLocID = -1;
};

inline PerceptionResult perceptionSearch(
    const glm::vec3& pos,
    float eyesight,
    int gridSize,
    const std::unordered_map<int, std::vector<std::pair<glm::vec4, int>>>& spatialMap,
    const std::vector<GridOffset>& circularOffsets,
    const std::vector<float>& noiseMap
){
    PerceptionResult result;

    //Find the cell in which the animal currently is
    int cx = static_cast<int>(std::floor(pos.x));
    int cz = static_cast<int>(std::floor(pos.z));

    //Check if the animal is out of Bounds
    if(cx < 0 || cx >= gridSize || cz < 0 || cz >= gridSize){
        return result;
    }

    //Increase the radius slightly so that we dont miss any cells
    int maxCellRadius = static_cast<int>(
        std::ceil(eyesight + 1.41421356237f)
    );

    int maxCellRadiusSq = maxCellRadius * maxCellRadius;
    float eyesightSq = eyesight * eyesight;

    //Iterate over all the cells within the eyesight radius
    for(const auto& o : circularOffsets){

        //Stop searching once we go beyond the search radius
        if(o.distSq > maxCellRadiusSq){
            break;
        }

        int nx = cx + o.dx;
        int nz = cz + o.dz;

        //Make sure the cell isnt out of Bounds
        if(nx < 0 || nx >= gridSize || nz < 0 || nz >= gridSize){
            continue;
        }

        //Find the entities present in this cell
        int hash = nz * gridSize + nx;
        auto it = spatialMap.find(hash);
        //Look if the cell is a water source
        bool water = noiseMap[hash]<0.0f;
        std::pair<int,int> diff[4] = {{0,0},{1,0},{0,1},{1,1}};
        //If the cell is a water source and we haven't found one yet, add it
        if(water && result.foundWater==false){
            result.foundWater = true;
            //Check for the closest corner
            for(auto& [dx,dz]:diff){
                if(nx+dx>=0 && nx+dx<gridSize && nz+dz>=0 && nz+dz<gridSize){
                    glm::vec3 d = glm::vec3(nx+dx,0,nz+dz) - pos;
                    float dist = glm::dot(d,d);
                    if(dist<result.closestWaterDistSq){
                        result.closestWaterDistSq = dist;
                        result.closestWaterPos = glm::vec3(d+pos);
                    }
                }
            }
        }

        //If there are no entities in this cell move on
        if(it == spatialMap.end()){
            continue;
        }

        //Iterate over all the entities present in the cell
        for(const auto& entry : it->second){

            //Extract the position and type of the entity
            const glm::vec4& entity = entry.first;
            int locID = entry.second;

            glm::vec3 targetPos(entity.x, entity.y, entity.z);
            EntityType type = static_cast<EntityType>(
                static_cast<int>(entity.w)
            );

            //Find the actual distance between the animal and the entity
            //We only care about the XZ plane
            glm::vec2 diff(
                targetPos.x - pos.x,
                targetPos.z - pos.z
            );

            float distSq = glm::dot(diff, diff);

            //Ignore the entity if its outside the eyesight radius
            if(distSq > eyesightSq){
                continue;
            }

            //Check if we found a closer carrot
            if(type == EntityType::Carrot &&
            distSq < result.closestCarrotDistSq){

                result.foundCarrot = true;
                result.closestCarrotPos = targetPos;
                result.closestCarrotDistSq = distSq;
                result.closestCarrotLocID = locID;
            }
            //Check if we found a closer male rabbit
            else if(type == EntityType::MaleRabbit && result.closestMaleRabbitDistSq){
                result.foundMaleRabbit = true;
                result.closestMaleRabbitPos = targetPos;
                result.closestMaleRabbitDistSq = distSq;
                result.closestMaleRabbitLocID = locID;
            }
            //Check if we found a closer female rabbit
            else if(type == EntityType::FemaleRabbit && result.closestFemaleRabbitDistSq){
                result.foundFemaleRabbit = true;
                result.closestFemaleRabbitPos = targetPos;
                result.closestFemaleRabbitDistSq = distSq;
                result.closestFemaleRabbitLocID = locID;
            }
            //Check if we found a closer Male wolf
            else if(type == EntityType::MaleWolf && distSq < result.closestMaleWolfDistSq){

                result.foundMaleWolf = true;
                result.closestMaleWolfPos = targetPos;
                result.closestMaleWolfDistSq = distSq;
                result.closestMaleWolfLocID = locID;
            }
            //Check if we found a closer Female wolf
            else if(type == EntityType::FemaleWolf && distSq < result.closestFemaleWolfDistSq){
                result.foundFemaleWolf = true;
                result.closestFemaleWolfPos = targetPos;
                result.closestFemaleWolfDistSq = distSq;
                result.closestFemaleWolfLocID = locID;
            }
        }
    }

    return result;
}

#endif