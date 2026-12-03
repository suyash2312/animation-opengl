cmake_minimum_required(VERSION 3.20)

project(SmartCityTraffic VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(OpenGL REQUIRED)
find_package(glfw3 3.3 REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(assimp CONFIG REQUIRED)
find_package(Freetype REQUIRED)

add_library(glad STATIC external/glad/src/gl.c)
target_include_directories(glad PUBLIC external/glad/include)

add_executable(SmartCityTraffic
    src/main.cpp
    src/application/Application.cpp
    src/VehicleModel.cpp
    src/assets/VehicleAssets.cpp
    src/ui/HUD.cpp
    src/camera/Camera.cpp
    src/rendering/ShaderUtils.cpp
    src/rendering/Renderer.cpp
    src/rendering/PedestrianRenderer.cpp
    src/rendering/PrimitiveMesh.cpp
    src/rendering/StaticScene.cpp
    src/rendering/ShadowRenderer.cpp
    src/traffic/TrafficSimulation.cpp
    src/traffic/TrafficSignal.cpp
    src/traffic/TrafficSpawner.cpp
    src/input/InputController.cpp
)

add_executable(ModelInspector src/model_inspector.cpp)
add_executable(ModelViewer src/model_viewer.cpp)

target_link_libraries(ModelViewer PRIVATE
    glad glfw OpenGL::GL glm::glm assimp::assimp
)
target_link_libraries(ModelInspector PRIVATE assimp::assimp)

target_link_libraries(SmartCityTraffic PRIVATE
    glad glfw OpenGL::GL glm::glm assimp::assimp Freetype::Freetype
)

target_compile_definitions(SmartCityTraffic PRIVATE
    SMARTCITY_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

# Keep runtime assets beside the executable for portable launches. AssetPaths
# also has a source-tree fallback for development runs from other directories.
add_custom_command(TARGET SmartCityTraffic POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/shaders"
    "$<TARGET_FILE_DIR:SmartCityTraffic>/shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_SOURCE_DIR}/assets"
    "$<TARGET_FILE_DIR:SmartCityTraffic>/assets"
)

target_compile_options(SmartCityTraffic PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:-Wall -Wextra -Wpedantic>
)