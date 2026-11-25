cmake_minimum_required(VERSION 3.15)
project(pas_solver CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(include)

file(GLOB_RECURSE SOURCES 
    "src/*.cpp"
)

add_executable(pas_solver ${SOURCES})

target_compile_options(pas_solver PRIVATE -O3 -Wall -Wextra)
