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
    Wolf = 1,
    MaleRabbit = 2,
    FemaleRabbit = 3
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

    bool foundWolf = false;
    glm::vec3 closestWolfPos = glm::vec3(0.0f);
    float closestWolfDistSq = FLT_MAX;
    int closestWolfLocID = -1;
};

inline PerceptionResult perceptionSearch(
    const glm::vec3& pos,
    float eyesight,
    int gridSize,
    const std::unordered_map<int, std::vector<std::pair<glm::vec4, int>>>& spatialMap,
    const std::vector<GridOffset>& circularOffsets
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
            //Check if we found a closer wolf
            else if(type == EntityType::Wolf &&
                    distSq < result.closestWolfDistSq){

                result.foundWolf = true;
                result.closestWolfPos = targetPos;
                result.closestWolfDistSq = distSq;
                result.closestWolfLocID = locID;
            }
        }
    }

    return result;
}

#endif