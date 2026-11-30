#pragma once
#include <iostream>
#include <stdlib.h>
#include <cstring>
#include <signal.h>
#include <unistd.h>
#include <errno.h>

namespace System
{
    // 全局标志位（注意：必须是 volatile sig_atomic_t 类型）
    extern volatile sig_atomic_t keep_running;

    // 回调函数
    void sigint_handler(int sig);
    
    // 注册器
    void set_sigint_handler();
}
