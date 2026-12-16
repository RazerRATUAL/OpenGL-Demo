#include "Mesh.hpp"

namespace gps {

    Mesh::Mesh(std::vector<Vertex> vertices, std::vector<GLuint> indices, std::vector<Texture> textures,
               bool windAffected, bool doubleSided)
        : vertices(std::move(vertices)),
          indices(std::move(indices)),
          textures(std::move(textures)),
          windAffected(windAffected),
          doubleSided(doubleSided) {
        for (const auto& tex : this->textures) {
            if (tex.type == "diffuseTexture") diffuseTexId = tex.id;
            else if (tex.type == "specularTexture") specularTexId = tex.id;
            else if (tex.type == "maskTexture") maskTexId = tex.id;
        }
        this->setupMesh();
    }

    Buffers Mesh::getBuffers() {
        return this->buffers;
    }

    void Mesh::Draw(const gps::Shader& shader) {
        if (diffuseTexId != 0) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, diffuseTexId);
        }
        if (specularTexId != 0) {
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, specularTexId);
        }
        if (maskTexId != 0) {
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, maskTexId);
        }

        if (shader.locHasDiffuseMap != -1) glUniform1i(shader.locHasDiffuseMap, diffuseTexId != 0 ? 1 : 0);
        if (shader.locHasSpecularMap != -1) glUniform1i(shader.locHasSpecularMap, specularTexId != 0 ? 1 : 0);
        if (shader.locHasAlphaMask != -1) glUniform1i(shader.locHasAlphaMask, maskTexId != 0 ? 1 : 0);
        if (shader.locWindAffected != -1) glUniform1i(shader.locWindAffected, windAffected ? 1 : 0);

        if (doubleSided) {
            glDisable(GL_CULL_FACE);
        }

        glBindVertexArray(this->buffers.VAO);
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(this->indices.size()), GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);

        if (doubleSided) {
            glEnable(GL_CULL_FACE);
        }
    }

    void Mesh::setupMesh() {
        glGenVertexArrays(1, &this->buffers.VAO);
        glGenBuffers(1, &this->buffers.VBO);
        glGenBuffers(1, &this->buffers.EBO);

        glBindVertexArray(this->buffers.VAO);
        glBindBuffer(GL_ARRAY_BUFFER, this->buffers.VBO);
        glBufferData(GL_ARRAY_BUFFER, this->vertices.size() * sizeof(Vertex), this->vertices.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, this->buffers.EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, this->indices.size() * sizeof(GLuint), this->indices.data(), GL_STATIC_DRAW);

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid*)offsetof(Vertex, Normal));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid*)offsetof(Vertex, TexCoords));

        glBindVertexArray(0);
    }
}
