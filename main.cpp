#if defined (__APPLE__)
    #define GLFW_INCLUDE_GLCOREARB
    #define GL_SILENCE_DEPRECATION
#else
    #define GLEW_STATIC
    #include <GL/glew.h>
#endif

#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "Window.h"
#include "Shader.hpp"
#include "Camera.hpp"
#include "Model3D.hpp"
#include "SkyBox.hpp"
#include "ProceduralGeometry.hpp"
#include "ControlsOverlay.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <vector>

// Window
gps::Window myWindow;

// Shadow map constants
const unsigned int SHADOW_WIDTH = 2048;
const unsigned int SHADOW_HEIGHT = 2048;
GLuint shadowMapFBO = 0;
GLuint depthMapTexture = 0;

// Matrices
glm::mat4 view;
glm::mat4 projection;

// Camera
gps::Camera myCamera(
    glm::vec3(-8.5f, 2.2f, -0.35f),
    glm::vec3(0.0f, 1.8f, -0.35f),
    glm::vec3(0.0f, 1.0f, 0.0f));
float cameraSpeed = 5.0f;

// Input state
bool pressedKeys[1024] = {false};
bool mouseLocked = true;
bool firstMouse = true;
double lastMouseX = 640.0;
double lastMouseY = 360.0;
float mouseSensitivity = 0.12f;

// Timing
float deltaTime = 0.0f;
float lastFrameTime = 0.0f;
float totalTime = 0.0f;

// Scene toggles & modes
enum RenderMode { MODE_SOLID = 0, MODE_WIREFRAME = 1, MODE_POINT = 2 };
RenderMode renderMode = MODE_SOLID;
bool flatShading = false;

bool dirLightEnabled = true;
bool pointLightsEnabled = true;
bool spotLightEnabled = false;
bool nightMode = false;

bool fogEnabled = false;
bool rainEnabled = false;
bool animationEnabled = true;
bool cameraTourEnabled = false;
bool collisionEnabled = true;
bool showDepthMap = false;
bool showControlsOverlay = true;

// Light parameters
glm::vec3 baseLightDir = glm::normalize(glm::vec3(0.55f, 0.85f, 0.45f));
float lightAngle = 0.0f;

// 4 corner hanging braziers in Sponza
const glm::vec3 pointLightWorldPositions[4] = {
    glm::vec3(-6.19f, 1.45f, -2.20f),
    glm::vec3(-6.19f, 1.45f,  1.44f),
    glm::vec3( 4.88f, 1.45f, -2.20f),
    glm::vec3( 4.88f, 1.45f,  1.44f)
};

// Interactive centerpiece transform (translate, rotate, scale)
glm::vec3 centerpiecePos(-0.65f, 0.0f, -0.35f);
float centerpieceYaw = 0.0f;
float centerpieceScale = 1.0f;
float animClock = 0.0f;
float tourAngle = 0.0f;

// AABB collision structures
struct AABB {
    glm::vec3 min;
    glm::vec3 max;
};
std::vector<AABB> staticColliders;

// Models & simple procedural geometry
gps::Model3D sponza;
gps::Model3D lebronModel;
gps::SkyBox mySkyBox;
gps::ProceduralMesh cubeMesh;
gps::ProceduralMesh crownRingMesh;
gps::ProceduralMesh crownSpikeMesh;
gps::ProceduralMesh sphereMesh;
gps::ProceduralMesh screenQuadMesh;
gps::ControlsOverlay controlsOverlay;

// Simple GL_LINES rain
const int RAIN_COUNT = 1000;
std::vector<glm::vec3> rainDrops;
std::vector<glm::vec3> rainLines;
GLuint rainVAO = 0, rainVBO = 0;

// Shaders
gps::Shader mainShader;
gps::Shader depthMapShader;
gps::Shader reflectShader;
gps::Shader skyboxShader;
gps::Shader lightCubeShader;
gps::Shader screenQuadShader;

GLenum glCheckError_(const char* file, int line) {
    GLenum errorCode;
    while ((errorCode = glGetError()) != GL_NO_ERROR) {
        std::string error;
        switch (errorCode) {
            case GL_INVALID_ENUM:                  error = "INVALID_ENUM"; break;
            case GL_INVALID_VALUE:                 error = "INVALID_VALUE"; break;
            case GL_INVALID_OPERATION:             error = "INVALID_OPERATION"; break;
            case GL_OUT_OF_MEMORY:                 error = "OUT_OF_MEMORY"; break;
            case GL_INVALID_FRAMEBUFFER_OPERATION: error = "INVALID_FRAMEBUFFER_OPERATION"; break;
        }
        std::cout << error << " | " << file << " (" << line << ")" << std::endl;
    }
    return errorCode;
}
#define glCheckError() glCheckError_(__FILE__, __LINE__)

