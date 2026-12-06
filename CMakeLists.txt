cmake_minimum_required(VERSION 3.22)

set(CMAKE_PROJECT_NAME radar_host_linux)


project(${CMAKE_PROJECT_NAME} LANGUAGES CXX)

add_executable(${CMAKE_PROJECT_NAME})

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    src/App/main.cpp
    src/App/processor.cpp
    src/Frame/devices.cpp
    src/Frame/syncTcp.cpp
    src/system.cpp
    src/App/log.cpp
    src/Frame/myTcp.cpp
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)


find_package(Boost REQUIRED COMPONENTS system)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE Boost::system)


target_compile_features(${CMAKE_PROJECT_NAME} PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE /utf-8)
endif()
