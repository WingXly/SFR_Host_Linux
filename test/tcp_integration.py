#!/usr/bin/env python3
"""radar_host_linux TCP 服务端集成测试（仅用 Python 标准库）。

覆盖：
  echo        解析后的数据回写、粘包/半包/丢包/0 长度/超长帧
  concurrency 1000 条并发连接
  shutdown    SIGINT 后的退出顺序（禁止新连接 -> 日志落盘 -> 子线程退出 -> 主线程退出）

用法：
  python3 tcp_integration.py --case echo        /path/to/radar_host_linux
  python3 tcp_integration.py --case concurrency /path/to/radar_host_linux
  python3 tcp_integration.py --case shutdown    /path/to/radar_host_linux
"""

from __future__ import annotations

import argparse
import os
import re
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

HOST = "127.0.0.1"
PORT = 8080
END = 0x0D


class Failure(Exception):
    pass


class Checks:
    """收集同一用例内的多个失败，避免第一个失败掩盖后面的问题。"""

    def __init__(self) -> None:
        self.failures: list[str] = []

    def check(self, ok: bool, msg: str) -> None:
        if not ok:
            self.failures.append(msg)

    def finish(self, title: str) -> None:
        if self.failures:
            raise Failure(f"{title}:\n  - " + "\n  - ".join(self.failures))


def make_frame(angle: int, dist: int) -> bytes:
    payload = bytes(((angle >> 8) & 0xFF, angle & 0xFF, (dist >> 8) & 0xFF, dist & 0xFF))
    length = len(payload) + 1
    xor = length
    for b in payload:
        xor ^= b
    return bytes((0xAA, 0x55, length)) + payload + bytes((xor, END))


def make_raw_frame(declared_len: int, payload: bytes) -> bytes:
    xor = declared_len
    for b in payload:
        xor ^= b
    return bytes((0xAA, 0x55, declared_len)) + payload + bytes((xor, END))


def read_text(path: Path) -> str:
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except FileNotFoundError:
        return ""


def connect(deadline: float = 10.0) -> socket.socket:
    end = time.monotonic() + deadline
    last: BaseException | None = None
    while time.monotonic() < end:
        try:
            sock = socket.create_connection(
                (HOST, PORT), timeout=max(0.05, min(2.0, end - time.monotonic()))
            )
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            return sock
        except OSError as exc:
            last = exc
            time.sleep(0.02)
    raise Failure(f"连接 {HOST}:{PORT} 失败: {last!r}")


def recv_exact(sock: socket.socket, size: int, timeout: float) -> bytes:
    sock.settimeout(timeout)
    data = b""
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise Failure(f"期望 {size} 字节，连接提前关闭（已收到 {data!r}）")
        data += chunk
    return data


def recv_idle(sock: socket.socket, idle: float = 0.8, limit: int = 65536) -> bytes:
    sock.settimeout(idle)
    data = b""
    while len(data) < limit:
        try:
            chunk = sock.recv(4096)
        except socket.timeout:
            break
        if not chunk:
            break
        data += chunk
    return data


def count_accepted(stdout: str) -> int:
    return stdout.count("TCP建链成功")


def proc_stats(pid: int) -> tuple[int, int]:
    try:
        status = Path(f"/proc/{pid}/status").read_text(encoding="utf-8", errors="replace")
        match = re.search(r"^Threads:\s+(\d+)", status, re.MULTILINE)
        threads = int(match.group(1)) if match else 0
        fds = len(os.listdir(f"/proc/{pid}/fd"))
        return threads, fds
    except OSError:
        return 0, 0


def ensure_port_free(timeout: float = 3.0) -> None:
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        try:
            with socket.create_connection((HOST, PORT), timeout=0.2):
                pass
        except OSError:
            return
        time.sleep(0.05)
    raise Failure(f"端口 {PORT} 已被其它进程占用，无法开始测试")


