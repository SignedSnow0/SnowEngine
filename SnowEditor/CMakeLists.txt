project(SnowEditor)

add_subdirectory(external/yaml-cpp)

file(GLOB_RECURSE SRC_FILES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_executable(${PROJECT_NAME} ${SRC_FILES})

target_link_libraries(${PROJECT_NAME}
    PRIVATE
    SnowEngine
    assimp::assimp
    yaml-cpp::yaml-cpp
)

target_include_directories(${PROJECT_NAME}
    PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../SnowEngine/src"

    "${CMAKE_CURRENT_SOURCE_DIR}/external/yaml-cpp/include"
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_RUNTIME_DLLS:${PROJECT_NAME}>
    $<TARGET_FILE_DIR:${PROJECT_NAME}>
    COMMAND_EXPAND_LISTS
)

set_target_properties(${PROJECT_NAME} PROPERTIES LINK_FLAGS "/ignore:4099")

add_custom_command(TARGET SnowEditor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "$<TARGET_FILE_DIR:SnowEngine>/SnowEngineScripts.dll"
    "$<TARGET_FILE_DIR:SnowEngine>/SnowEngineScripts.runtimeconfig.json"
    "$<TARGET_FILE_DIR:SnowEngine>/SnowEngineScripts.deps.json"
    "$<TARGET_FILE_DIR:SnowEngine>/SnowEngineScripts.pdb"
    "$<TARGET_FILE_DIR:SnowEditor>/"
    COMMENT "Copying C# assemblies from Engine to Editor..."
)

get_property(NETHOST_LOCATION TARGET Nethost::nethost PROPERTY IMPORTED_LOCATION)
get_filename_component(NETHOST_DIR "${NETHOST_LOCATION}" DIRECTORY)

add_custom_command(TARGET SnowEditor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${NETHOST_DIR}/nethost.dll"
    "$<TARGET_FILE_DIR:SnowEditor>/"
    COMMENT "Packaging nethost.dll into SnowEditor runtime directory..."
)