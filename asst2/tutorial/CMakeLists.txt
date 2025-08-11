cmake_minimum_required(VERSION 3.19)
project(my)

set(CMAKE_BUILD_TYPE Debug)
add_executable(my ./my.cpp)
target_link_libraries(my m pthread)