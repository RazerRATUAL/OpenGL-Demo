#ifndef ProceduralGeometry_hpp
#define ProceduralGeometry_hpp

#if defined (__APPLE__)
    #define GL_SILENCE_DEPRECATION
    #include <OpenGL/gl3.h>
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <glm/glm.hpp>
#include <vector>

namespace gps {

    struct ProceduralMesh {
        GLuint VAO = 0;
        GLuint VBO = 0;
        GLuint EBO = 0;
        GLsizei indexCount = 0;

        void draw() const;
        void destroy();
    };

    namespace ProceduralGeometry {
        ProceduralMesh createCube();
        ProceduralMesh createTorus(float majorRadius, float minorRadius, int majorSegments = 32, int minorSegments = 14);
        ProceduralMesh createCone(float radius, float height, int slices = 12);
        ProceduralMesh createSphere(float radius, int stacks = 18, int slices = 28);
        ProceduralMesh createScreenQuad();
    }
}

#endif /* ProceduralGeometry_hpp */
