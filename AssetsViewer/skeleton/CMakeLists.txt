file(GLOB_RECURSE SOURCE *.ui *.h *.hpp *.cpp)
add_library(skeleton STATIC ${SOURCE})
target_include_directories(skeleton PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(skeleton PUBLIC common view3d
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::OpenGLWidgets
)
target_compile_options(skeleton PRIVATE /utf-8)