static bool pointIntersectsAABB(const glm::vec3& p, float radius, const AABB& box) {
    glm::vec3 closest = glm::clamp(p, box.min, box.max);
    glm::vec3 diff = p - closest;
    return glm::dot(diff, diff) < (radius * radius);
}

static bool collidesWithScene(const glm::vec3& pos) {
    const float camRadius = 0.42f;

    // Courtyard outer walls & floor/ceiling bounds
    if (pos.x < -13.0f || pos.x > 11.6f ||
        pos.z < -5.3f  || pos.z > 4.6f  ||
        pos.y < 0.7f   || pos.y > 11.5f) {
        return true;
    }

    // Dynamic centerpiece pedestal collider
    float halfW = 0.65f * centerpieceScale;
    AABB pedestalBox{
        centerpiecePos + glm::vec3(-halfW, 0.0f, -halfW),
        centerpiecePos + glm::vec3( halfW, 2.2f * centerpieceScale, halfW)
    };
    if (pointIntersectsAABB(pos, camRadius, pedestalBox)) {
        return true;
    }

    // Static courtyard pillar colliders
    for (const auto& box : staticColliders) {
        if (pointIntersectsAABB(pos, camRadius, box)) {
            return true;
        }
    }
    return false;
}

static void initColliders() {
    staticColliders.clear();
    const float pillarXs[] = {-9.5f, -6.2f, -3.0f, 0.2f, 3.4f, 6.6f, 8.6f};
    const float pillarZs[] = {-2.35f, 1.65f};
    for (float x : pillarXs) {
        for (float z : pillarZs) {
            staticColliders.push_back({
                glm::vec3(x - 0.38f, 0.0f, z - 0.38f),
                glm::vec3(x + 0.38f, 4.1f, z + 0.38f)
            });
        }
    }
}

void updateProjectionMatrix() {
    WindowDimensions dim = myWindow.getWindowDimensions();
    if (dim.height <= 0) dim.height = 1;
    projection = glm::perspective(
        glm::radians(45.0f),
        static_cast<float>(dim.width) / static_cast<float>(dim.height),
        0.1f,
        150.0f);
}

void windowResizeCallback(GLFWwindow* window, int width, int height) {
    int fbW, fbH;
    glfwGetFramebufferSize(window, &fbW, &fbH);
    myWindow.setWindowDimensions({fbW, fbH});
    glViewport(0, 0, fbW, fbH);
    updateProjectionMatrix();
}

void applyPolygonMode() {
    switch (renderMode) {
        case MODE_SOLID:
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
            break;
        case MODE_WIREFRAME:
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            break;
        case MODE_POINT:
            glPolygonMode(GL_FRONT_AND_BACK, GL_POINT);
            glPointSize(3.0f);
            break;
    }
}

void keyboardCallback(GLFWwindow* window, int key, int scancode, int action, int mode) {
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS) {
        glfwSetWindowShouldClose(window, GL_TRUE);
    }

    if (action == GLFW_PRESS) {
        switch (key) {
            case GLFW_KEY_TAB:
                mouseLocked = !mouseLocked;
                glfwSetInputMode(window, GLFW_CURSOR, mouseLocked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
                firstMouse = true;
                break;
            case GLFW_KEY_1: renderMode = MODE_SOLID;     applyPolygonMode(); break;
            case GLFW_KEY_2: renderMode = MODE_WIREFRAME; applyPolygonMode(); break;
            case GLFW_KEY_3: renderMode = MODE_POINT;     applyPolygonMode(); break;
            case GLFW_KEY_4: flatShading = !flatShading; break;
            case GLFW_KEY_5: dirLightEnabled = !dirLightEnabled; break;
            case GLFW_KEY_6: pointLightsEnabled = !pointLightsEnabled; break;
            case GLFW_KEY_7: spotLightEnabled = !spotLightEnabled; break;
            case GLFW_KEY_N: nightMode = !nightMode; break;
            case GLFW_KEY_F: fogEnabled = !fogEnabled; break;
            case GLFW_KEY_R: rainEnabled = !rainEnabled; break;
            case GLFW_KEY_P: animationEnabled = !animationEnabled; break;
            case GLFW_KEY_T: cameraTourEnabled = !cameraTourEnabled; break;
            case GLFW_KEY_C: collisionEnabled = !collisionEnabled; break;
            case GLFW_KEY_M: showDepthMap = !showDepthMap; break;
            case GLFW_KEY_H: showControlsOverlay = !showControlsOverlay; break;
            default: break;
        }
    }

    if (key >= 0 && key < 1024) {
        if (action == GLFW_PRESS) pressedKeys[key] = true;
        else if (action == GLFW_RELEASE) pressedKeys[key] = false;
    }
}

