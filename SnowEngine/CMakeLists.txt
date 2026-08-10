file(GLOB_RECURSE SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)
add_library(SnowEngine STATIC
    ${SRC_FILES}

    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui.cpp"

    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui_demo.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui_draw.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui_tables.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/imgui_widgets.cpp"

    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/backends/imgui_impl_vulkan.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/backends/imgui_impl_glfw.cpp"

    "${CMAKE_CURRENT_SOURCE_DIR}/external/nativefiledialog/src/nfd_common.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/nativefiledialog/src/nfd_win.cpp")

find_package(Vulkan REQUIRED COMPONENTS glslc shaderc_combined)

find_library(SPIRV_CROSS_GLSL_RELEASE
    NAMES spirv-cross-glsl
    HINTS "$ENV{VULKAN_SDK}/Lib"
)

find_library(SPIRV_CROSS_GLSL_DEBUG
    NAMES spirv-cross-glsld
    HINTS "$ENV{VULKAN_SDK}/Lib"
)

find_library(SPIRV_CROSS_CORE_RELEASE
    NAMES spirv-cross-core
    HINTS "$ENV{VULKAN_SDK}/Lib"
)

find_library(SPIRV_CROSS_CORE_DEBUG
    NAMES spirv-cross-cored
    HINTS "$ENV{VULKAN_SDK}/Lib"
)

if(NOT SPIRV_CROSS_GLSL_RELEASE OR NOT SPIRV_CROSS_GLSL_DEBUG OR
    NOT SPIRV_CROSS_CORE_RELEASE OR NOT SPIRV_CROSS_CORE_DEBUG)
    message(FATAL_ERROR "spirv-cross libraries were not found in the Vulkan SDK. Install the spirv-cross SDK libraries or set VULKAN_SDK correctly.")
endif()

if(NOT DEFINED Vulkan_GLSLC_EXECUTABLE AND NOT TARGET Vulkan::glslc)
    find_program(Vulkan_GLSLC_EXECUTABLE
        NAMES glslc glslc.exe
        HINTS $ENV{VULKAN_SDK}
        PATH_SUFFIXES Bin bin
    )
endif()

if(NOT DEFINED Vulkan_GLSLC_EXECUTABLE AND NOT TARGET Vulkan::glslc)
    message(FATAL_ERROR "glslc (Vulkan GLSL compiler) not found. Install the Vulkan SDK or set Vulkan_GLSLC_EXECUTABLE.")
endif()

add_subdirectory(external/glfw)

target_link_libraries(SnowEngine
    PUBLIC
    glfw
    Vulkan::Vulkan
    debug ${SPIRV_CROSS_GLSL_DEBUG}
    optimized ${SPIRV_CROSS_GLSL_RELEASE}
    debug ${SPIRV_CROSS_CORE_DEBUG}
    optimized ${SPIRV_CROSS_CORE_RELEASE}
)

if(TARGET Vulkan::shaderc_combined)
    target_link_libraries(SnowEngine PUBLIC Vulkan::shaderc_combined)
endif()

target_include_directories(SnowEngine
    PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/glfw/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/glm"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/stb"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/entt/single_include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/nativefiledialog/src/include"

    "${Vulkan_INCLUDE_DIRS}"
)