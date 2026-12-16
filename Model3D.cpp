#include "Model3D.hpp"
#include <algorithm>

namespace gps {

    static std::string normalizePathSeparators(std::string path) {
        std::replace(path.begin(), path.end(), '\\', '/');
        return path;
    }

    void Model3D::LoadModel(std::string fileName) {
        std::string basePath = fileName.substr(0, fileName.find_last_of('/')) + "/";
        ReadOBJ(fileName, basePath);
    }

    void Model3D::LoadModel(std::string fileName, std::string basePath) {
        ReadOBJ(fileName, basePath);
    }

    void Model3D::Draw(const gps::Shader& shaderProgram) {
        shaderProgram.useShaderProgram();
        for (size_t i = 0; i < meshes.size(); i++)
            meshes[i].Draw(shaderProgram);
    }

    void Model3D::ReadOBJ(std::string fileName, std::string basePath) {
        std::cout << "Loading : " << fileName << std::endl;
        tinyobj::attrib_t attrib;
        std::vector<tinyobj::shape_t> shapes;
        std::vector<tinyobj::material_t> materials;

        std::string err;
        bool ret = tinyobj::LoadObj(&attrib, &shapes, &materials, &err, fileName.c_str(), basePath.c_str(), GL_TRUE);

        if (!err.empty()) {
            std::cerr << err << std::endl;
        }
        if (!ret) {
            exit(1);
        }

        std::cout << "# of shapes    : " << shapes.size() << std::endl;
        std::cout << "# of materials : " << materials.size() << std::endl;

        for (size_t s = 0; s < shapes.size(); s++) {
            std::vector<gps::Vertex> vertices;
            std::vector<GLuint> indices;
            std::vector<gps::Texture> textures;

            size_t index_offset = 0;
            for (size_t f = 0; f < shapes[s].mesh.num_face_vertices.size(); f++) {
                int fv = shapes[s].mesh.num_face_vertices[f];

                for (int v = 0; v < fv; v++) {
                    tinyobj::index_t idx = shapes[s].mesh.indices[index_offset + v];

                    float vx = attrib.vertices[3 * idx.vertex_index + 0];
                    float vy = attrib.vertices[3 * idx.vertex_index + 1];
                    float vz = attrib.vertices[3 * idx.vertex_index + 2];

                    float nx = 0.0f, ny = 1.0f, nz = 0.0f;
                    if (idx.normal_index != -1 && (size_t)(3 * idx.normal_index + 2) < attrib.normals.size()) {
                        nx = attrib.normals[3 * idx.normal_index + 0];
                        ny = attrib.normals[3 * idx.normal_index + 1];
                        nz = attrib.normals[3 * idx.normal_index + 2];
                    }

                    float tx = 0.0f, ty = 0.0f;
                    if (idx.texcoord_index != -1 && (size_t)(2 * idx.texcoord_index + 1) < attrib.texcoords.size()) {
                        tx = attrib.texcoords[2 * idx.texcoord_index + 0];
                        ty = attrib.texcoords[2 * idx.texcoord_index + 1];
                    }

                    gps::Vertex currentVertex;
                    currentVertex.Position = glm::vec3(vx, vy, vz);
                    currentVertex.Normal = glm::vec3(nx, ny, nz);
                    currentVertex.TexCoords = glm::vec2(tx, ty);

                    vertices.push_back(currentVertex);
                    indices.push_back(static_cast<GLuint>(index_offset + v));
                }

                index_offset += fv;
            }

            bool windAffected = false;
            bool doubleSided = false;

            size_t a = shapes[s].mesh.material_ids.size();
            if (a > 0 && !materials.empty()) {
                int materialId = shapes[s].mesh.material_ids[0];
                if (materialId >= 0 && static_cast<size_t>(materialId) < materials.size()) {
                    const auto& mat = materials[materialId];

                    // Detect banners/curtains and foliage for wind sway and double-sided rendering
                    const std::string& mName = mat.name;
                    if (mName.find("fabric") != std::string::npos ||
                        mName == "leaf" ||
                        mName == "Material__57") {
                        windAffected = true;
                        doubleSided = true;
                    }
                    if (mName == "chain") {
                        doubleSided = true;
                    }

                    std::string diffusePath = normalizePathSeparators(mat.diffuse_texname);
                    if (!diffusePath.empty()) {
                        textures.push_back(LoadTexture(basePath + diffusePath, "diffuseTexture", true));
                    }

                    std::string specularPath = normalizePathSeparators(mat.specular_texname);
                    if (!specularPath.empty()) {
                        textures.push_back(LoadTexture(basePath + specularPath, "specularTexture", false));
                    }

                    std::string alphaPath = normalizePathSeparators(mat.alpha_texname);
                    if (!alphaPath.empty() && alphaPath != diffusePath) {
                        textures.push_back(LoadTexture(basePath + alphaPath, "maskTexture", false));
                        doubleSided = true;
                    }
                }
            }

            if (!vertices.empty()) {
                meshes.push_back(gps::Mesh(std::move(vertices), std::move(indices), std::move(textures), windAffected, doubleSided));
            }
        }
    }

    gps::Texture Model3D::LoadTexture(std::string path, std::string type, bool srgb) {
        for (size_t i = 0; i < loadedTextures.size(); i++) {
            if (loadedTextures[i].path == path && loadedTextures[i].type == type) {
                return loadedTextures[i];
            }
        }

        gps::Texture currentTexture;
        currentTexture.id = ReadTextureFromFile(path.c_str(), srgb);
        currentTexture.type = type;
        currentTexture.path = path;

        loadedTextures.push_back(currentTexture);
        return currentTexture;
    }

    GLuint Model3D::ReadTextureFromFile(const char* file_name, bool srgb) {
        int x, y, n;
        int force_channels = 4;
        unsigned char* image_data = stbi_load(file_name, &x, &y, &n, force_channels);

        if (!image_data) {
            fprintf(stderr, "ERROR: could not load %s\n", file_name);
            return 0;
        }

        int width_in_bytes = x * 4;
        int half_height = y / 2;
        for (int row = 0; row < half_height; row++) {
            unsigned char* top = image_data + row * width_in_bytes;
            unsigned char* bottom = image_data + (y - row - 1) * width_in_bytes;
            for (int col = 0; col < width_in_bytes; col++) {
                std::swap(top[col], bottom[col]);
            }
        }

        GLuint textureID;
        glGenTextures(1, &textureID);
        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            srgb ? GL_SRGB_ALPHA : GL_RGBA,
            x,
            y,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            image_data
        );
        glGenerateMipmap(GL_TEXTURE_2D);

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glBindTexture(GL_TEXTURE_2D, 0);

        stbi_image_free(image_data);
        return textureID;
    }

    Model3D::~Model3D() {
        for (size_t i = 0; i < loadedTextures.size(); i++) {
            glDeleteTextures(1, &loadedTextures[i].id);
        }
        for (size_t i = 0; i < meshes.size(); i++) {
            Buffers b = meshes[i].getBuffers();
            glDeleteBuffers(1, &b.VBO);
            glDeleteBuffers(1, &b.EBO);
            glDeleteVertexArrays(1, &b.VAO);
        }
    }
}
