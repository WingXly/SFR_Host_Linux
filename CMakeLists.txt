cmake_minimum_required(VERSION 3.22)

# 项目名
set(CMAKE_PROJECT_NAME radar_host_linux)


project(${CMAKE_PROJECT_NAME} LANGUAGES CXX)
add_executable(${CMAKE_PROJECT_NAME})

# 源文件
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    src/App/main.cpp
    src/App/processor.cpp
    src/Frame/devices.cpp
    src/system.cpp
    src/App/log.cpp
    src/Frame/myTcp.cpp
)

# 头文件目录
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)


# 启用boost包
find_package(Boost REQUIRED COMPONENTS system)
target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE Boost::system)


# C++20标准
target_compile_features(${CMAKE_PROJECT_NAME} PRIVATE cxx_std_20)


if(MSVC)
    target_compile_options(${CMAKE_PROJECT_NAME} PRIVATE /utf-8)
endif()


# 测试
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(test)
endif()