class Server:
    """在临时工作目录中启动服务端；日志写入该目录，不污染仓库。"""

    def __init__(self, binary: Path, use_strace: bool = False) -> None:
        ensure_port_free()
        self.dir = Path(tempfile.mkdtemp(prefix="us-tcp-test-"))
        self.out_path = self.dir / "server.stdout"
        self.err_path = self.dir / "server.stderr"
        self.trace_path = self.dir / "strace.txt"
        self._out = self.out_path.open("wb")
        self._err = self.err_path.open("wb")

        self.use_strace = bool(use_strace and shutil.which("strace"))
        if self.use_strace:
            cmd = [
                "strace", "-f", "-tt", "-y", "-s", "0",
                "-o", str(self.trace_path),
                "-e", "trace=accept,accept4,close,shutdown,write,exit,exit_group",
                str(binary), "tcp",
            ]
        else:
            cmd = [str(binary), "tcp"]

        self.proc = subprocess.Popen(
            cmd, cwd=self.dir, stdout=self._out, stderr=self._err
        )
        try:
            self._wait_ready()
        except BaseException:
            self.cleanup()
            raise

    def _wait_ready(self, timeout: float = 10.0) -> None:
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if self.proc.poll() is not None:
                raise Failure(
                    f"服务端启动即退出 rc={self.proc.returncode}: {self.stderr()[-800:]}"
                )
            if "等待TCP连接" in self.stdout():
                time.sleep(0.1)  # 等 listen() 真正执行
                return
            time.sleep(0.02)
        raise Failure(f"服务端未在 {timeout:.0f}s 内就绪: {self.stdout()[-500:]}")

    def stdout(self) -> str:
        return read_text(self.out_path)

    def stderr(self) -> str:
        return read_text(self.err_path)

    def alive(self) -> bool:
        return self.proc.poll() is None

    def _tracee_pid(self, wait: float = 2.0) -> int:
        if not self.use_strace:
            return self.proc.pid
        end = time.monotonic() + wait
        while time.monotonic() < end:
            try:
                children = Path(
                    f"/proc/{self.proc.pid}/task/{self.proc.pid}/children"
                ).read_text().split()
            except OSError:
                children = []
            if children:
                return int(children[0])
            time.sleep(0.02)
        return self.proc.pid

    def sigint(self) -> None:
        os.kill(self._tracee_pid(), signal.SIGINT)

    def wait_exit(self, timeout: float) -> int | None:
        try:
            return self.proc.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            return None

    def cleanup(self) -> None:
        if self.proc.poll() is None:
            try:
                os.kill(self._tracee_pid(wait=0.1), signal.SIGKILL)
            except OSError:
                pass
            try:
                self.proc.kill()
            except OSError:
                pass
            try:
                self.proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                pass
        self._out.close()
        self._err.close()
        if not os.environ.get("US_TEST_KEEP"):
            shutil.rmtree(self.dir, ignore_errors=True)


# --------------------------------------------------------------------------
# 用例 4：解析后的数据回写
# --------------------------------------------------------------------------

def _exchange(checks: Checks, label: str, payload: bytes, expected: bytes) -> None:
    with connect() as sock:
        sock.sendall(payload)
        got = recv_idle(sock, idle=0.9)
    checks.check(got == expected, f"{label}: 期望 {expected!r}，实际 {got!r}")


def case_echo(binary: Path) -> None:
    checks = Checks()
    server = Server(binary)
    try:
        _run_echo_checks(checks)
        checks.finish("TCP 回写")
    finally:
        server.cleanup()


def _run_echo_checks(checks: Checks) -> None:
    # 1. 单帧：回写解析后的 angle,dist
    _exchange(checks, "单帧", make_frame(4500, 500), b"4500,500")

    # 2. 半包：分两次写入，解析器应等齐后只回写一次
    with connect() as sock:
        frame = make_frame(4500, 500)
        sock.sendall(frame[:4])
        time.sleep(0.2)
        sock.sendall(frame[4:])
        got = recv_idle(sock, idle=1.0)
    checks.check(got == b"4500,500", f"半包: 期望 b'4500,500'，实际 {got!r}")

    # 3. 粘包：一次写入 3 帧，应回写 3 组解析结果
    sticky = make_frame(100, 1000) + make_frame(200, 2000) + make_frame(300, 3000)
    _exchange(
        checks,
        "粘包(3帧)",
        sticky,
        b"100,1000200,2000300,3000",
    )

    # 4. 校验错误帧 + 合法帧：只回写合法帧
    bad = bytearray(make_frame(111, 222))
    bad[-2] ^= 0x5A
    _exchange(checks, "校验错误后重同步", bytes(bad) + make_frame(4500, 500), b"4500,500")

    # 5. 0 长度帧（N=0/1/2）应被丢弃，后续合法帧正常解析
    zeros = b"\xAA\x55\x00\x00\x0D\xAA\x55\x01\x00\x0D\xAA\x55\x02\x00\x0D"
    _exchange(checks, "0长度帧", zeros + make_frame(4500, 500), b"4500,500")

    # 6. 最长合法帧（N=255，254 字节数据区）后仍能解析
    oversized = make_raw_frame(255, bytes(254))
    _exchange(checks, "超长帧后继续工作", oversized + make_frame(4500, 500), b"4500,500")

    # 7. 丢一个数据字节：解析器应丢弃该帧并在下一帧重新同步
    dropped = make_frame(111, 222)
    dropped = dropped[:4] + dropped[5:]
    _exchange(checks, "丢包后重同步", dropped + make_frame(4500, 500), b"4500,500")

    checks.finish("TCP 回写")


