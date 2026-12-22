#ifndef SPECIES_MANAGER_H
#define SPECIES_MANAGER_H

#include <glad/glad.h>
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <optional>
#include <variant>
#include <vector>
#include "animalKingdom.h"

template<typename Male, typename Female>
class SpeciesManager{
private:
    struct Slot{
        std::optional<Animator> animator;
        std::variant<std::monostate, Male, Female> animal;
        uint64_t generation = 1;
        int activePosition = -1;
    };

    struct InstanceData{
        int ssboIndex;
        int gender;
    };

    Species species;
    Mesh& mesh;
    AnimationObject& animation;
    int bonesPerInstance;
    GLuint boneBinding, modelBinding;

    //Fixed storage so animator and modelMatrix pointers never move
    std::vector<Slot> slots;
    std::vector<glm::mat4> modelMatrices;
    std::vector<glm::mat4> boneMatrices;

    //Indices of free and occupied slots
    std::vector<int> freeSlots;
    std::vector<int> activeSlots;
    std::vector<InstanceData> instanceData;

    GLuint boneSSBO = 0, modelSSBO = 0, instanceVBO = 0;

public:
    SpeciesManager(Species species, Mesh& mesh, AnimationObject& animation, int capacity, GLuint boneBinding, GLuint modelBinding) : species(species), mesh(mesh), animation(animation), bonesPerInstance(static_cast<int>(animation.skeleton->skeleton.boneMap.size())), boneBinding(boneBinding), modelBinding(modelBinding), slots(capacity), modelMatrices(capacity, glm::mat4(1.0f)), boneMatrices(static_cast<size_t>(capacity)*bonesPerInstance, glm::mat4(1.0f)){
        assert(capacity >= 0 && bonesPerInstance > 0);

        //Setup the free slots
        freeSlots.reserve(capacity);
        activeSlots.reserve(capacity);
        instanceData.reserve(capacity);
        for(int i=capacity-1; i>=0; i--){
            freeSlots.push_back(i);
        }

        //Setup the SSBOs
        glGenBuffers(1, &boneSSBO);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, boneSSBO);
        glBufferData(GL_SHADER_STORAGE_BUFFER, boneMatrices.size()*sizeof(glm::mat4), nullptr, GL_DYNAMIC_DRAW);

