#include "ProceduralGeometry.hpp"
#include "Mesh.hpp"
#include <cmath>

namespace gps {

    static constexpr float PI = 3.14159265358979323846f;

    void ProceduralMesh::draw() const {
        if (VAO == 0 || indexCount == 0) return;
        glBindVertexArray(VAO);
        glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);
        glBindVertexArray(0);
    }

    void ProceduralMesh::destroy() {
        if (VBO) { glDeleteBuffers(1, &VBO); VBO = 0; }
        if (EBO) { glDeleteBuffers(1, &EBO); EBO = 0; }
        if (VAO) { glDeleteVertexArrays(1, &VAO); VAO = 0; }
        indexCount = 0;
    }

    // Upload CPU vertex/index arrays into GPU VAO/VBO/EBO using the same layout as Mesh.cpp (0=Pos, 1=Normal, 2=UV)
    static ProceduralMesh uploadMesh(const std::vector<Vertex>& vertices, const std::vector<GLuint>& indices) {
        ProceduralMesh mesh;
        mesh.indexCount = static_cast<GLsizei>(indices.size());

        glGenVertexArrays(1, &mesh.VAO);
        glGenBuffers(1, &mesh.VBO);
        glGenBuffers(1, &mesh.EBO);

        glBindVertexArray(mesh.VAO);
        glBindBuffer(GL_ARRAY_BUFFER, mesh.VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(GLuint), indices.data(), GL_STATIC_DRAW);

        // Attribute 0: Position (vec3), Attribute 1: Normal (vec3), Attribute 2: TexCoords (vec2)
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid*)offsetof(Vertex, Normal));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (GLvoid*)offsetof(Vertex, TexCoords));

        glBindVertexArray(0);
        return mesh;
    }

    namespace ProceduralGeometry {

        // Unit cube: 24 vertices (4 per face) so each face keeps its own sharp perpendicular normal
        ProceduralMesh createCube() {
            const float h = 0.5f;
            std::vector<Vertex> v = {
                // Front (+Z), Back (-Z), Left (-X), Right (+X), Top (+Y), Bottom (-Y)
                {{-h,-h, h},{ 0, 0, 1},{0,0}}, {{ h,-h, h},{ 0, 0, 1},{1,0}},
                {{ h, h, h},{ 0, 0, 1},{1,1}}, {{-h, h, h},{ 0, 0, 1},{0,1}},
                {{ h,-h,-h},{ 0, 0,-1},{0,0}}, {{-h,-h,-h},{ 0, 0,-1},{1,0}},
                {{-h, h,-h},{ 0, 0,-1},{1,1}}, {{ h, h,-h},{ 0, 0,-1},{0,1}},
                {{-h,-h,-h},{-1, 0, 0},{0,0}}, {{-h,-h, h},{-1, 0, 0},{1,0}},
                {{-h, h, h},{-1, 0, 0},{1,1}}, {{-h, h,-h},{-1, 0, 0},{0,1}},
                {{ h,-h, h},{ 1, 0, 0},{0,0}}, {{ h,-h,-h},{ 1, 0, 0},{1,0}},
                {{ h, h,-h},{ 1, 0, 0},{1,1}}, {{ h, h, h},{ 1, 0, 0},{0,1}},
                {{-h, h, h},{ 0, 1, 0},{0,0}}, {{ h, h, h},{ 0, 1, 0},{1,0}},
                {{ h, h,-h},{ 0, 1, 0},{1,1}}, {{-h, h,-h},{ 0, 1, 0},{0,1}},
                {{-h,-h,-h},{ 0,-1, 0},{0,0}}, {{ h,-h,-h},{ 0,-1, 0},{1,0}},
                {{ h,-h, h},{ 0,-1, 0},{1,1}}, {{-h,-h, h},{ 0,-1, 0},{0,1}}
            };
            // Split each 4-vertex face into 2 CCW triangles
            std::vector<GLuint> idx;
            for (GLuint f = 0; f < 6; ++f) {
                GLuint b = f * 4;
                idx.insert(idx.end(), {b, b + 1, b + 2, b, b + 2, b + 3});
            }
            return uploadMesh(v, idx);
        }

        // Parametric torus (crown band): small tube circle (v, minorRadius) swept around main ring (u, majorRadius)
        ProceduralMesh createTorus(float majorRadius, float minorRadius, int majorSegments, int minorSegments) {
            std::vector<Vertex> vertices;
            std::vector<GLuint> indices;

            for (int i = 0; i <= majorSegments; ++i) {
                float u = static_cast<float>(i) / majorSegments * 2.0f * PI; // angle around main ring
                float cu = std::cos(u), su = std::sin(u);
                for (int j = 0; j <= minorSegments; ++j) {
                    float v = static_cast<float>(j) / minorSegments * 2.0f * PI; // angle around tube cross-section
                    float cv = std::cos(v), sv = std::sin(v);
                    float r = majorRadius + minorRadius * cv; // radial distance from crown center
                    // Position on torus + analytical outward tube normal + [0,1] UVs
                    vertices.push_back({{r * cu, minorRadius * sv, r * su}, glm::normalize(glm::vec3(cv * cu, sv, cv * su)),
                                        {static_cast<float>(i) / majorSegments, static_cast<float>(j) / minorSegments}});
                }
            }
            // Stitch adjacent ring cross-sections into 2 CCW triangles per quad
            int stride = minorSegments + 1;
            for (int i = 0; i < majorSegments; ++i) {
                for (int j = 0; j < minorSegments; ++j) {
                    GLuint a = i * stride + j, b = (i + 1) * stride + j;
                    GLuint c = (i + 1) * stride + (j + 1), d = i * stride + (j + 1);
                    indices.insert(indices.end(), {a, b, c, a, c, d});
                }
            }
            return uploadMesh(vertices, indices);
        }

        // Parametric cone (crown spikes): base circle at y=0 connected to apex at (0, height, 0)
        ProceduralMesh createCone(float radius, float height, int slices) {
            std::vector<Vertex> vertices;
            std::vector<GLuint> indices;
            // Normal slope components perpendicular to the slanted cone wall
            float slopeY = radius / std::sqrt(radius * radius + height * height);
            float slopeR = height / std::sqrt(radius * radius + height * height);

            for (int i = 0; i <= slices; ++i) {
                float theta = static_cast<float>(i) / slices * 2.0f * PI;
                float ct = std::cos(theta), st = std::sin(theta);
                glm::vec3 n = glm::normalize(glm::vec3(ct * slopeR, slopeY, st * slopeR));
                vertices.push_back({{radius * ct, 0.0f, radius * st}, n, {static_cast<float>(i) / slices, 0.0f}}); // base
                vertices.push_back({{0.0f, height, 0.0f}, n, {static_cast<float>(i) / slices, 1.0f}});            // apex
            }
            // Connect each base edge (i*2 -> (i+1)*2) to the apex (i*2 + 1)
            for (int i = 0; i < slices; ++i) {
                indices.insert(indices.end(), {static_cast<GLuint>(i * 2), static_cast<GLuint>((i + 1) * 2), static_cast<GLuint>(i * 2 + 1)});
            }
            return uploadMesh(vertices, indices);
        }

        // Parametric sphere (golden ball & brazier orbs): spherical coordinates (phi=latitude, theta=longitude)
        ProceduralMesh createSphere(float radius, int stacks, int slices) {
            std::vector<Vertex> vertices;
            std::vector<GLuint> indices;

            for (int i = 0; i <= stacks; ++i) {
                float phi = static_cast<float>(i) / stacks * PI; // 0 (top pole) -> PI (bottom pole)
                float sp = std::sin(phi);
                float cp = std::cos(phi);

                for (int j = 0; j <= slices; ++j) {
                    float theta = static_cast<float>(j) / slices * 2.0f * PI; // 0 -> 2*PI around Y
                    float st = std::sin(theta);
                    float ct = std::cos(theta);

                    // Unit normal on origin-centered sphere; position is simply norm * radius
                    glm::vec3 norm(sp * ct, cp, sp * st);
                    glm::vec3 pos = norm * radius;
                    glm::vec2 uv(static_cast<float>(j) / slices, static_cast<float>(i) / stacks);

                    vertices.push_back({pos, norm, uv});
                }
            }

            // Stitch latitude/longitude grid quads into 2 CCW triangles each
            int stride = slices + 1;
            for (int i = 0; i < stacks; ++i) {
                for (int j = 0; j < slices; ++j) {
                    GLuint a = i * stride + j;
                    GLuint b = (i + 1) * stride + j;
                    GLuint c = (i + 1) * stride + (j + 1);
                    GLuint d = i * stride + (j + 1);
                    indices.insert(indices.end(), {a, b, c, a, c, d});
                }
            }

            return uploadMesh(vertices, indices);
        }

        // Fullscreen NDC quad (-1..+1) used for the M-key shadow depth-map debug view
        ProceduralMesh createScreenQuad() {
            std::vector<Vertex> v = {
                {{-1.0f, -1.0f, 0.0f}, {0, 0, 1}, {0, 0}},
                {{ 1.0f, -1.0f, 0.0f}, {0, 0, 1}, {1, 0}},
                {{ 1.0f,  1.0f, 0.0f}, {0, 0, 1}, {1, 1}},
                {{-1.0f,  1.0f, 0.0f}, {0, 0, 1}, {0, 1}}
            };
            std::vector<GLuint> idx = {0, 1, 2, 0, 2, 3};
            return uploadMesh(v, idx);
        }
    }
}
