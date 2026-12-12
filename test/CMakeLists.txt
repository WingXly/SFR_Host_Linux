# 帧解析器单元测试 + TCP 服务端集成测试

add_executable(parser_test
    parser_test.cpp
    ${PROJECT_SOURCE_DIR}/src/App/processor.cpp
)
target_include_directories(parser_test PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_compile_features(parser_test PRIVATE cxx_std_20)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(parser_test PRIVATE -Wall -Wextra -O1)
endif()

add_test(NAME frame_parser COMMAND parser_test)

# 集成测试只依赖 Python 标准库；没有 Python 时只跳过这部分
find_package(Python3 COMPONENTS Interpreter)

if(Python3_Interpreter_FOUND)
    set(TCP_TEST_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/tcp_integration.py")

    foreach(case_name echo concurrency shutdown)
        add_test(
            NAME tcp_${case_name}
            COMMAND ${Python3_EXECUTABLE} ${TCP_TEST_SCRIPT}
                    --case ${case_name} $<TARGET_FILE:radar_host_linux>
        )
        set_tests_properties(tcp_${case_name} PROPERTIES
            TIMEOUT 240
            RESOURCE_LOCK tcp_port_8080   # 服务端端口硬编码为 8080，测试必须串行
            LABELS integration
        )
    endforeach()
else()
    message(WARNING "未找到 Python3，跳过 TCP 集成测试")
endif()