void mouseCallback(GLFWwindow* window, double xpos, double ypos) {
    if (!mouseLocked || cameraTourEnabled) return;

    if (firstMouse) {
        lastMouseX = xpos;
        lastMouseY = ypos;
        firstMouse = false;
        return;
    }

    float xOffset = static_cast<float>(xpos - lastMouseX) * mouseSensitivity;
    float yOffset = static_cast<float>(lastMouseY - ypos) * mouseSensitivity;
    lastMouseX = xpos;
    lastMouseY = ypos;

    myCamera.rotate(yOffset, xOffset);
}

void tryMoveCamera(const glm::vec3& offset) {
    if (!collisionEnabled) {
        myCamera.setPosition(myCamera.getPosition() + offset);
        return;
    }

    // Axis-by-axis resolution so the camera slides smoothly along walls and pillars
    glm::vec3 pos = myCamera.getPosition();

    glm::vec3 tryX(pos.x + offset.x, pos.y, pos.z);
    if (!collidesWithScene(tryX)) pos.x = tryX.x;

    glm::vec3 tryY(pos.x, pos.y + offset.y, pos.z);
    if (!collidesWithScene(tryY)) pos.y = tryY.y;

    glm::vec3 tryZ(pos.x, pos.y, pos.z + offset.z);
    if (!collidesWithScene(tryZ)) pos.z = tryZ.z;

    myCamera.setPosition(pos);
}

void initRain() {
    std::srand(42);
    rainDrops.resize(RAIN_COUNT);
    rainLines.resize(RAIN_COUNT * 2);
    for (int i = 0; i < RAIN_COUNT; ++i) {
        float x = -11.0f + (std::rand() / float(RAND_MAX)) * 21.0f;
        float y =  0.2f  + (std::rand() / float(RAND_MAX)) * 14.5f;
        float z = -3.8f  + (std::rand() / float(RAND_MAX)) * 7.0f;
        rainDrops[i] = glm::vec3(x, y, z);
    }
    glGenVertexArrays(1, &rainVAO);
    glGenBuffers(1, &rainVBO);
    glBindVertexArray(rainVAO);
    glBindBuffer(GL_ARRAY_BUFFER, rainVBO);
    glBufferData(GL_ARRAY_BUFFER, rainLines.size() * sizeof(glm::vec3), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (GLvoid*)0);
    glBindVertexArray(0);
}

