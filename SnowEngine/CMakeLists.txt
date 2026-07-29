file(GLOB_RECURSE SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)
add_library(SnowEngine STATIC ${SRC_FILES})

find_package(Vulkan REQUIRED)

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

if(NOT TARGET Vulkan::shaderc_combined AND NOT DEFINED Vulkan_shaderc_combined_LIBRARY)
    message(FATAL_ERROR "shaderc_combined library not found. Install the Vulkan SDK or set Vulkan_shaderc_combined_LIBRARY.")
endif()

target_link_libraries(SnowEngine
    PUBLIC
    glfw
    Vulkan::Vulkan
)

if(TARGET Vulkan::shaderc_combined)
    target_link_libraries(SnowEngine PUBLIC Vulkan::shaderc_combined)
elseif(DEFINED Vulkan_shaderc_combined_DEBUG_LIBRARY AND DEFINED Vulkan_shaderc_combined_LIBRARY)
    target_link_libraries(SnowEngine
        PUBLIC
        $<$<CONFIG:Debug>:${Vulkan_shaderc_combined_DEBUG_LIBRARY}>
        $<$<NOT:$<CONFIG:Debug>>:${Vulkan_shaderc_combined_LIBRARY}>
    )
elseif(DEFINED Vulkan_shaderc_combined_LIBRARY)
    target_link_libraries(SnowEngine PUBLIC ${Vulkan_shaderc_combined_LIBRARY})
endif()

target_include_directories(SnowEngine
    PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/glfw/include"

    "${Vulkan_INCLUDE_DIRS}"
)

add_subdirectory(external/glfw)