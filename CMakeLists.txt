cmake_minimum_required(VERSION 3.16)
project(Island LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Apple Silicon
set(CMAKE_OSX_ARCHITECTURES arm64)

find_package(OpenGL REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(GLEW REQUIRED)
find_package(glm REQUIRED)
find_package(assimp REQUIRED)

add_executable(Island
    main.cpp
)

# Передаём путь к ассетам
target_compile_definitions(Island PRIVATE
    MODEL_DIR="${CMAKE_SOURCE_DIR}/models"
)

target_link_libraries(Island
    OpenGL::GL
    glfw
    GLEW::GLEW
    glm::glm
    assimp::assimp
)
