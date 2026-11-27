#include "system.hpp"


volatile sig_atomic_t System::keep_running = 1;

void System::sigint_handler(int sig)
{
    // 仅仅修改标志位，千万不要在这里做 printf 等复杂操作！
    keep_running = 0; 
}


void System::set_sigint_handler()
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa)); // 1. 清空整个结构体

    // 2. 绑定处理函数
    sa.sa_handler = System::sigint_handler;

    // 3. 初始化信号集（清空，表示不额外屏蔽其他信号）
    sigemptyset(&sa.sa_mask);

    // 4. 设置标志位
    // 这里故意不设 SA_RESTART，让 read() 被信号打断并返回 EINTR
    sa.sa_flags = 0; 

    // 5. 正式注册信号
    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    printf("程序已启动。按 Ctrl+C 退出。\n");
}