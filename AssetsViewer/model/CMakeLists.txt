file(GLOB_RECURSE SOURCE *.ui *.h *.hpp *.cpp)
add_library(model STATIC ${SOURCE})
target_include_directories(model PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(model PUBLIC common view3d
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::OpenGLWidgets
)
target_compile_options(model PRIVATE /utf-8)
