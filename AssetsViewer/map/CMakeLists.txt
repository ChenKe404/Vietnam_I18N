file(GLOB_RECURSE SOURCE *.ui *.h *.hpp *.cpp)
add_library(map STATIC ${SOURCE})
target_include_directories(map PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(map PUBLIC common view3d
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::OpenGL
    Qt${QT_VERSION_MAJOR}::OpenGLWidgets
)
target_compile_options(map PRIVATE /utf-8)
