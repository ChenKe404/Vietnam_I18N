cmake_minimum_required(VERSION 3.19 FATAL_ERROR)

project(Vietnam VERSION 1.00 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

if(${CMAKE_BUILD_TYPE} STREQUAL "Debug")
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/out/debug)
    set(CMAKE_PDB_OUTPUT_DIRECTORY ${CMAKE_RUNTIME_OUTPUT_DIRECTORY})
else()
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/out/debug)
set(CMAKE_PDB_OUTPUT_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/out/debug)

set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /Zi")
set(CMAKE_EXE_LINKER_FLAGS_RELEASE "${CMAKE_EXE_LINKER_FLAGS_RELEASE} /DEBUG /OPT:REF /OPT:ICF")
set(CMAKE_SHARED_LINKER_FLAGS_RELEASE "${CMAKE_SHARED_LINKER_FLAGS_RELEASE} /DEBUG /OPT:REF /OPT:ICF")
set(ZLIB_BUILD_EXAMPLES FALSE)

add_compile_options(/utf-8 /Od)

# set(BINK_DIR "To bink sdk's include directory")
if("${BINK_DIR}" STREQUAL "")
    message(FATAL_ERROR ">> Please set \"BINK_DIR\" as bink sdk(1.9.x)'s include directory! <<")
endif()

# set(DX9_DIR "To DirectX9 sdk's root directory")
if("${DX9_DIR}" STREQUAL "")
    message(FATAL_ERROR ">> Please set \"DX9_DIR\" as DirectX9 sdk(Jun10)'s root directory! <<")
endif()

add_subdirectory(3rd/zlib)
add_subdirectory(3rd/ckfont)
add_subdirectory(3rd/cktext)
add_subdirectory(3rd/hack)

include(cmake/minizip.cmake)

add_definitions(
    -DAUTHOR_URL="https://space.bilibili.com/269891505?spm_id_from=333.1007.0.0"
    -DCODE_URL="https://github.com/ChenKe404/Vietnam_I18N"
)

file(GLOB_RECURSE SOURCE
    src/*.h src/*.hpp src/*.cpp
)
add_definitions(-DOUTPUT_MANGLED_NAMES -DNOMINMAX)
add_definitions(-DPROJECT_VERSION="${PROJECT_VERSION}")
add_library(DLL SHARED ${SOURCE} 
    #src/res/resource.h
    #src/res/res.rc
)
target_include_directories(DLL PRIVATE src 3rd
    ${BINK_DIR}
    ${DX9_DIR}/include
    3rd/zlib/contrib
)
target_link_directories(DLL PUBLIC ${DX9_DIR}/lib/x86)
target_link_libraries(DLL PRIVATE 
    d3d9 d3dx9
    ckfont cktext hack
    zlibstatic
    minizip
)
target_precompile_headers(DLL PRIVATE src/pch.h)
set_target_properties(DLL PROPERTIES OUTPUT_NAME "Vietnam")
target_compile_definitions(DLL PRIVATE
    -DWIN32
    # -D_DEBUG
    -D_WINDOWS
    #-D_UNICODE
    #-DUNICODE
)

file(GLOB_RECURSE SOURCE
    exe/*.h exe/*.cpp
)
add_executable(EXE ${SOURCE} "src/resource.cpp")
set_target_properties(EXE PROPERTIES OUTPUT_NAME "Vietnam++")
