# 从构建到串口输出

[返回 M0 验收记录](README.md)

## C 和 Rust 在哪里汇合？

[Makefile](../../Makefile) 分别调用 Clang 和 Cargo。两边在 LLD 链接时汇合，生成同一个带调试符号的 ELF。调试时 GDB 打开这份 ELF，QEMU 则从包含它的 ISO 启动。

```mermaid
flowchart TD
    C["C 源码"] -->|Clang| OBJ["目标文件 .o"]
    RS["Rust 源码"] -->|Cargo| LIB["libkernel_rust.a"]
    OBJ --> LD["ld.lld"]
    LIB --> LD
    SCRIPT["arch/x86_64/linker.ld"] --> LD
    LD --> ELF["build/kernel.elf"]
    ELF --> GDB["GDB 读取符号和行号"]
    ELF --> ISO["xorriso 打包，limine-host 安装 BIOS 引导代码"]
    BOOT["limine.conf 和引导文件"] --> ISO
    ISO --> QEMU["QEMU 启动 build/kernel.iso"]
```

C 使用 `-ffreestanding`、`-mcmodel=kernel` 和 `-mno-red-zone`，禁用 x87、MMX 和 SSE。Rust 以 `x86_64-unknown-none` 为目标，使用 `#![no_std]`，按 [Cargo.toml](../../rust/Cargo.toml) 生成 `staticlib`，panic 策略为 `abort`。两端都保留帧指针，Rust 的编译选项见 [.cargo/config.toml](../../.cargo/config.toml)。

## 第一条指令在哪一页？

```bash
make check-elf
llvm-nm -n build/kernel.elf
```

[limine.conf](../../arch/x86_64/boot/limine.conf) 指向镜像内的 `/boot/kernel.elf`。[链接脚本](../../arch/x86_64/linker.ld) 用 `ENTRY(kmain)` 指定入口。对照[本次 ELF 输出](logs/elf.log)和符号表，入口与 `kmain` 都是 `0xffffffff800010c0`，落在第二个加载段内，距 `.text` 起点 `0xc0` 字节。

```text
正常镜像的虚拟地址由低到高排列，每行对应一个 PT_LOAD

起始地址             权限   内存长度    内容
0xffffffff80000000   RW     0x050      .limine_requests
0xffffffff80001000   R E    0x20f      .text
  0xffffffff800010c0                   └─ kmain
0xffffffff80002000   R      0x058      .rodata
0xffffffff80003000   RW     0x008      .bss
```

- [Limine 请求](../../arch/x86_64/boot/limine_requests.c)包含起始标记、Base Revision 6 和结束标记。`KEEP` 让链接器在启用 `--gc-sections` 时仍保留它们，RW 权限允许引导器回填结果。
- 四段按 4 KiB 对齐，只有代码段可执行。本次最后一段只有 `.bss`，文件长度为 0，加载时需要 8 字节清零空间，符号表中对应 `stack_top`。
- 图中是 ELF 虚拟地址。M0 还没有读取物理内存图，也没有建立 MMIO 或 DMA 映射。COM1 使用端口 I/O，基址为 `0x3f8`。

## 打印 BOOT RUST 时，CPU 已经回到 C 了吗？

打印字符时已经进入 C 的 `kputs`，此时 `rust_main` 还在调用栈上。等它返回 0，`kmain` 才能打印 `FFI OK`。[GDB 调用栈](logs/gdb.log)中可以同时看到这三层函数。

```mermaid
sequenceDiagram
    participant L as Limine
    participant C as C · kmain
    participant R as Rust · rust_main
    participant S as C · 串口驱动
    L->>C: 跳到 ELF 入口
    C->>C: 检查协议版本，记录启动栈上界
    C->>S: init_serial，回环读回 0xAE
    C->>S: pr_info 输出 BOOT C
    C->>R: rust_main(&info)
    R->>R: 检查指针、magic 和 version
    R->>S: ffi::puts 调用 kputs 输出 BOOT RUST
    S-->>R: 字符串已读完
    R-->>C: 返回 0
    C->>S: pr_info 输出 FFI OK
    C->>C: hcf 循环执行 hlt
```

整个过程运行在同一个启动栈上。[kmain](../../kernel/kmain.c) 持有局部变量 `info`，调用期间 Rust 只读借用它。[rust_main](../../rust/src/lib.rs) 遇到空指针返回 `-1`，magic 或 version 不匹配时输出 `Invalid boot info` 并返回 `-2`。C 收到非零值会打印 `FFI FAILED`。

## 两边如何读同一份 boot_info？

[C 定义](../../include/kernel/ffi.h)和 [Rust 定义](../../rust/src/ffi.rs)都在编译时检查大小、对齐和字段偏移。Rust 使用 `#[repr(C)]`，整个结构体占 16 字节，按 8 字节对齐。下表按 x86_64 小端顺序列出在 `rust_main` 入口读到的字节。

| 字节偏移 | 字段 | 内存中的字节 | 解读结果 |
| --- | --- | --- | --- |
| 0–7 | `magic` | `30 53 4f 54 53 55 52 43` | `0x43525553544F5330` |
| 8–11 | `version` | `01 00 00 00` | 1 |
| 12–13 | `flag` | `00 00` | 0 |
| 14 | `abi_major` | `00` | 0 |
| 15 | `abi_minor` | `05` | 5 |

最后三个字段随结构体传入，当前 Rust 校验只读取前两个字段。改布局时需要同时更新两端断言，并重新构建。当前 Makefile 没有追踪 C 头文件依赖，单改头文件后可用 `make test STAGE=m0` 触发全量重编。

## 对照 Linux 7.0.9 的日志路径

本项目的 [pr_info](../../arch/x86_64/include/log.h) 按编译时日志级别过滤消息，再由 [write_serial](../../drivers/serial/serial.c) 轮询发送寄存器。串口尚未初始化时，这条路径没有地方保存早期日志。

Linux 7.0.9 的 `Documentation/core-api/printk-basics.rst` 介绍了另一种处理方式。内核将消息写入环形日志缓冲区，控制台再按日志级别决定显示哪些消息，用户态还可以用 `dmesg` 回看。进入 M1 后，如果每次时钟中断都同步写串口，等待发送的时间也会算进中断处理时间。验证 tick 时适合先累计次数，再低频输出。
