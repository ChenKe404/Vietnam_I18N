file(GLOB_RECURSE SOURCE *.h *.hpp *.cpp)
add_library(view3d STATIC ${SOURCE})
target_include_directories(view3d PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(view3d PUBLIC
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::OpenGLWidgets
)
target_compile_options(view3d PRIVATE /utf-8)
