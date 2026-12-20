#ifndef OBJECTS_H
#define OBJECTS_H

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include <glm/gtc/quaternion.hpp>


class Transform{
    public:
        glm::vec3 position;
        glm::vec3 rotation;
        glm::vec3 scale;
        glm::quat orientation;

        Transform(){
            this->position = glm::vec3(0.0f);
            this->rotation = glm::vec3(0.0f);
            this->scale = glm::vec3(1.0f);
            this->orientation = glm::quat(glm::radians(this->rotation));
        }

        Transform(glm::vec3 position, glm::vec3 rotation, glm::vec3 scale){
            this->position = position;
            this->rotation = rotation;
            this->scale = scale;
            this->orientation = glm::quat(glm::radians(rotation));
        }

        void updatePosition(glm::vec3 newPosition){
            this->position = newPosition;
        }

        void updateRotation(glm::vec3 newRotation){
            this->rotation = newRotation;
            this->orientation = glm::quat(glm::radians(newRotation));
        }

        void updateScale(glm::vec3 newScale){
            this->scale = newScale;
        }

        glm::mat4 getModel(){
            glm::mat4 T = glm::translate(glm::mat4(1.0f), position);
            glm::mat4 R = glm::mat4_cast(orientation);
            glm::mat4 S = glm::scale(glm::mat4(1.0f), scale);
            return T * R * S;
        }
};

class Mesh{
    private:
        inline static unsigned int newid=0;
    public:
        inline static unsigned int activeMeshes=0;
        unsigned int ID;
        unsigned int vao, vbo, ibo;
        std::vector<glm::vec3> vertices;//vertices assume {position,normal,position,normal,...} format
        std::vector<unsigned int> indices;
        Mesh(std::vector<glm::vec3>& vertices, std::vector<unsigned int>& indices, bool withoutNormal=false){
            this->vertices = vertices;
            this->indices = indices;
            this->ID = newid;
            glGenBuffers(1, &vbo);
            glGenBuffers(1, &ibo);
            glGenVertexArrays(1, &vao);
            glBindVertexArray(vao);
            glBindBuffer(GL_ARRAY_BUFFER, vbo);
            glBufferData(GL_ARRAY_BUFFER, vertices.size()*sizeof(glm::vec3), vertices.data(), GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size()*sizeof(unsigned int), indices.data(),GL_STATIC_DRAW);
            glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,(2-static_cast<int>(withoutNormal))*sizeof(glm::vec3),(void*)0);
            glEnableVertexAttribArray(0);
            if(withoutNormal==false){
                glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,2*sizeof(glm::vec3),(void*)sizeof(glm::vec3));
                glEnableVertexAttribArray(1);
            }
            glBindVertexArray(0);
            newid++;
            activeMeshes++;
        }

        ~Mesh(){
            glDeleteVertexArrays(1, &vao);
            glDeleteBuffers(1, &vbo);
            glDeleteBuffers(1, &ibo);
            activeMeshes--;
        }
};

enum class DrawMode{
    TRIANGLES,
    POINTS
};

class Object{
    public:
        Transform transform;
        Mesh* mesh;
        Object(Mesh& mesh, glm::vec3 position, glm::vec3 rotation, glm::vec3 scale) : transform(position,rotation,scale),mesh(&mesh){}

        void draw(DrawMode drawMode = DrawMode::TRIANGLES){
            GLenum mode[2] = {GL_TRIANGLES, GL_POINTS};
            //Assuming shader has been bound and uniforms set, for now
            glBindVertexArray(mesh->vao);
            glPointSize(5.0f);
            glDrawElements(mode[static_cast<int>(drawMode)],mesh->indices.size(),GL_UNSIGNED_INT,(void*)0);
            glBindVertexArray(0);
        }

        glm::mat4 getModel(){
            glm::mat4 T = glm::translate(glm::mat4(1.0f),transform.position);
            glm::mat4 R = glm::mat4_cast(transform.orientation);
            glm::mat4 S = glm::scale(glm::mat4(1.0f),transform.scale);
            return T*R*S;
        }
};

#endif