# --------------------------------------------------------------------------
# 用例 2：1000 条并发连接
# --------------------------------------------------------------------------

def case_concurrency(binary: Path) -> None:
    checks = Checks()
    total = 1000
    server = Server(binary)
    try:
        barrier = threading.Barrier(total)
        release = threading.Event()
        lock = threading.Lock()
        results: list[bytes | None] = [None] * total
        errors: list[str | None] = [None] * total
        served = 0

        def worker(index: int) -> None:
            nonlocal served
            sock = None
            try:
                barrier.wait(timeout=60)
                sock = connect(deadline=60)
                expected = f"{index},{1000 + index}".encode()
                sock.settimeout(60)
                sock.sendall(make_frame(index, 1000 + index))
                got = recv_exact(sock, len(expected), 60)
                with lock:
                    results[index] = got
                    served += 1
            except BaseException as exc:  # noqa: BLE001 - 记录后统一断言
                with lock:
                    errors[index] = f"{type(exc).__name__}: {exc}"
            finally:
                release.wait(timeout=60)
                if sock is not None:
                    try:
                        sock.close()
                    except OSError:
                        pass

        threads = [
            threading.Thread(target=worker, args=(i,), daemon=True)
            for i in range(total)
        ]
        started = time.monotonic()
        for thread in threads:
            thread.start()

        deadline = started + 120
        while time.monotonic() < deadline:
            with lock:
                done = served + sum(1 for e in errors if e)
            if done >= total:
                break
            time.sleep(0.05)

        with lock:
            served_now = served
            error_list = [e for e in errors if e]
        elapsed = time.monotonic() - started

        threads_now, fds_now = proc_stats(server.proc.pid)
        release.set()
        for thread in threads:
            thread.join(timeout=60)

        checks.check(not error_list, f"{len(error_list)} 个客户端失败，例如: {error_list[:3]}")
        checks.check(served_now == total, f"成功完成收发: {served_now}/{total}")
        wrong = [
            i for i, got in enumerate(results)
            if got is not None and got != f"{i},{1000 + i}".encode()
        ]
        checks.check(not wrong, f"{len(wrong)} 个回写内容错误，例如 index={wrong[:5]}")
        checks.check(server.alive(), "并发结束后服务端已退出")
        checks.check(threads_now >= total, f"采样时服务端线程数仅 {threads_now}，未达到 {total}")
        checks.check(fds_now >= 1500, f"采样时服务端 fd 数仅 {fds_now}，连接可能未同时保持")

        print(
            f"  1000 并发: 成功 {served_now}/{total}, 耗时 {elapsed:.2f}s, "
            f"服务端峰值线程 {threads_now}, fd {fds_now}"
        )

        try:
            server.sigint()
        except ProcessLookupError:
            pass
        rc = server.wait_exit(20)
        checks.check(rc is not None, "并发结束后服务端未在 20s 内退出")
        checks.check(rc is not None and rc >= 0, f"服务端异常终止 rc={rc}")
        checks.check(
            count_accepted(server.stdout()) >= total,
            f"服务端只 accept 了 {count_accepted(server.stdout())} 条连接",
        )
        checks.finish("1000 并发")
    finally:
        server.cleanup()


# --------------------------------------------------------------------------
# 用例 3：SIGINT 退出顺序
# --------------------------------------------------------------------------

