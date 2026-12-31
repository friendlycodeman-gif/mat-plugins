cmake_minimum_required(VERSION 3.22)
project(MatPlugins VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Runtime estatico: el .vst3 no necesita instalar Visual C++ Redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    ON)
FetchContent_MakeAvailable(JUCE)

enable_testing()

include(shared/MatPlugin.cmake)

# Cada plugin de la coleccion vive en su propia carpeta.
# -DMAT_ONLY=mat-fet compila solo ese; sin la opcion, compila todos.
set(MAT_ONLY "" CACHE STRING "Carpeta del unico plugin a compilar")
if(MAT_ONLY)
    add_subdirectory(plugins/${MAT_ONLY})
else()
    file(GLOB plugin_files CONFIGURE_DEPENDS plugins/*/CMakeLists.txt)
    foreach(file ${plugin_files})
        get_filename_component(dir ${file} DIRECTORY)
        add_subdirectory(${dir})
    endforeach()
endif()
