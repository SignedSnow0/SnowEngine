cmake_minimum_required(VERSION 3.20)

project(SnowEngine)

set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(external/assimp)
add_subdirectory(external/meshoptimizer)
add_subdirectory(external/yaml-cpp)

file(GLOB_RECURSE SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_library(${PROJECT_NAME} STATIC
    ${SRC_FILES}

    "$ENV{VULKAN_SDK}/Include/Volk/volk.c"
)

set(VULKAN_LIBRARIES "$ENV{VULKAN_SDK}/Lib/vulkan-1.lib"
    "$<$<CONFIG:Debug>:$ENV{VULKAN_SDK}/Lib/shaderc_combinedd.lib>"
    "$<$<CONFIG:Release>:$ENV{VULKAN_SDK}/Lib/shaderc_combined.lib>"
    "$<$<CONFIG:MinSizeRel>:$ENV{VULKAN_SDK}/Lib/shaderc_combined.lib>"
    "$<$<CONFIG:RelWithDebInfo>:$ENV{VULKAN_SDK}/Lib/shaderc_combined.lib>"
    "$<$<CONFIG:Debug>:$ENV{VULKAN_SDK}/Lib/spirv-cross-cored.lib>"
    "$<$<CONFIG:Release>:$ENV{VULKAN_SDK}/Lib/spirv-cross-core.lib>"
    "$<$<CONFIG:MinSizeRel>:$ENV{VULKAN_SDK}/Lib/spirv-cross-core.lib>"
    "$<$<CONFIG:RelWithDebInfo>:$ENV{VULKAN_SDK}/Lib/spirv-cross-core.lib>"
)

target_link_libraries(${PROJECT_NAME}
    PUBLIC
    meshoptimizer
    assimp::assimp
    yaml-cpp::yaml-cpp
    ${VULKAN_LIBRARIES}
)

set_target_properties(${PROJECT_NAME} PROPERTIES LINK_FLAGS "/ignore:4099")

target_compile_definitions(${PROJECT_NAME}
    PUBLIC
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    VK_NO_PROTOTYPES
)

target_include_directories(${PROJECT_NAME}
    PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/glm"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/stb"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/entt/single_include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/meshoptimizer/src"
    "$ENV{VULKAN_SDK}/Include"
    "$ENV{VULKAN_SDK}/Include/Volk"
    "$ENV{VULKAN_SDK}/Include/vma"
)

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_definitions(-Wall -Wextra -Wpedantic)
endif()