        glGenBuffers(1, &modelSSBO);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, modelSSBO);
        glBufferData(GL_SHADER_STORAGE_BUFFER, modelMatrices.size()*sizeof(glm::mat4), nullptr, GL_DYNAMIC_DRAW);

        //Setup one instance buffer for both genders
        glBindVertexArray(mesh.vao);
        glGenBuffers(1, &instanceVBO);
        glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
        glBufferData(GL_ARRAY_BUFFER, slots.size()*sizeof(InstanceData), nullptr, GL_DYNAMIC_DRAW);

        //SSBO index
        glVertexAttribIPointer(5, 1, GL_INT, sizeof(InstanceData), (void*)offsetof(InstanceData, ssboIndex));
        glEnableVertexAttribArray(5);
        glVertexAttribDivisor(5, 1);

        //Gender
        glVertexAttribIPointer(6, 1, GL_INT, sizeof(InstanceData), (void*)offsetof(InstanceData, gender));
        glEnableVertexAttribArray(6);
        glVertexAttribDivisor(6, 1);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    SpeciesManager(const SpeciesManager&) = delete;
    SpeciesManager& operator=(const SpeciesManager&) = delete;
    SpeciesManager(SpeciesManager&&) = delete;
    SpeciesManager& operator=(SpeciesManager&&) = delete;

    ~SpeciesManager(){
        cleanup();
    }

    bool hasFree() const{
        return !freeSlots.empty();
    }

    int size() const{
        return static_cast<int>(activeSlots.size());
    }

    int boneCount() const{
        return bonesPerInstance;
    }

    const std::vector<int>& indices() const{
        return activeSlots;
    }

    //Get a handle for a slot occupied in the current frame
    AnimalHandle handle(int i) const{
        if(i<0 || i>=static_cast<int>(slots.size()) || slots[i].activePosition<0) return {};
        return {species, i, slots[i].generation};
    }

    bool isValid(AnimalHandle h) const{
        return h.species==species && h.index>=0 && h.index<static_cast<int>(slots.size()) && slots[h.index].activePosition>=0 && slots[h.index].generation==h.generation;
    }

    Male* getMale(AnimalHandle h){
        if(!isValid(h)) return nullptr;
        return std::get_if<Male>(&slots[h.index].animal);
    }

    Female* getFemale(AnimalHandle h){
        if(!isValid(h)) return nullptr;
        return std::get_if<Female>(&slots[h.index].animal);
    }

    Animal* get(AnimalHandle h){
        if(auto* male = getMale(h)) return male;
        return getFemale(h);
    }

    AnimalHandle spawn(bool male, glm::vec3 pos, float scale, const std::string& idle){
        if(!hasFree()) return {};

        int i = freeSlots.back();
        auto& slot = slots[i];

        //Setup the model matrix before creating the Animal
        modelMatrices[i] = glm::translate(glm::mat4(1.0f), pos) * glm::scale(glm::mat4(1.0f), glm::vec3(scale));

        //Create a new animator and animal inside the free slot
        try{
            slot.animator.emplace(animation);
            slot.animator->play(idle);
            if(male){
                slot.animal.template emplace<Male>(&mesh, &*slot.animator, &modelMatrices[i]);
            }else{
                slot.animal.template emplace<Female>(&mesh, &*slot.animator, &modelMatrices[i]);
            }
        }catch(...){
            slot.animal.template emplace<std::monostate>();
            slot.animator.reset();
            throw;
        }

        freeSlots.pop_back();
        slot.activePosition = static_cast<int>(activeSlots.size());
        activeSlots.push_back(i);

        AnimalHandle h = handle(i);
        get(h)->locID = i;//Slot ID for logging, not the permanent identity
        return h;
    }

    bool remove(AnimalHandle h){
        if(!isValid(h)) return false;

        int i = h.index;
        auto& slot = slots[i];

        //Remove the slot from the active list without shifting animal data
        int lastSlot = activeSlots.back();
        int pos = slot.activePosition;
        activeSlots[pos] = lastSlot;
        slots[lastSlot].activePosition = pos;
        activeSlots.pop_back();

        //Destroy the animal before destroying the animator it references
        slot.animal.template emplace<std::monostate>();
        slot.animator.reset();
        slot.activePosition = -1;
        slot.generation++;
        freeSlots.push_back(i);
        return true;
    }

    //The corresponding shader must already be in use
    void draw(float deltaTime){
        if(activeSlots.empty()) return;

        //Update animation for occupied slots only
        int count = size();
        #pragma omp parallel for
        for(int n=0; n<count; n++){
            int i = activeSlots[n];
            auto& animator = *slots[i].animator;
            animator.update(deltaTime);
            const auto& matrices = animator.getBoneMatrices();
            assert(matrices.size()==static_cast<size_t>(bonesPerInstance));
            if(matrices.size()!=static_cast<size_t>(bonesPerInstance)) continue;
            std::copy(matrices.begin(), matrices.end(), boneMatrices.begin() + static_cast<size_t>(i)*bonesPerInstance);
        }

        //Build the packed instance list and find the highest occupied SSBO slot
        instanceData.clear();
        int uploadCount = 0;
        for(int i:activeSlots){
            int gender = std::holds_alternative<Male>(slots[i].animal)?1:0;
            instanceData.push_back({i, gender});
            uploadCount = std::max(uploadCount, i+1);
        }

        //Upload the SSBOs including any unused slots between occupied slots
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, boneBinding, boneSSBO);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, boneSSBO);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, static_cast<size_t>(uploadCount)*bonesPerInstance*sizeof(glm::mat4), boneMatrices.data());
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, modelBinding, modelSSBO);
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, modelSSBO);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, static_cast<size_t>(uploadCount)*sizeof(glm::mat4), modelMatrices.data());

        //Upload the actual instances and draw both genders together
        glBindBuffer(GL_ARRAY_BUFFER, instanceVBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, instanceData.size()*sizeof(InstanceData), instanceData.data());
        glBindVertexArray(mesh.vao);
        glDrawElementsInstanced(GL_TRIANGLES, static_cast<GLsizei>(mesh.indices.size()), GL_UNSIGNED_INT, nullptr, static_cast<GLsizei>(instanceData.size()));
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    //Call before glfwTerminate()
    void cleanup(){
        if(boneSSBO) glDeleteBuffers(1, &boneSSBO);
        if(modelSSBO) glDeleteBuffers(1, &modelSSBO);
        if(instanceVBO) glDeleteBuffers(1, &instanceVBO);
        boneSSBO = modelSSBO = instanceVBO = 0;
    }
};

#endif
