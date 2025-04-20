cmake_minimum_required(VERSION 3.19)
project(saxpy)

# set(CMAKE_BUILD_TYPE Debug)
# set(CMAKE_BUILD_TYPE Release)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)
add_compile_options(-mavx2)

set(ISPC_SOURCE ${CMAKE_SOURCE_DIR}/src/saxpy.ispc)
set(ISPC_OBJECT ${CMAKE_SOURCE_DIR}/lib/saxpy_ispc.o)
set(ISPC_HEADER ${CMAKE_SOURCE_DIR}/include/saxpy_ispc.h)
add_custom_command(
    OUTPUT ${ISPC_OBJECT} ${ISPC_HEADER}
    COMMAND ispc -O3 --target=avx2 --opt=disable-fma ${ISPC_SOURCE} -o ${ISPC_OBJECT} -h ${ISPC_HEADER} 
    DEPENDS ${ISPC_SOURCE}
    COMMENT "Compiling ISPC source to object and header files"
)
add_custom_target(saxpy_ispc ALL DEPENDS ${ISPC_OBJECT} ${ISPC_HEADER})

include_directories(./include ../common)

add_executable(saxpy main.cpp "./src/saxpySerial.cpp" "./src/saxpy.ispc" "./src/tasksys.cpp")
link_directories(${CMAKE_SOURCE_DIR}/lib)
target_link_libraries(saxpy PRIVATE ${ISPC_OBJECT} m pthread)