TRACE_LINE = re.compile(r"^(\d+)\s+(\d{2}:\d{2}:\d{2}\.\d+)\s+(.*)$")


def _seconds(stamp: str) -> float:
    hours, minutes, seconds = stamp.split(":")
    return int(hours) * 3600 + int(minutes) * 60 + float(seconds)


def _trace_events(trace_path: Path) -> list[tuple[int, float, str]]:
    events = []
    for line in read_text(trace_path).splitlines():
        match = TRACE_LINE.match(line)
        if match:
            events.append((int(match.group(1)), _seconds(match.group(2)), match.group(3)))
    return events


def _check_trace_ordering(trace_path: Path, checks: Checks) -> None:
    if not trace_path.is_file():
        checks.check(False, f"strace 未生成轨迹文件: {trace_path}")
        return

    events = _trace_events(trace_path)
    worker_exits = [(tid, t) for tid, t, text in events if text.startswith("exit(")]
    main_exits = [(tid, t) for tid, t, text in events if text.startswith("exit_group(")]
    accepts: list[tuple[int, int]] = []
    log_writes: list[tuple[int, float, str]] = []
    for tid, stamp, text in events:
        accept_match = re.match(r"^(?:accept|accept4)\((\d+)<socket:\[(\d+)\]>", text)
        if accept_match:
            accepts.append((int(accept_match.group(1)), int(accept_match.group(2))))
        write_match = re.match(r"^write\(\d+<([^>]*logs/[^>]*)>", text)
        if write_match:
            log_writes.append((tid, stamp, write_match.group(1)))

    checks.check(bool(worker_exits), "strace 中未观察到工作线程 exit")
    checks.check(len(main_exits) == 1, f"strace 中 exit_group 次数为 {len(main_exits)}")

    if worker_exits and main_exits:
        main_tid, main_t = main_exits[0]
        checks.check(
            max(t for _, t in worker_exits) < main_t,
            "主线程 exit_group 早于工作线程 exit（子线程未先关闭）",
        )

        listener = accepts[0] if accepts else None
        listener_close = None
        if listener is not None:
            listen_fd, listen_inode = listener
            for tid, t, text in events:
                match = re.match(r"^close\((\d+)<socket:\[(\d+)\]>\)", text)
                if (
                    match
                    and tid == main_tid
                    and int(match.group(1)) == listen_fd
                    and int(match.group(2)) == listen_inode
                ):
                    listener_close = t
                    break

        checks.check(
            listener_close is not None,
            "strace 中未观察到主线程关闭监听 socket" if accepts else "strace 中未观察到 accept",
        )
        if listener_close is not None:
            first_worker_exit = min(t for _, t in worker_exits)
            checks.check(
                listener_close < first_worker_exit,
                "退出顺序错误：监听 socket 关闭晚于子线程退出，"
                "关闭窗口内仍可完成 TCP 三次握手（要求先禁止新连接）",
            )

    log_by_tid: dict[int, float] = {}
    for tid, t, _ in log_writes:
        log_by_tid[tid] = max(t, log_by_tid.get(tid, 0.0))
    exit_by_tid = dict(worker_exits)
    for tid, last_write in log_by_tid.items():
        if tid in exit_by_tid:
            checks.check(
                last_write < exit_by_tid[tid],
                f"线程 {tid} 的日志写入晚于线程退出（日志未落盘）",
            )


def _probe_new_connection() -> dict[str, object]:
    try:
        sock = socket.create_connection((HOST, PORT), timeout=1.0)
    except OSError as exc:
        return {"connected": False, "served": False, "detail": repr(exc)}
    try:
        sock.settimeout(1.0)
        sock.sendall(make_frame(4500, 500))
        try:
            data = sock.recv(64)
        except socket.timeout:
            data = b""
        return {"connected": True, "served": data == b"4500,500", "detail": data}
    finally:
        sock.close()


