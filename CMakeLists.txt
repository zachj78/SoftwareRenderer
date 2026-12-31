cmake_minimum_required(VERSION 3.20)

project(SoftwareRenderer
    VERSION 1.0
    LANGUAGES C CXX
)

set(ENGINE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/engine")

add_compile_definitions(NOMINMAX)

# Collect source files
file(GLOB_RECURSE SOURCES
    "${ENGINE_ROOT}/*.cpp"
    "${ENGINE_ROOT}/*.c"
)

file(GLOB_RECURSE HEADERS
    "${ENGINE_ROOT}/*.h"
    "${ENGINE_ROOT}/*.hpp"
)

# SDL
include(FetchContent)

FetchContent_Declare(
    SDL
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG main
)

# GLM
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.3
)

# Force SDL to build statically
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(SDL glm)

# GLAD 2
FetchContent_Declare(
    glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG v2.0.8
    SOURCE_SUBDIR cmake
)

FetchContent_MakeAvailable(glad)

# Generate OpenGL 3.3 Core loader
glad_add_library(glad_gl_core_33
    STATIC
    REPRODUCIBLE
    LOCATION "${CMAKE_CURRENT_BINARY_DIR}/glad-generated"
    API gl:core=3.3
)

# Executable
add_executable(SoftwareRenderer
    ${SOURCES}
    ${HEADERS}
)

target_include_directories(SoftwareRenderer PRIVATE
    ${ENGINE_ROOT}
)

target_link_libraries(SoftwareRenderer PRIVATE
    SDL3::SDL3
    glm::glm
    glad_gl_core_33
)

set_property(TARGET SoftwareRenderer PROPERTY CXX_STANDARD 20)
set_property(TARGET SoftwareRenderer PROPERTY CXX_STANDARD_REQUIRED ON)

# Build with optimization but keep debug symbols
# Use 'RelWithDebInfo' when building project
if(MSVC)
    # linker support for Visual Studio Profiling tools
    set_target_properties(SoftwareRenderer PROPERTIES 
        LINK_FLAGS "/PROFILE"
    )
    
    # Disable intrusive auto-inlining if your function 
    # keeps disappearing from the profiler view due to compiler optimization.
    target_compile_options(SoftwareRenderer PRIVATE "/Ob0")
endif()