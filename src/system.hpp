#pragma once
#include <iostream>
#include <stdlib.h>
#include <cstring>
#include <signal.h>
#include <unistd.h>
#include <errno.h>

namespace System
{
    extern volatile sig_atomic_t ok;

    // 回调函数
    void sigint_handler(int sig);
    
    // 注册器
    void set_sigint_handler();
}
