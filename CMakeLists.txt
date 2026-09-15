cmake_minimum_required(VERSION 3.20)
project(SnowWorkspace)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(SCRIPT_PROJECT_PATH "${CMAKE_CURRENT_SOURCE_DIR}/SnowEngineScripts/SnowEngineScripts.csproj")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
find_package(Nethost REQUIRED)

add_subdirectory(SnowEngine)
add_subdirectory(SnowEditor)