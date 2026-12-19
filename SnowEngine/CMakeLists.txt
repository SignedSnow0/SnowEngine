cmake_minimum_required(VERSION 3.22)

project(SnowEngine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Static third-party libraries are linked into the shared engine, so they must
# be position independent on platforms that support it.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ── External dependencies ────────────────────────────────────────────────
# Dependencies are linked statically so the resulting SnowEngine.dll (or
# libSnowEngine.so) is self-contained apart from the system Vulkan loader.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# All targets (including the bundled third-party ones) must use the same
# MSVC runtime as the DLL itself.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()

# ── Vulkan SDK discovery ─────────────────────────────────────────────────
find_package(Vulkan REQUIRED)

if(UNIX)
    find_package(Threads REQUIRED)
endif()

set(VULKAN_SDK_INCLUDE_HINTS)
set(VULKAN_SDK_LIB_HINTS)

if(DEFINED ENV{VULKAN_SDK} AND NOT "$ENV{VULKAN_SDK}" STREQUAL "")
    list(APPEND VULKAN_SDK_INCLUDE_HINTS
        "$ENV{VULKAN_SDK}/Include"
        "$ENV{VULKAN_SDK}/include"
    )
    list(APPEND VULKAN_SDK_LIB_HINTS
        "$ENV{VULKAN_SDK}/Lib"
        "$ENV{VULKAN_SDK}/lib"
    )
endif()

find_file(VOLK_SOURCE
    NAMES volk.c
    HINTS ${VULKAN_SDK_INCLUDE_HINTS}
    PATH_SUFFIXES Volk volk
)
find_path(VOLK_INCLUDE_DIR
    NAMES volk.h
    HINTS ${VULKAN_SDK_INCLUDE_HINTS}
    PATH_SUFFIXES Volk volk
    REQUIRED
)

if(NOT VOLK_SOURCE)
    find_package(volk CONFIG QUIET)

    if(NOT TARGET volk::volk)
        find_library(VOLK_LIBRARY
            NAMES volk
            HINTS ${VULKAN_SDK_LIB_HINTS}
        )

        if(NOT VOLK_LIBRARY)
            message(FATAL_ERROR "Could not find volk.c or a prebuilt volk library. Install the Vulkan SDK or your distro's volk development package.")
        endif()
    endif()
endif()

find_path(VMA_INCLUDE_DIR
    NAMES vk_mem_alloc.h
    HINTS ${VULKAN_SDK_INCLUDE_HINTS}
    PATH_SUFFIXES vma
    REQUIRED
)
find_path(SHADERC_INCLUDE_DIR
    NAMES shaderc/shaderc.hpp
    HINTS ${VULKAN_SDK_INCLUDE_HINTS}
    REQUIRED
)
find_path(SPIRV_CROSS_INCLUDE_DIR
    NAMES spirv_cross/spirv_cross.hpp
    HINTS ${VULKAN_SDK_INCLUDE_HINTS}
    REQUIRED
)

find_library(SHADERC_LIBRARY
    NAMES shaderc_combined shaderc_shared shaderc
    HINTS ${VULKAN_SDK_LIB_HINTS}
    REQUIRED
)
find_library(SPIRV_CROSS_CORE_LIBRARY
    NAMES spirv-cross-core
    HINTS ${VULKAN_SDK_LIB_HINTS}
    REQUIRED
)

if(MSVC)
    find_library(SHADERC_LIBRARY_DEBUG
        NAMES shaderc_combinedd
        HINTS ${VULKAN_SDK_LIB_HINTS}
    )

    if(NOT SHADERC_LIBRARY_DEBUG)
        message(WARNING "shaderc_combinedd not found; Debug builds will use ${SHADERC_LIBRARY}")
        set(SHADERC_LIBRARY_DEBUG "${SHADERC_LIBRARY}")
    endif()

    find_library(SPIRV_CROSS_CORE_LIBRARY_DEBUG
        NAMES spirv-cross-cored
        HINTS ${VULKAN_SDK_LIB_HINTS}
    )

    if(NOT SPIRV_CROSS_CORE_LIBRARY_DEBUG)
        message(WARNING "spirv-cross-cored not found; Debug builds will use ${SPIRV_CROSS_CORE_LIBRARY}")
        set(SPIRV_CROSS_CORE_LIBRARY_DEBUG "${SPIRV_CROSS_CORE_LIBRARY}")
    endif()
else()
    set(SHADERC_LIBRARY_DEBUG "${SHADERC_LIBRARY}")
    set(SPIRV_CROSS_CORE_LIBRARY_DEBUG "${SPIRV_CROSS_CORE_LIBRARY}")
endif()

# ── Bundled third-party libraries ────────────────────────────────────────
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ZLIB ON CACHE BOOL "" FORCE)
set(ASSIMP_NO_EXPORT ON CACHE BOOL "" FORCE)
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)

