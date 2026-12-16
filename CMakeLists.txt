cmake_minimum_required(VERSION 3.16)

project(OpenGLProject LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)
find_package(glfw3 REQUIRED)
find_package(GLEW REQUIRED)
find_package(glm QUIET)

# Stage shaders and skybox next to the executable
file(COPY
        "${CMAKE_SOURCE_DIR}/shaders"
        "${CMAKE_SOURCE_DIR}/skybox"
        DESTINATION "${CMAKE_CURRENT_BINARY_DIR}"
)

# Copy models only if not already staged (avoids re-copying Sponza on every reconfigure)
if(NOT EXISTS "${CMAKE_CURRENT_BINARY_DIR}/models/sponza/sponza.obj")
    file(COPY
            "${CMAKE_SOURCE_DIR}/models/sponza"
            DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/models"
    )
endif()
if(NOT EXISTS "${CMAKE_CURRENT_BINARY_DIR}/models/LeBron James/lebron.obj")
    file(COPY
            "${CMAKE_SOURCE_DIR}/models/LeBron James"
            DESTINATION "${CMAKE_CURRENT_BINARY_DIR}/models"
    )
endif()

add_executable(OpenGLProject
        main.cpp
        Window.cpp
        Camera.cpp
        Mesh.cpp
        Model3D.cpp
        Shader.cpp
        SkyBox.cpp
        ProceduralGeometry.cpp
        stb_image.cpp
        tiny_obj_loader.cpp
)

target_include_directories(OpenGLProject PRIVATE "${CMAKE_SOURCE_DIR}")

if(EXISTS "${CMAKE_SOURCE_DIR}/../OpenGL_dev_libs - Visual Studio 2022/OpenGL_dev_libs/include")
    target_include_directories(OpenGLProject PRIVATE
            "${CMAKE_SOURCE_DIR}/../OpenGL_dev_libs - Visual Studio 2022/OpenGL_dev_libs/include"
    )
endif()

target_link_libraries(OpenGLProject PRIVATE OpenGL::GL glfw GLEW::GLEW)
if(TARGET glm::glm)
    target_link_libraries(OpenGLProject PRIVATE glm::glm)
endif()