void updateRain(float dt) {
    for (int i = 0; i < RAIN_COUNT; ++i) {
        rainDrops[i].y -= 12.0f * dt;
        if (rainDrops[i].y < 0.05f) {
            rainDrops[i].x = -11.0f + (std::rand() / float(RAND_MAX)) * 21.0f;
            rainDrops[i].y = 13.5f + (std::rand() / float(RAND_MAX)) * 2.0f;
        }
        rainLines[2 * i]     = rainDrops[i];
        rainLines[2 * i + 1] = rainDrops[i] + glm::vec3(0.0f, 0.30f, 0.0f);
    }
    glBindBuffer(GL_ARRAY_BUFFER, rainVBO);
    glBufferSubData(GL_ARRAY_BUFFER, 0, rainLines.size() * sizeof(glm::vec3), rainLines.data());
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void processMovement() {
    float step = cameraSpeed * deltaTime;

    if (cameraTourEnabled) {
        // Simple elliptical camera orbit around the courtyard centerpiece
        tourAngle += deltaTime * 0.45f;
        glm::vec3 camPos(
            centerpiecePos.x + std::cos(tourAngle) * 7.5f,
            2.6f + std::sin(tourAngle * 2.0f) * 1.2f,
            centerpiecePos.z + std::sin(tourAngle) * 3.0f
        );
        myCamera.setPose(camPos, centerpiecePos + glm::vec3(0.0f, 1.7f, 0.0f));
    } else {
        glm::vec3 totalOffset(0.0f);
        if (pressedKeys[GLFW_KEY_W]) totalOffset += myCamera.computeMoveOffset(gps::MOVE_FORWARD, step);
        if (pressedKeys[GLFW_KEY_S]) totalOffset += myCamera.computeMoveOffset(gps::MOVE_BACKWARD, step);
        if (pressedKeys[GLFW_KEY_A]) totalOffset += myCamera.computeMoveOffset(gps::MOVE_LEFT, step);
        if (pressedKeys[GLFW_KEY_D]) totalOffset += myCamera.computeMoveOffset(gps::MOVE_RIGHT, step);
        if (pressedKeys[GLFW_KEY_SPACE])      totalOffset += myCamera.computeMoveOffset(gps::MOVE_UP, step);
        if (pressedKeys[GLFW_KEY_LEFT_SHIFT]) totalOffset += myCamera.computeMoveOffset(gps::MOVE_DOWN, step);

        if (glm::dot(totalOffset, totalOffset) > 0.0f) {
            tryMoveCamera(totalOffset);
        }

        float rotStep = 65.0f * deltaTime;
        if (pressedKeys[GLFW_KEY_LEFT])  myCamera.rotate(0.0f, -rotStep);
        if (pressedKeys[GLFW_KEY_RIGHT]) myCamera.rotate(0.0f,  rotStep);
        if (pressedKeys[GLFW_KEY_UP])    myCamera.rotate( rotStep, 0.0f);
        if (pressedKeys[GLFW_KEY_DOWN])  myCamera.rotate(-rotStep, 0.0f);
    }

    // Centerpiece manipulation: rotation (Q/E), translation (I/K/U/O), scale (Z/X)
    float objSpeed = 2.5f * deltaTime;
    if (pressedKeys[GLFW_KEY_Q]) centerpieceYaw -= 75.0f * deltaTime;
    if (pressedKeys[GLFW_KEY_E]) centerpieceYaw += 75.0f * deltaTime;
    if (pressedKeys[GLFW_KEY_I]) centerpiecePos.x += objSpeed;
    if (pressedKeys[GLFW_KEY_K]) centerpiecePos.x -= objSpeed;
    if (pressedKeys[GLFW_KEY_U]) centerpiecePos.z -= objSpeed;
    if (pressedKeys[GLFW_KEY_O]) centerpiecePos.z += objSpeed;
    centerpiecePos.x = glm::clamp(centerpiecePos.x, -5.0f, 3.8f);
    centerpiecePos.z = glm::clamp(centerpiecePos.z, -1.6f, 0.9f);

    if (pressedKeys[GLFW_KEY_Z]) centerpieceScale = glm::max(0.45f, centerpieceScale - 0.8f * deltaTime);
    if (pressedKeys[GLFW_KEY_X]) centerpieceScale = glm::min(1.8f,  centerpieceScale + 0.8f * deltaTime);

    // Directional sun/moon rotation
    if (pressedKeys[GLFW_KEY_J]) lightAngle -= 40.0f * deltaTime;
    if (pressedKeys[GLFW_KEY_L]) lightAngle += 40.0f * deltaTime;

    if (animationEnabled) {
        animClock += deltaTime;
    }

    if (rainEnabled) {
        updateRain(deltaTime);
    }
}

void initOpenGLWindow() {
    myWindow.Create(1280, 720, "Sponza Atrium - OpenGL Project");
}

void setWindowCallbacks() {
    glfwSetWindowSizeCallback(myWindow.getWindow(), windowResizeCallback);
    glfwSetKeyCallback(myWindow.getWindow(), keyboardCallback);
    glfwSetCursorPosCallback(myWindow.getWindow(), mouseCallback);
    glfwSetInputMode(myWindow.getWindow(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);
}

void initOpenGLState() {
    glClearColor(0.55f, 0.62f, 0.72f, 1.0f);
    glViewport(0, 0, myWindow.getWindowDimensions().width, myWindow.getWindowDimensions().height);

    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

void initModels() {
    sponza.LoadModel("models/sponza/sponza.obj");
    lebronModel.LoadModel("models/LeBron James/lebron.obj");

    cubeMesh = gps::ProceduralGeometry::createCube();
    crownRingMesh = gps::ProceduralGeometry::createTorus(0.24f, 0.032f, 32, 14);
    crownSpikeMesh = gps::ProceduralGeometry::createCone(0.055f, 0.17f, 12);
    sphereMesh = gps::ProceduralGeometry::createSphere(0.14f, 18, 28);
    screenQuadMesh = gps::ProceduralGeometry::createScreenQuad();

    initRain();
    initColliders();
    controlsOverlay.init();
}

void initSkybox() {
    std::vector<const GLchar*> faces = {
        "skybox/right.tga",
        "skybox/left.tga",
        "skybox/top.tga",
        "skybox/bottom.tga",
        "skybox/back.tga",
        "skybox/front.tga"
    };
    mySkyBox.Load(faces);
}

void initShaders() {
    mainShader.loadShader("shaders/basic.vert", "shaders/basic.frag");
    depthMapShader.loadShader("shaders/depthMap.vert", "shaders/depthMap.frag");
    reflectShader.loadShader("shaders/reflectShader.vert", "shaders/reflectShader.frag");
    skyboxShader.loadShader("shaders/skyboxShader.vert", "shaders/skyboxShader.frag");
    lightCubeShader.loadShader("shaders/lightCube.vert", "shaders/lightCube.frag");
    screenQuadShader.loadShader("shaders/screenQuad.vert", "shaders/screenQuad.frag");
}

void initFBO() {
    glGenFramebuffers(1, &shadowMapFBO);
    glGenTextures(1, &depthMapTexture);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0,
                 GL_DEPTH_COMPONENT, GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    const GLfloat borderColor[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthMapTexture, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::cerr << "ERROR: Shadow map framebuffer incomplete!" << std::endl;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

glm::vec3 getCurrentLightDirWorld() {
    glm::mat4 rot = glm::rotate(glm::mat4(1.0f), glm::radians(lightAngle), glm::vec3(0.0f, 1.0f, 0.0f));
    return glm::normalize(glm::mat3(rot) * baseLightDir);
}

glm::mat4 computeLightSpaceTrMatrix() {
    glm::vec3 dir = getCurrentLightDirWorld();
    glm::vec3 center(-0.65f, 2.0f, -0.35f);
    glm::mat4 lightView = glm::lookAt(center + dir * 22.0f, center, glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 lightProj = glm::ortho(-18.0f, 18.0f, -14.0f, 14.0f, 1.0f, 50.0f);
    return lightProj * lightView;
}

// Hierarchical transforms for the courtyard centerpiece
struct CenterpieceMatrices {
    glm::mat4 pedestal;
    glm::mat4 lebron;
    glm::mat4 crownRing;
    glm::mat4 crownSpikes[6];
    glm::mat4 orbitingBall;
};

CenterpieceMatrices computeCenterpieceMatrices() {
    CenterpieceMatrices m;

    glm::mat4 root = glm::translate(glm::mat4(1.0f), centerpiecePos);
    root = glm::rotate(root, glm::radians(centerpieceYaw), glm::vec3(0.0f, 1.0f, 0.0f));
    root = glm::scale(root, glm::vec3(centerpieceScale));

    // Pedestal base (top at Y = 0.90)
    m.pedestal = glm::translate(root, glm::vec3(0.0f, 0.45f, 0.0f));
    m.pedestal = glm::scale(m.pedestal, glm::vec3(1.2f, 0.9f, 1.2f));

    // Rotating LeBron James statue standing on the pedestal
    const float lebronScale = 0.82f;
    m.lebron = glm::translate(root, glm::vec3(0.0f, 0.90f + 0.15f * lebronScale, 0.0f));
    m.lebron = glm::rotate(m.lebron, animClock * 0.6f, glm::vec3(0.0f, 1.0f, 0.0f));
    m.lebron = glm::scale(m.lebron, glm::vec3(lebronScale));

    // Floating spinning golden King's Crown above LeBron's head (parent -> 6 spike children)
    float crownBob = std::sin(animClock * 2.2f) * 0.05f;
    m.crownRing = glm::translate(root, glm::vec3(0.0f, 2.75f + crownBob, 0.0f));
    m.crownRing = glm::rotate(m.crownRing, -animClock * 1.1f, glm::vec3(0.0f, 1.0f, 0.0f));
    for (int i = 0; i < 6; ++i) {
        glm::mat4 spike = glm::rotate(m.crownRing, glm::radians(i * 60.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        spike = glm::translate(spike, glm::vec3(0.24f, 0.02f, 0.0f));
        m.crownSpikes[i] = spike;
    }

    // Hierarchical orbiting reflective golden ball (parent orbit -> child bounce + spin)
    float bounceY = 1.75f + std::sin(animClock * 2.5f) * 0.25f;
    m.orbitingBall = glm::rotate(root, animClock * 1.4f, glm::vec3(0.0f, 1.0f, 0.0f));
    m.orbitingBall = glm::translate(m.orbitingBall, glm::vec3(0.95f, bounceY, 0.0f));
    m.orbitingBall = glm::rotate(m.orbitingBall, animClock * 3.5f, glm::vec3(1.0f, 0.0f, 0.0f));

    return m;
}

void setMainModelUniforms(const glm::mat4& modelMat) {
    glUniformMatrix4fv(glGetUniformLocation(mainShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelMat));
    glm::mat3 normMat = glm::mat3(glm::inverseTranspose(view * modelMat));
    glUniformMatrix3fv(glGetUniformLocation(mainShader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(normMat));
}

void drawReflectiveObject(const glm::mat4& modelMat, const glm::vec3& tint, float reflFactor,
                          const glm::vec3& lightDirEye, const glm::vec3& lightColor,
                          const glm::vec3& fogColor, const glm::mat4& lightSpaceTr,
                          const std::function<void()>& drawFn) {
    reflectShader.useShaderProgram();
    glm::mat3 normMat = glm::mat3(glm::inverseTranspose(view * modelMat));

    glUniformMatrix4fv(glGetUniformLocation(reflectShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelMat));
    glUniformMatrix4fv(glGetUniformLocation(reflectShader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(reflectShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniformMatrix3fv(glGetUniformLocation(reflectShader.shaderProgram, "normalMatrix"), 1, GL_FALSE, glm::value_ptr(normMat));
    glUniformMatrix4fv(glGetUniformLocation(reflectShader.shaderProgram, "lightSpaceTrMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceTr));

    glUniform3fv(glGetUniformLocation(reflectShader.shaderProgram, "lightDir"), 1, glm::value_ptr(lightDirEye));
    glUniform3fv(glGetUniformLocation(reflectShader.shaderProgram, "lightColor"), 1, glm::value_ptr(lightColor));
    glUniform3fv(glGetUniformLocation(reflectShader.shaderProgram, "cameraPos"), 1, glm::value_ptr(myCamera.getPosition()));
    glUniform3fv(glGetUniformLocation(reflectShader.shaderProgram, "baseTint"), 1, glm::value_ptr(tint));
    glUniform1f(glGetUniformLocation(reflectShader.shaderProgram, "reflectionFactor"), reflFactor);
    glUniform1i(glGetUniformLocation(reflectShader.shaderProgram, "fogEnabled"), fogEnabled ? 1 : 0);
    glUniform3fv(glGetUniformLocation(reflectShader.shaderProgram, "fogColor"), 1, glm::value_ptr(fogColor));
    glUniform1i(glGetUniformLocation(reflectShader.shaderProgram, "flatShading"), flatShading ? 1 : 0);

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    glUniform1i(glGetUniformLocation(reflectShader.shaderProgram, "shadowMap"), 3);

    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_CUBE_MAP, mySkyBox.GetTextureId());
    glUniform1i(glGetUniformLocation(reflectShader.shaderProgram, "skybox"), 4);

    drawFn();
}

void drawEmissive(const glm::mat4& modelMat, const glm::vec3& color, float alpha = 1.0f) {
    lightCubeShader.useShaderProgram();
    glUniformMatrix4fv(glGetUniformLocation(lightCubeShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(modelMat));
    glUniformMatrix4fv(glGetUniformLocation(lightCubeShader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(lightCubeShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniform3fv(glGetUniformLocation(lightCubeShader.shaderProgram, "emissiveColor"), 1, glm::value_ptr(color));
    glUniform1f(glGetUniformLocation(lightCubeShader.shaderProgram, "emissiveAlpha"), alpha);
}

void renderScene() {
    glm::mat4 lightSpaceTr = computeLightSpaceTrMatrix();
    glm::mat4 sponzaModel = glm::scale(glm::mat4(1.0f), glm::vec3(0.01f));
    CenterpieceMatrices cp = computeCenterpieceMatrices();

    // ==================== PASS 1: SHADOW DEPTH MAP ====================
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    depthMapShader.useShaderProgram();
    glUniformMatrix4fv(glGetUniformLocation(depthMapShader.shaderProgram, "lightSpaceTrMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceTr));

    glViewport(0, 0, SHADOW_WIDTH, SHADOW_HEIGHT);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowMapFBO);
    glClear(GL_DEPTH_BUFFER_BIT);

    glUniformMatrix4fv(glGetUniformLocation(depthMapShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(sponzaModel));
    sponza.Draw(depthMapShader);

    glUniform1i(glGetUniformLocation(depthMapShader.shaderProgram, "hasAlphaMask"), 0);

    glUniformMatrix4fv(glGetUniformLocation(depthMapShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(cp.pedestal));
    cubeMesh.draw();
    glUniformMatrix4fv(glGetUniformLocation(depthMapShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(cp.lebron));
    lebronModel.Draw(depthMapShader);
    glUniformMatrix4fv(glGetUniformLocation(depthMapShader.shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(cp.orbitingBall));
    sphereMesh.draw();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // ==================== PASS 2: FINAL SCENE ====================
    WindowDimensions dim = myWindow.getWindowDimensions();
    glViewport(0, 0, dim.width, dim.height);

    glm::vec3 fogColor = nightMode ? glm::vec3(0.06f, 0.08f, 0.14f) : glm::vec3(0.55f, 0.62f, 0.72f);
    glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    if (showDepthMap) {
        screenQuadShader.useShaderProgram();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, depthMapTexture);
        glUniform1i(glGetUniformLocation(screenQuadShader.shaderProgram, "depthMap"), 0);
        glDisable(GL_DEPTH_TEST);
        screenQuadMesh.draw();
        glEnable(GL_DEPTH_TEST);
        return;
    }

    applyPolygonMode();

    view = myCamera.getViewMatrix();
    glm::vec3 lightDirWorld = getCurrentLightDirWorld();
    glm::vec3 lightDirEye = glm::normalize(glm::mat3(view) * lightDirWorld);
    glm::vec3 dirLightColor = nightMode ? glm::vec3(0.28f, 0.36f, 0.58f) : glm::vec3(1.0f, 0.96f, 0.88f);

    // Configure main shader uniforms
    mainShader.useShaderProgram();
    glUniformMatrix4fv(glGetUniformLocation(mainShader.shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
    glUniformMatrix4fv(glGetUniformLocation(mainShader.shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));
    glUniformMatrix4fv(glGetUniformLocation(mainShader.shaderProgram, "lightSpaceTrMatrix"), 1, GL_FALSE, glm::value_ptr(lightSpaceTr));

    glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "dirLightEnabled"), dirLightEnabled ? 1 : 0);
    glUniform3fv(glGetUniformLocation(mainShader.shaderProgram, "lightDir"), 1, glm::value_ptr(lightDirEye));
    glUniform3fv(glGetUniformLocation(mainShader.shaderProgram, "lightColor"), 1, glm::value_ptr(dirLightColor));

    // 4 local point lights in Sponza's corner braziers
    glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "pointLightsEnabled"), pointLightsEnabled ? 1 : 0);
    glm::vec3 pointPosEye[4];
    glm::vec3 pointCol[4];
    for (int i = 0; i < 4; ++i) {
        pointPosEye[i] = glm::vec3(view * glm::vec4(pointLightWorldPositions[i], 1.0f));
        float flicker = 0.90f + 0.10f * std::sin(totalTime * (6.0f + i * 1.5f) + i * 2.0f);
        float boost = nightMode ? 1.8f : 1.1f;
        pointCol[i] = glm::vec3(1.0f, 0.55f, 0.20f) * (boost * flicker);
    }
    glUniform3fv(glGetUniformLocation(mainShader.shaderProgram, "pointLightPositions"), 4, glm::value_ptr(pointPosEye[0]));
    glUniform3fv(glGetUniformLocation(mainShader.shaderProgram, "pointLightColors"), 4, glm::value_ptr(pointCol[0]));

    // Camera spotlight (flashlight)
    glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "spotLightEnabled"), spotLightEnabled ? 1 : 0);
    glm::vec3 spotPosEye(0.0f, 0.0f, 0.0f);
    glm::vec3 spotDirEye(0.0f, 0.0f, -1.0f);
    glm::vec3 spotColor(1.6f, 1.5f, 1.3f);
    glUniform3fv(glGetUniformLocation(mainShader.shaderProgram, "spotLightPos"), 1, glm::value_ptr(spotPosEye));
    glUniform3fv(glGetUniformLocation(mainShader.shaderProgram, "spotLightDir"), 1, glm::value_ptr(spotDirEye));
    glUniform3fv(glGetUniformLocation(mainShader.shaderProgram, "spotLightColor"), 1, glm::value_ptr(spotColor));

    glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "fogEnabled"), fogEnabled ? 1 : 0);
    glUniform3fv(glGetUniformLocation(mainShader.shaderProgram, "fogColor"), 1, glm::value_ptr(fogColor));
    glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "flatShading"), flatShading ? 1 : 0);

    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, depthMapTexture);
    glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "shadowMap"), 3);

    // 1. Draw Sponza Atrium
    setMainModelUniforms(sponzaModel);
    glUniform3f(glGetUniformLocation(mainShader.shaderProgram, "objectColor"), 1.0f, 1.0f, 1.0f);
    glUniform1f(glGetUniformLocation(mainShader.shaderProgram, "objectAlpha"), 1.0f);
    sponza.Draw(mainShader);

    // 2. Draw Pedestal Base & Textured LeBron James Statue
    glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "hasDiffuseMap"), 0);
    glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "hasSpecularMap"), 0);
    glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "hasAlphaMask"), 0);
    glUniform1i(glGetUniformLocation(mainShader.shaderProgram, "windAffected"), 0);
    glUniform1f(glGetUniformLocation(mainShader.shaderProgram, "objectAlpha"), 1.0f);

    setMainModelUniforms(cp.pedestal);
    glUniform3f(glGetUniformLocation(mainShader.shaderProgram, "objectColor"), 0.24f, 0.16f, 0.36f);
    cubeMesh.draw();

    setMainModelUniforms(cp.lebron);
    glUniform3f(glGetUniformLocation(mainShader.shaderProgram, "objectColor"), 1.0f, 1.0f, 1.0f);
    lebronModel.Draw(mainShader);

    // 3. Draw Reflective Golden Crown & Orbiting Golden Ball (skybox cubemap reflections)
    drawReflectiveObject(cp.crownRing, glm::vec3(1.0f, 0.82f, 0.22f), 0.72f,
                         lightDirEye, dirLightColor, fogColor, lightSpaceTr,
                         []() { crownRingMesh.draw(); });
    for (int i = 0; i < 6; ++i) {
        drawReflectiveObject(cp.crownSpikes[i], glm::vec3(1.0f, 0.82f, 0.22f), 0.72f,
                             lightDirEye, dirLightColor, fogColor, lightSpaceTr,
                             []() { crownSpikeMesh.draw(); });
    }

    drawReflectiveObject(cp.orbitingBall, glm::vec3(1.0f, 0.78f, 0.22f), 0.72f,
                         lightDirEye, dirLightColor, fogColor, lightSpaceTr,
                         []() { sphereMesh.draw(); });

    // 4. Draw Glowing Light Orbs inside the 4 Corner Braziers
    if (pointLightsEnabled) {
        for (int i = 0; i < 4; ++i) {
            glm::vec3 orbPos(pointLightWorldPositions[i].x, 1.32f, pointLightWorldPositions[i].z);
            float pulse = 0.90f + 0.10f * std::sin(totalTime * 7.0f + i * 2.0f);
            glm::mat4 m = glm::translate(glm::mat4(1.0f), orbPos);
            m = glm::scale(m, glm::vec3(1.1f * pulse));
            drawEmissive(m, glm::vec3(1.0f, 0.62f, 0.18f), 1.0f);
            sphereMesh.draw();
        }
    }

    // 5. Draw Skybox (when fog is off)
    if (!fogEnabled) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        skyboxShader.useShaderProgram();
        glm::vec3 skyTint = nightMode ? glm::vec3(0.16f, 0.20f, 0.34f) : glm::vec3(1.0f, 1.0f, 1.0f);
        glUniform3fv(glGetUniformLocation(skyboxShader.shaderProgram, "skyTint"), 1, glm::value_ptr(skyTint));
        mySkyBox.Draw(skyboxShader, view, projection);
        applyPolygonMode();
    }

    // 6. Draw Simple GL_LINES Rain (reuses lightCubeShader)
    if (rainEnabled) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        drawEmissive(glm::mat4(1.0f), glm::vec3(0.75f, 0.85f, 0.98f), 0.55f);
        glBindVertexArray(rainVAO);
        glDrawArrays(GL_LINES, 0, RAIN_COUNT * 2);
        glBindVertexArray(0);
        applyPolygonMode();
    }

    // 7. Draw On-Screen Controls HUD (toggle with H)
    if (showControlsOverlay) {
        auto st = [](bool on) { return std::string(on ? "[ON]" : "[OFF]"); };
        std::vector<std::string> hud = {
            "CONTROLS (H: HIDE HUD)",
            "WASD/SPACE/SHIFT: MOVE   TAB: MOUSE",
            "I/K/U/O: MOVE OBJ   Q/E: ROT   Z/X: SCALE",
            "1/2/3: SOLID/WIRE/PTS   4: FLAT " + st(flatShading),
            "5: SUN " + st(dirLightEnabled) + "  6: FIRE " + st(pointLightsEnabled) + "  7: SPOT " + st(spotLightEnabled),
            "J/L: ROT SUN   N: NIGHT " + st(nightMode),
            "T: TOUR " + st(cameraTourEnabled) + "   P: ANIM " + st(animationEnabled) + "   C: COLL " + st(collisionEnabled),
            "F: FOG " + st(fogEnabled) + "   R: RAIN " + st(rainEnabled),
            "M: SHADOW MAP   ESC: EXIT"
        };
        controlsOverlay.draw(dim.width, dim.height, hud);
        applyPolygonMode();
    }
}

void printControls() {
    std::cout << "in app" << std::endl;
}

void cleanup() {
    glDeleteTextures(1, &depthMapTexture);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &shadowMapFBO);

    cubeMesh.destroy();
    crownRingMesh.destroy();
    crownSpikeMesh.destroy();
    sphereMesh.destroy();
    screenQuadMesh.destroy();
    glDeleteBuffers(1, &rainVBO);
    glDeleteVertexArrays(1, &rainVAO);
    controlsOverlay.cleanup();

    myWindow.Delete();
}

int main(int argc, const char* argv[]) {
    try {
        initOpenGLWindow();
    } catch (const std::exception& e) {
        std::cerr << e.what() << std::endl;
        return EXIT_FAILURE;
    }

    initOpenGLState();
    initModels();
    initSkybox();
    initShaders();
    updateProjectionMatrix();
    initFBO();
    setWindowCallbacks();
    printControls();

    glCheckError();
    lastFrameTime = static_cast<float>(glfwGetTime());

    while (!glfwWindowShouldClose(myWindow.getWindow())) {
        float currentFrame = static_cast<float>(glfwGetTime());
        deltaTime = std::min(currentFrame - lastFrameTime, 0.05f);
        lastFrameTime = currentFrame;
        totalTime = currentFrame;

        processMovement();
        renderScene();

        glfwPollEvents();
        glfwSwapBuffers(myWindow.getWindow());
    }

    cleanup();
    return EXIT_SUCCESS;
}
