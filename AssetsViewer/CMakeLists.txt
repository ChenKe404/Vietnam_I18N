cmake_minimum_required(VERSION 3.16)

project(AssetsViewer VERSION 0.1 LANGUAGES CXX)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets)
include(FetchContent)
FetchContent_Declare(bio
    GIT_REPOSITORY "https://github.com/ChenKe404/bio.git"
    SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/3rd/bio
)
FetchContent_MakeAvailable(bio)

include_directories(3rd/bio)
file(GLOB_RECURSE SOURCE common/*.h common/*.hpp common/*.cpp)
add_library(common STATIC ${SOURCE})
target_include_directories(common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/common)
target_link_libraries(common PUBLIC Qt${QT_VERSION_MAJOR}::Core)
target_compile_options(common PRIVATE /utf-8)

file(GLOB SOURCE *.h *.hpp *.ui *.cpp)
if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    add_subdirectory(3d)
    add_subdirectory(texture)
    add_subdirectory(model)
    add_subdirectory(skeleton)
    add_subdirectory(map)
    qt_add_executable(AssetsViewer ${SOURCE})
    target_link_libraries(AssetsViewer PRIVATE Qt${QT_VERSION_MAJOR}::Widgets common
        texture
        model
        skeleton
        map
    )
endif()
