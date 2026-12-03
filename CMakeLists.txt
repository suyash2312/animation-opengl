
cmake_minimum_required(VERSION 3.20)

project(SmartCityTraffic
    VERSION 1.0
    LANGUAGES C CXX
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# C++23 configuration
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find required packages
find_package(OpenGL REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(assimp CONFIG REQUIRED)

# GLAD library
add_library(glad STATIC
    external/glad/src/gl.c
)

target_include_directories(glad PUBLIC
    external/glad/include
)

# Main application
add_executable(SmartCityTraffic
    src/main.cpp
    src/VehicleModel.cpp
)

add_executable(ModelInspector
    src/model_inspector.cpp
)

add_executable(ModelViewer
    src/model_viewer.cpp
)

target_link_libraries(ModelViewer PRIVATE
    glad
    glfw
    OpenGL::GL
    glm::glm
    assimp::assimp
)

target_link_libraries(ModelInspector PRIVATE
    assimp::assimp
)

# Copy shaders beside the executable
add_custom_command(TARGET SmartCityTraffic POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/shaders"
    "$<TARGET_FILE_DIR:SmartCityTraffic>/shaders"
)

# Link dependencies
target_link_libraries(SmartCityTraffic PRIVATE
    glad
    glfw
    OpenGL::GL
    glm::glm
    assimp::assimp
)

# Compiler warnings
target_compile_options(SmartCityTraffic PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wpedantic>
)
