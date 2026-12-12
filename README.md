# SFR 超声波雷达的 Linux 上位机

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)

基于 C++20 的超声波雷达上位机（Linux 用户态程序）。通过 USB 串口或 TCP 接收下位机（STM32 + HC-SR04 + SG90）发来的二进制帧，完成帧同步、XOR 校验与解析，在终端打印测量结果，并按天写入日志文件。

本项目是分布式超声波扫描系统的 Linux 端实现，同时也是一个练习 Linux 系统编程的工程：串口 termios 配置、`sigaction` 信号处理、`EINTR` 语义、Boost.Asio 同步 socket 以及 CMake 多模块构建。

## 功能特性

- 帧状态机 + XOR 校验，容忍粘包、半包与任意字节流边界
- 两种数据源：`tcp`（TCP 服务端）与 `usb`（串口）
- 每条 TCP 连接一个 `std::jthread`，支持多连接并发
- 终端实时输出，同时写入 `logs/` 按日期分文件
- `Ctrl+C` 只置退出标志，阻塞中的系统调用以 `EINTR` 返回后退出

## 目录结构

```text
US/
├── CMakeLists.txt
├── LICENSE
└── src/
    ├── system.hpp/.cpp        # SIGINT 处理与全局退出标志
    ├── Abc/data_source.hpp    # 数据源接口（可选tcp / usb 两种来源）
    ├── App/
    │   ├── main.cpp           # 入口：tcp / usb 两种模式
    │   ├── processor.*        # 帧解析状态机、大端取值
    │   └── log.*              # 日志目录与日志文件创建
    └── Frame/
        ├── DataIO::Devices.*          # 串口封装（termios）
        └── syncTcp.*          # TCP 服务端 / 连接 / 同步收发（Boost.Asio）
```

## 通信协议

| 字段 | 长度 | 说明 |
| --- | --- | --- |
| 帧头 | 2 字节 | `0xAA 0x55` |
| 长度 | 1 字节 | 记为 N，**包含自身**，数据区长度 = N − 1 |
| 数据 | N−1 字节 | 本项目中固定为 4 字节 |
| 校验 | 1 字节 | `N ^ 数据区全部字节` |
| 帧尾 | 1 字节 | `0x0D` |

数据区字段：

| 偏移 | 字段 | 类型 | 单位 |
| --- | --- | --- | --- |
| 0–1 | 角度 | 大端 `uint16` | 0.01°（4500 → 45.00°） |
| 2–3 | 距离 | 大端 `uint16` | mm（500 → 0.50 m） |

示例帧 `AA 55 05 11 94 01 F4 75 0D`：

| 字节 | 含义 |
| --- | --- |
| `AA 55` | 帧头 |
| `05` | 长度 N=5，数据区 4 字节 |
| `11 94` | 角度 `0x1194` = 4500 → 45.00° |
| `01 F4` | 距离 `0x01F4` = 500 mm |
| `75` | `05 ^ 11 ^ 94 ^ 01 ^ F4 = 75` |
| `0D` | 帧尾 |

> TCP 模式下，每收到一段数据会回写 8 字节 ASCII 字符串 `received`。

## 环境要求

| 项目 | 要求 |
| --- | --- |
| 系统 | Linux（在 Ubuntu 22.04 / 内核 6.8 上验证） |
| 编译器 | GCC 13+（`std::format` 需要 C++20 的完整实现） |
| CMake | ≥ 3.22 |
| 依赖库 | Boost.System（1.83 验证通过） |
| 构建工具 | Ninja（可选，也可用 Make） |

```bash
sudo apt install build-essential cmake ninja-build libboost-system-dev
```

## 编译

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

产物为 `build/radar_host_linux`。

## 运行

### TCP 模式

```bash
cd build
./radar_host_linux tcp
```

服务端监听 `127.0.0.1:8080`。另开一个终端发送示例帧：

```bash
python3 - <<'PY'
import socket
with socket.create_connection(("127.0.0.1", 8080)) as s:
    s.sendall(bytes.fromhex("AA5505119401F4750D"))
    print(s.recv(8))          # b'received'
PY
```

程序输出：

```text
程序已启动。按 Ctrl+C 退出
等待TCP连接...
TCP建链成功
73…> 第1帧:
angle: 4500
dist: 500
```

### USB 模式

```bash
cd build
./radar_host_linux usb
```

默认打开 `/dev/ttyUSB0`，参数 9600 8N1、无流控、raw 模式。普通用户需要加入 `dialout` 组并重新登录：

```bash
sudo usermod -aG dialout $USER
```

不带参数运行会提示 `请指定数据来自TCP或USB`。

## 日志

日志写在**当前工作目录**的 `logs/` 下，按日期分目录：

| 模式 | 路径 | 行格式 |
| --- | --- | --- |
| TCP | `logs/YYYY-MM-DD/<tid>.log` | `<tid>: <帧号>$ <角度>, <距离>` |
| USB | `logs/YYYY-MM-DD/usb.log` | `<帧号>$ <角度>, <距离>` |

例如：`7328...: 1$ 4500, 500`（`tid` 为线程 id 的哈希值）。

## 实现要点

- 信号处理：`sigaction` + `volatile sig_atomic_t`，处理函数内只置标志位；`sa_flags = 0` 不设 `SA_RESTART`，让 `read()` / `accept()` 被打断并返回 `EINTR`，主循环据此退出。
- 串口配置：`cfmakeraw()` 关闭行缓冲和字符转换，否则帧尾 `0x0D` 会被当作行结束符丢弃；`VMIN=1, VTIME=0` 实现阻塞读。
- 解析器：`HEAD1 → HEAD2 → LENGTH → 数据 → 校验 → END` 状态机，校验失败时清空缓存并重新寻找帧头。
- 网络：Boost.Asio 同步接口 `read_some` / `write`，错误通过 `error_code` 返回，再由调用方转成异常统一处理。

## 已知限制

- 终端打印的是原始整数（`4500` / `500`），尚未换算为 `45.00°` 与 `0.50 m`。
- 未使用异步 IO：退出时依赖 `std::system("killall radar_host_linux")` 结束进程。
- 监听地址、端口、串口路径与波特率均硬编码在源码中。
- 每条连接对应的 `std::jthread` 保存在 `vector` 中，连接断开后不回收。
- `src/Abc/frame.hpp` 仍为空占位。

## 许可证

本项目基于 [MIT License](LICENSE) 开源，Copyright © 2026 WingXly。
