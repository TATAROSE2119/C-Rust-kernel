# 用 GDB 和回溯定位调用者

[返回 M0 验收记录](README.md) · [查看启动时序和结构体布局](boot.md)

## 正常启动时怎么跟到 Rust，再回到 C？

在仓库根目录打开两个终端。第一个终端执行 `make debug`。QEMU 会在执行第一条指令前暂停，等待 GDB 连接，串口暂时没有输出。第二个终端运行以下命令。

```bash
gdb -q build/kernel.elf
```

进入 GDB 后逐行执行。先停在 `kmain`，再停在 `rust_main` 的第一条指令，等 C 自己打印完 `BOOT C` 后再给 `kputs` 设断点。

```gdb
target remote 127.0.0.1:1234
set language c
hbreak *kmain
continue
hbreak *rust_main
continue
x/16bx $rdi
set $after_rust = *(unsigned long *)$rsp
thbreak *$after_rust
thbreak *kputs
continue
x/s $rdi
bt
continue
p/d $eax
set language auto
detach
quit
```

本次复测使用与 `make debug` 相同的镜像和启动参数，将 `-s` 展开为 `-gdb tcp:127.0.0.1:1234`，限定本机连接。四次停靠的[实际输出](logs/gdb.log)如下表所示。

| 顺序 | 停靠位置 | 观察结果 |
| --- | --- | --- |
| 1 | `kmain`，`0xffffffff800010c0` | 与 ELF 入口一致 |
| 2 | `rust_main`，`0xffffffff800011b0` | `$rdi` 指向 [16 字节的 boot_info](boot.md#两边如何读同一份-boot_info) |
| 3 | `kputs`，`0xffffffff80001060` | `x/s $rdi` 显示 `"[INFO] BOOT RUST\n"`，调用者为 Rust 的 `ffi::puts` |
| 4 | `kmain`，`0xffffffff80001153` | `rust_main` 已返回，`$eax` 等于 0。继续执行后串口出现 `FFI OK` |

这里用 `*rust_main` 精确停在函数入口。此时 x86_64 的 `call` 已把返回地址压在栈顶，Rust 的函数序言还没有改变 `$rsp`。读出这个地址就能在返回 C 的第一条指令处停住，即使编译优化让两条语句共用一个源码行号，断点仍然有效。

复测中第一次停到 Rust 时，GDB 报 `No symbol 'unsigned' in current context`。GDB 自动切换到了 Rust 表达式语法，无法解析上面的 C 指针转换。先执行 `set language c` 即可读出返回地址。此时进入 Rust 栈帧会提示语言不匹配，完成检查后用 `set language auto` 恢复。

## 两种 panic 为什么少了一行日志？

在仓库根目录分别运行下面两条命令。每次看到 `System halted.` 后，用 Ctrl+C 退出 QEMU 再运行下一条。

```bash
make run PANIC_TEST=rust
make run PANIC_TEST=c
```

| 镜像 | 最后一条正常日志 | panic 位置 | 触发时机 |
| --- | --- | --- | --- |
| [Rust 测试](logs/panic-rust.log) | `BOOT RUST` | `rust/src/lib.rs:52` | `rust_main` 尚未返回，C 还没有机会检查返回值 |
| [C 测试](logs/panic-c.log) | `FFI OK` | `kernel/kmain.c:41` | C 已确认 Rust 返回 0，然后主动调用 `kpanic` |

C 通过 [kpanic 宏](../../arch/x86_64/include/panic.h) 把文件名和行号传给 `kpanic_c`。Rust 的 [panic handler](../../rust/src/lib.rs) 从 `PanicInfo` 取出位置和消息，通过 [ffi::panic_abort](../../rust/src/ffi.rs) 传给 C。Rust 字符串可能没有结尾的 NUL，因此文件名和原因都同时传递指针与长度。

两条路径最终进入 [kpanic_raw](../../kernel/panic.c)。它关闭中断，输出位置、原因和回溯，然后循环执行 `cli; hlt`。如果打印过程中再次进入 panic，代码只输出 `[nested panic]` 并停机。

## 怎么从地址找到触发 panic 的那一行？

`Location` 给出触发点，回溯还能回答谁调用了它。代码沿 `rbp` 链最多回溯 16 层，以 `kmain` 的栈帧为上界。每层的 `rbp[0]` 指向上一帧，`rbp[1]` 是调用后的返回地址。串口打印前已经减去 1，让地址落回调用指令内。复制日志中的地址即可。

以下命令取自本次复测。重新构建后地址可能变化，反查时要用同一次启动的日志和对应测试目录里的 ELF。

```bash
llvm-addr2line -Cfpe build/panic-rust/kernel.elf \
    0xffffffff8000160b 0xffffffff80001678 0xffffffff800011d2
llvm-addr2line -Cfpe build/panic-c/kernel.elf \
    0xffffffff8000164e 0xffffffff8000122d
```

把 Rust 日志最后三帧从外往里读，就能还原这次调用。

```text
kernel/kmain.c:38     kmain 调用 rust_main(&info)
rust/src/lib.rs:30      rust_main 调用 rust_trigger_test_panic()
rust/src/lib.rs:52        panic!("M0.6 test panic from Rust")
```

C 测试的两帧分别指向 `kernel/panic.c:116` 和 `kernel/kmain.c:41`。第二帧与报告中的 `Location` 一致。当前回溯只覆盖 M0 的单个启动栈，后续切换异常栈时需要重新确定栈边界。
