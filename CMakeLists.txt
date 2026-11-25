cmake_minimum_required(VERSION 3.22)


set(CMAKE_PROJECT_NAME radar_host_linux)


project(${CMAKE_PROJECT_NAME} LANGUAGES CXX)

add_executable(${CMAKE_PROJECT_NAME})

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    src/main.cpp
    src/processor.cpp
)

target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    src/
)


target_compile_features(${CMAKE_PROJECT_NAME} PRIVATE cxx_std_17)
