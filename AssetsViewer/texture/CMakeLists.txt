file(GLOB_RECURSE SOURCE *.ui *.h *.hpp *.cpp)
add_library(texture STATIC ${SOURCE})
target_include_directories(texture PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(texture PUBLIC common
    Qt${QT_VERSION_MAJOR}::Widgets
)
