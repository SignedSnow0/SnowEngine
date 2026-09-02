project(SnowEngine)

set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(external/assimp)
add_subdirectory(external/glfw)

file(GLOB_RECURSE SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_library(${PROJECT_NAME} STATIC
    ${SRC_FILES}
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui_demo.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui_draw.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui_tables.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui_widgets.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/backends/imgui_impl_vulkan.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/backends/imgui_impl_glfw.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imguizmo/src/ImGuizmo.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/nativefiledialog/src/nfd_common.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/nativefiledialog/src/nfd_win.cpp"
)

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set_target_properties(${PROJECT_NAME} PROPERTIES LINK_FLAGS "/ignore:4099")
    set(VULKAN_LIBRARIES "$ENV{VULKAN_SDK}/Lib/vulkan-1.lib" "$ENV{VULKAN_SDK}/Lib/shaderc_combinedd.lib" "$ENV{VULKAN_SDK}/Lib/spirv-cross-cored.lib")
elseif(CMAKE_BUILD_TYPE STREQUAL "Release")
    set(VULKAN_LIBRARIES "$ENV{VULKAN_SDK}/Lib/vulkan-1.lib" "$ENV{VULKAN_SDK}/Lib/shaderc_combined.lib" "$ENV{VULKAN_SDK}/Lib/spirv-cross-core.lib")
endif()

target_link_libraries(${PROJECT_NAME}
    PUBLIC
    glfw
    assimp::assimp
    ${VULKAN_LIBRARIES}
)

target_compile_definitions(${PROJECT_NAME}
    PUBLIC
    GLM_FORCE_DEPTH_ZERO_TO_ONE
)

target_include_directories(${PROJECT_NAME}
    PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/glfw/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/glm"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/stb"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/entt/single_include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imguizmo/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/nativefiledialog/src/include"
    "$ENV{VULKAN_SDK}/Include"
)