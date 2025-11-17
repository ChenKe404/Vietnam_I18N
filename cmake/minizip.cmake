

set(MINIZIP_DIR 3rd/zlib/contrib/minizip)
file(GLOB_RECURSE SOURCE
    ${MINIZIP_DIR}/ioapi.*
    ${MINIZIP_DIR}/zip.*
    ${MINIZIP_DIR}/unzip.*
)
add_library(minizip STATIC
    ${SOURCE}
)
target_link_libraries(minizip PUBLIC zlibstatic)