def _validate_logs(server: Server, expected: set[tuple[int, int]], checks: Checks) -> None:
    log_dir = server.dir / "logs"
    files = sorted(log_dir.rglob("*.log"))
    checks.check(len(files) == 2, f"退出后日志文件数为 {len(files)}，期望 2（每条连接一个）")
    if not files:
        return

    pattern = re.compile(r"^(\d+): (\d+)\$ (\d+), (\d+)$")
    all_frames: set[tuple[int, int]] = set()
    for path in files:
        raw = path.read_bytes()
        checks.check(raw.endswith(b"\n"), f"{path.name}: 日志末尾缺少换行，可能被截断")
        lines = raw.decode("utf-8", errors="replace").splitlines()
        checks.check(len(lines) == 20, f"{path.name}: 日志行数 {len(lines)}，期望 20")
        numbers = []
        owners = set()
        for line in lines:
            match = pattern.match(line)
            checks.check(match is not None, f"{path.name}: 行格式异常 {line!r}")
            if not match:
                continue
            numbers.append(int(match.group(2)))
            angle, dist = int(match.group(3)), int(match.group(4))
            all_frames.add((angle, dist))
            owners.add(angle // 1000)
        checks.check(numbers == list(range(1, len(lines) + 1)),
                     f"{path.name}: 帧号不连续 {numbers}")
        checks.check(len(owners) == 1, f"{path.name}: 混入了不同连接的帧 {owners}")

    checks.check(all_frames == expected,
                 f"日志中的帧与发送不符: 缺少 {sorted(expected - all_frames)[:5]}, "
                 f"多出 {sorted(all_frames - expected)[:5]}")


def case_shutdown(binary: Path) -> None:
    checks = Checks()
    server = Server(binary, use_strace=True)
    sent: dict[int, list[tuple[int, int]]] = {}
    sockets: list[socket.socket] = []
    try:
        for client_id in range(2):
            frames = []
            sock = connect()
            sockets.append(sock)
            for index in range(20):
                angle = client_id * 1000 + index
                dist = 500 + index
                expected = f"{angle},{dist}".encode()
                sock.sendall(make_frame(angle, dist))
                got = recv_exact(sock, len(expected), 5)
                checks.check(got == expected, f"客户端 {client_id} 第 {index} 帧回写错误")
                frames.append((angle, dist))
            sent[client_id] = frames

        before = count_accepted(server.stdout())
        checks.check(before == 2, f"信号前 accept 数为 {before}，期望 2")

        started = time.monotonic()
        server.sigint()
        time.sleep(0.15)
        probe = _probe_new_connection()
        rc = server.wait_exit(15)
        elapsed = time.monotonic() - started
        after = count_accepted(server.stdout())

        checks.check(rc is not None, "SIGINT 后 15s 内未退出")
        checks.check(rc is not None and rc >= 0, f"进程被信号杀死或异常退出 rc={rc}")
        checks.check(after == before,
                     f"SIGINT 后仍 accept 了新连接（accept 数 {before} -> {after}）")
        checks.check(not probe["served"],
                     f"SIGINT 后新连接仍被服务: {probe!r}")

        expected: set[tuple[int, int]] = set()
        for frames in sent.values():
            expected.update(frames)
        _validate_logs(server, expected, checks)

        if server.use_strace:
            _check_trace_ordering(server.trace_path, checks)
        else:
            print("  跳过 syscall 顺序检查：strace 不可用")

        print(
            f"  SIGINT 后 ≤{elapsed * 1000:.0f}ms 内退出（含 150ms 探测等待）, rc={rc}, "
            f"新连接 {probe!r}, strace={'on' if server.use_strace else 'off'}"
        )
        checks.finish("退出顺序")
    finally:
        for sock in sockets:
            try:
                sock.close()
            except OSError:
                pass
        server.cleanup()


CASES = {
    "echo": case_echo,
    "concurrency": case_concurrency,
    "shutdown": case_shutdown,
}


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", help="radar_host_linux 可执行文件路径")
    parser.add_argument("--case", required=True, choices=sorted(CASES))
    args = parser.parse_args(argv)

    binary = Path(args.binary).resolve()
    if not binary.is_file():
        print(f"FAIL {args.case}: 可执行文件不存在: {binary}")
        return 2

    try:
        CASES[args.case](binary)
    except Failure as exc:
        print(f"FAIL {args.case}: {exc}")
        return 1
    except BaseException as exc:  # noqa: BLE001
        import traceback

        print(f"ERROR {args.case}: {type(exc).__name__}: {exc}")
        traceback.print_exc()
        return 1

    print(f"PASS {args.case}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
