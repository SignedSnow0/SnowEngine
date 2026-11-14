if(NETHOST_INCLUDE_DIR AND NOT EXISTS "${NETHOST_INCLUDE_DIR}")
    unset(NETHOST_INCLUDE_DIR CACHE)
endif()

if(NETHOST_LIBRARY AND NOT EXISTS "${NETHOST_LIBRARY}")
    unset(NETHOST_LIBRARY CACHE)
endif()

# Locate the dotnet CLI
find_program(DOTNET_EXECUTABLE dotnet)

if(DOTNET_EXECUTABLE)
    # Resolve symlinks (e.g., /usr/bin/dotnet -> /usr/share/dotnet/dotnet)
    get_filename_component(DOTNET_EXECUTABLE_REAL "${DOTNET_EXECUTABLE}" REALPATH)
    get_filename_component(DOTNET_ROOT "${DOTNET_EXECUTABLE_REAL}" DIRECTORY)

    # Determine .NET Runtime Identifier (RID)
    if(WIN32)
        if(CMAKE_SIZEOF_VOID_P EQUAL 8)
            set(DOTNET_RID "win-x64")
        else()
            set(DOTNET_RID "win-x86")
        endif()
    elseif(APPLE)
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm64")
            set(DOTNET_RID "osx-arm64")
        else()
            set(DOTNET_RID "osx-x64")
        endif()
    elseif(UNIX AND NOT APPLE)
        if(CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64")
            set(DOTNET_RID "linux-arm64")
        else()
            set(DOTNET_RID "linux-x64")
        endif()
    endif()

    # Search for the native directory in the installed packs
    set(PACKS_DIR "${DOTNET_ROOT}/packs/Microsoft.NETCore.App.Host.${DOTNET_RID}")
    file(GLOB PACK_VERSIONS "${PACKS_DIR}/*")

    # Sort descending to grab the newest installed .NET SDK version
    list(SORT PACK_VERSIONS COMPARE NATURAL ORDER DESCENDING)

    foreach(VERSION_DIR ${PACK_VERSIONS})
        set(SEARCH_DIR "${VERSION_DIR}/runtimes/${DOTNET_RID}/native")

        find_path(NETHOST_INCLUDE_DIR
            NAMES nethost.h
            PATHS "${SEARCH_DIR}"
            NO_DEFAULT_PATH
        )

        # Look for nethost.lib (Windows) or libnethost.so/dylib (Unix)
        find_library(NETHOST_LIBRARY
            NAMES nethost
            PATHS "${SEARCH_DIR}"
            NO_DEFAULT_PATH
        )

        if(NETHOST_INCLUDE_DIR AND NETHOST_LIBRARY)
            break()
        endif()
    endforeach()
endif()

# Enforce standard CMake Find Package behavior
include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(Nethost
    REQUIRED_VARS NETHOST_LIBRARY NETHOST_INCLUDE_DIR
    FAIL_MESSAGE "Could not find .NET Core nethost library. Is the .NET SDK installed?"
)

# Expose a modern Imported Target
if(Nethost_FOUND AND NOT TARGET Nethost::nethost)
    add_library(Nethost::nethost UNKNOWN IMPORTED)
    set_target_properties(Nethost::nethost PROPERTIES
        IMPORTED_LOCATION "${NETHOST_LIBRARY}"
        INTERFACE_INCLUDE_DIRECTORIES "${NETHOST_INCLUDE_DIR}"
    )
endif()