set(YAML_CPP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(YAML_CPP_BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(YAML_CPP_BUILD_CONTRIB OFF CACHE BOOL "" FORCE)
set(YAML_CPP_INSTALL OFF CACHE BOOL "" FORCE)

add_subdirectory(external/assimp)
add_subdirectory(external/meshoptimizer)
add_subdirectory(external/yaml-cpp)

# ── Engine sources ───────────────────────────────────────────────────────
file(GLOB_RECURSE ENGINE_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_library(SnowEngine SHARED
    ${ENGINE_SOURCES}
)

if(VOLK_SOURCE)
    target_sources(SnowEngine PRIVATE "${VOLK_SOURCE}")
elseif(TARGET volk::volk)
    target_link_libraries(SnowEngine PRIVATE volk::volk)
else()
    target_link_libraries(SnowEngine PRIVATE "${VOLK_LIBRARY}")
endif()

# Keep the native library in SnowEngine/bin/<Config> for both single-config
# (Makefiles/Ninja) and multi-config (Visual Studio) generators, mirroring
# SnowEditor/bin/<Config> while CMake intermediates live in SnowEngine/obj/<Config>.
set(SNOWENGINE_OUTPUT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/bin")

set_target_properties(SnowEngine PROPERTIES
    DEBUG_POSTFIX ""
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
    RUNTIME_OUTPUT_DIRECTORY "${SNOWENGINE_OUTPUT_ROOT}"
    LIBRARY_OUTPUT_DIRECTORY "${SNOWENGINE_OUTPUT_ROOT}"
    ARCHIVE_OUTPUT_DIRECTORY "${SNOWENGINE_OUTPUT_ROOT}"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${SNOWENGINE_OUTPUT_ROOT}/Debug"
    LIBRARY_OUTPUT_DIRECTORY_DEBUG "${SNOWENGINE_OUTPUT_ROOT}/Debug"
    ARCHIVE_OUTPUT_DIRECTORY_DEBUG "${SNOWENGINE_OUTPUT_ROOT}/Debug"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${SNOWENGINE_OUTPUT_ROOT}/Release"
    LIBRARY_OUTPUT_DIRECTORY_RELEASE "${SNOWENGINE_OUTPUT_ROOT}/Release"
    ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${SNOWENGINE_OUTPUT_ROOT}/Release"
    RUNTIME_OUTPUT_DIRECTORY_RELWITHDEBINFO "${SNOWENGINE_OUTPUT_ROOT}/RelWithDebInfo"
    LIBRARY_OUTPUT_DIRECTORY_RELWITHDEBINFO "${SNOWENGINE_OUTPUT_ROOT}/RelWithDebInfo"
    ARCHIVE_OUTPUT_DIRECTORY_RELWITHDEBINFO "${SNOWENGINE_OUTPUT_ROOT}/RelWithDebInfo"
    RUNTIME_OUTPUT_DIRECTORY_MINSIZEREL "${SNOWENGINE_OUTPUT_ROOT}/MinSizeRel"
    LIBRARY_OUTPUT_DIRECTORY_MINSIZEREL "${SNOWENGINE_OUTPUT_ROOT}/MinSizeRel"
    ARCHIVE_OUTPUT_DIRECTORY_MINSIZEREL "${SNOWENGINE_OUTPUT_ROOT}/MinSizeRel"
)

if(UNIX AND NOT APPLE)
    set_target_properties(SnowEngine PROPERTIES
        BUILD_RPATH "$ORIGIN"
        INSTALL_RPATH "$ORIGIN"
    )
elseif(APPLE)
    set_target_properties(SnowEngine PROPERTIES
        BUILD_RPATH "@loader_path"
        INSTALL_RPATH "@loader_path"
    )
endif()

target_link_libraries(SnowEngine
    PRIVATE
    meshoptimizer
    assimp::assimp
    yaml-cpp::yaml-cpp
    Vulkan::Vulkan
    "$<$<CONFIG:Debug>:${SHADERC_LIBRARY_DEBUG}>"
    "$<$<NOT:$<CONFIG:Debug>>:${SHADERC_LIBRARY}>"
    "$<$<CONFIG:Debug>:${SPIRV_CROSS_CORE_LIBRARY_DEBUG}>"
    "$<$<NOT:$<CONFIG:Debug>>:${SPIRV_CROSS_CORE_LIBRARY}>"
)

if(UNIX)
    target_link_libraries(SnowEngine PRIVATE Threads::Threads ${CMAKE_DL_LIBS})
endif()

target_compile_definitions(SnowEngine
    PRIVATE
    SNOWENGINE_EXPORTS
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    VK_NO_PROTOTYPES
)

target_include_directories(SnowEngine
    PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE
    ${Vulkan_INCLUDE_DIRS}
    "${VOLK_INCLUDE_DIR}"
    "${VMA_INCLUDE_DIR}"
    "${SHADERC_INCLUDE_DIR}"
    "${SPIRV_CROSS_INCLUDE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/glm"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/stb"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/entt/single_include"
    "${CMAKE_CURRENT_SOURCE_DIR}/external/meshoptimizer/src"
)

if(MSVC)
    target_compile_options(SnowEngine PRIVATE /W4 /utf-8 $<$<BOOL:${MSVC_IDE}>:/MP>)
    target_link_options(SnowEngine PRIVATE /ignore:4099)
else()
    target_compile_options(SnowEngine PRIVATE -Wall -Wextra -Wpedantic)
endif()
