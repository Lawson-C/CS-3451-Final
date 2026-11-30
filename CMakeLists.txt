cmake_minimum_required(VERSION 3.20)
project(CS-3451-Final VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_definitions(-DGLM_ENABLE_EXPERIMENTAL)
add_definitions(-DUSE_STB)
add_subdirectory(app)