file(GLOB_RECURSE SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_executable(SnowEditor ${SRC_FILES})

target_link_libraries(SnowEditor PRIVATE SnowEngine)

target_include_directories(SnowEditor
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../SnowEngine/src"
)