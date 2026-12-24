# M0 验收记录 · 构建、引导与双语言调试

2026-12-24，M0.1～M0.7 全部通过。QEMU 从 ISO 启动后，Limine 把控制权交给 C。C 把一份启动信息传给 Rust，Rust 校验后调用 C 串口驱动打印日志，最后将返回值交给 C。

## 从干净构建复现

在仓库根目录执行。首次准备环境时，先按[工具链基线](../../README.md#工具链基线)安装工具，再初始化协议子模块和 Rust 裸机目标。

```bash
git submodule update --init --recursive
rustup target add x86_64-unknown-none
make test STAGE=m0
```

`make test` 会先清空 `build/`，包括两份 panic 镜像。需要反查旧日志时，请先保留当次的 ELF。正常启动的[串口记录](logs/boot.log)如下。

```text
[INFO] BOOT C
[INFO] BOOT RUST
[INFO] FFI OK

[M0 TEST] PASS: captured all markers in order.
```

| 看到哪一行 | 到这里已经做了什么 | 缺少这一行时先查哪里 |
| --- | --- | --- |
| `BOOT C` | `kmain` 通过 Limine 版本检查，COM1 回环测试成功 | 在 `kmain` 下断点，再看协议检查和 `init_serial()` 的返回值 |
| `BOOT RUST` | Rust 读到了有效的 magic 和 version，并通过 C 的 `kputs` 打印 | 在 `rust_main` 入口检查 `$rdi` 指向的 16 字节 |
| `FFI OK` | Rust 已返回，C 读到返回值 0 | 看 `$eax`、`FFI FAILED` 或 Rust panic 报告 |

[测试脚本](../../scripts/test_m0.py)启动 QEMU 后最多等待 15 秒，按顺序匹配三个子串，匹配完成就返回 0 并结束 QEMU。超时或提前退出时仍缺标记，脚本返回 1。手动 `make run` 看到三行后，内核停在 `hlt` 循环，可用 Ctrl+C 退出 QEMU。

## 验收依据

| 任务 | 实测结果 | 对应提交或工作区文件 |
| --- | --- | --- |
| M0.1 环境 | 固定工具链、引导器和协议子模块，记录单核启动方式 | `25014bb`、`2dd2dbc` |
| M0.2 引导 | [ELF 入口](logs/elf.log)落在可执行段，四个加载段均按 4 KiB 对齐 | `2dd2dbc`、`3dd1c0e` |
| M0.3 串口 | BIOS 引导 ISO，COM1 输出 `BOOT C` | `2dd2dbc`、`3dd1c0e` |
| M0.4 混合构建 | Rust 静态库链接进内核，GDB 命中 `rust_main` | `fa9e584` |
| M0.5 FFI | 两端布局断言通过，[断点记录](logs/gdb.log)显示 Rust 回调 C，随后返回 0 | `d532314`、`8d7bd74` |
| M0.6 panic | [C](logs/panic-c.log) 和 [Rust](logs/panic-rust.log) 均打印位置、原因和回溯，最后停机 | `b0c993a` |
| M0.7 回归与调试 | 全新构建通过，三组缺标记用例均失败，跨语言断点命中 | [Makefile](../../Makefile)、[test_m0.py](../../scripts/test_m0.py) |

复测基于 `b0c993a` 加上当时工作区的 M0.7 改动。该提交本身还没有 `make debug` 和 `make test`。复测使用 Clang/LLD 18.1.3、Rust/Cargo 1.100.1、Limine 12.12.0、QEMU 8.2.2、GDB 15.1 和 Python 3.12.3。机器为 q35，默认单核，内存 256 MiB，使用 BIOS 引导，串口接标准输出。

## 少一条日志，测试还能通过吗？

在三个独立的临时副本里各删一条打印语句，保留原来的检查和返回值。每次都运行 `make test STAGE=m0`，最后用完整源码复测正常路径。

| 删去的打印 | 剩余标记，按出现顺序排列 | 脚本报告缺失 |
| --- | --- | --- |
| [kmain.c](../../kernel/kmain.c) 中的 `pr_info("BOOT C")` | `BOOT RUST` → `FFI OK` | `BOOT C` |
| [lib.rs](../../rust/src/lib.rs) 中打印 `BOOT RUST` 的 `ffi::puts` | `BOOT C` → `FFI OK` | `BOOT RUST` |
| [kmain.c](../../kernel/kmain.c) 中的 `pr_info("FFI OK")` | `BOOT C` → `BOOT RUST` | `FFI OK` |

[三次失败记录](logs/negative.log)中，Python 均返回 1，外层 GNU Make 均返回 2。正常测试只检查启动到 `FFI OK` 为止。C 的测试 panic 刚好发生在这行之后，所以要单独验证两种 panic。

## 继续阅读

- [从构建到串口输出](boot.md) 记录 ELF 布局、启动时序和 `boot_info` 的逐字节对照。
- [用 GDB 和回溯定位调用者](debug.md) 记录四个断点、两种 panic 和地址反查方法。
- [开发指南与 M0–M7 任务清单](https://app.notion.com/p/43955856bea68121bf05c27741662694) 包含后续阶段的验收要求。
