project(SnowEngine)

set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)

set(SCRIPT_PROJECT_PATH "${CMAKE_SOURCE_DIR}/SnowEngineScripts/SnowEngineScripts.csproj")

add_subdirectory(external/assimp)
add_subdirectory(external/glfw)
add_subdirectory(external/meshoptimizer)
add_subdirectory(external/yaml-cpp)

file(GLOB_RECURSE SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

add_library(${PROJECT_NAME} STATIC
    ${SRC_FILES}

    "$ENV{VULKAN_SDK}/Include/Volk/volk.c"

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
    glfw
    meshoptimizer
    assimp::assimp
    yaml-cpp::yaml-cpp
    ${VULKAN_LIBRARIES}
    Nethost::nethost
)

set_target_properties(${PROJECT_NAME} PROPERTIES LINK_FLAGS "/ignore:4099")

target_compile_definitions(${PROJECT_NAME}
    PUBLIC
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    VK_NO_PROTOTYPES
    IMGUI_IMPL_VULKAN_USE_VOLK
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

add_custom_target(BuildScripts ALL
    COMMAND dotnet build "${SCRIPT_PROJECT_PATH}"
    -c $<IF:$<BOOL:$<CONFIG>>,$<CONFIG>,Debug>
    -o $<TARGET_FILE_DIR:SnowEngine>
    -p:BaseIntermediateOutputPath="${CMAKE_CURRENT_BINARY_DIR}/obj/"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "$<TARGET_FILE_DIR:SnowEngine>/SnowEngineScripts.dll"
        "$<TARGET_FILE_DIR:SnowEngine>/SnowEngineScripts.deps.json"
        "$<TARGET_FILE_DIR:SnowEngine>/SnowEngineScripts.pdb"
        "$<TARGET_FILE_DIR:SnowEngine>/SnowEngineScripts.runtimeconfig.json"
        "${CMAKE_SOURCE_DIR}"
    WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
    COMMENT "Building C# Scripts for SnowEngine..."
    VERBATIM
)

add_dependencies(${PROJECT_NAME} BuildScripts)
