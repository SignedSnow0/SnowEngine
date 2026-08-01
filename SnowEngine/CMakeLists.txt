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
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui/backends/imgui_impl_glfw.cpp")

find_package(Vulkan REQUIRED COMPONENTS glslc shaderc_combined)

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

target_link_libraries(SnowEngine
    PUBLIC
    glfw
    Vulkan::Vulkan
)

if(TARGET Vulkan::shaderc_combined)
    target_link_libraries(SnowEngine PUBLIC Vulkan::shaderc_combined)
endif()

target_include_directories(SnowEngine
    PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/glfw/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/imgui"

    "${Vulkan_INCLUDE_DIRS}"

    "${CMAKE_CURRENT_SOURCE_DIR}/external/glm"
)

add_subdirectory(external/glfw external/glm)