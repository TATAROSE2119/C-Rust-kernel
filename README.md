# C-Rust-kernel

基于 x86_64、Limine、C 与 Rust 的自研内核。

[开发指南与 M0–M7 任务清单](https://app.notion.com/p/43955856bea68121bf05c27741662694)

M0 已通过验收。运行 `make test STAGE=m0` 可从干净构建复测 C → Rust → C 启动流程。详见 [M0 验收记录、启动流程与调试方法](docs/m0/README.md)。

## 工具链基线

以下为当前开发环境记录。后续升级依赖时，同步更新版本记录并重新验证构建与启动。

| 项目 | 版本 |
| --- | --- |
| 开发系统 | Ubuntu 24.04.4 LTS，x86_64 |
| Clang | 18.1.3（Ubuntu 包版本 `1ubuntu1`） |
| LLD | 18.1.3 |
| GNU Make | 4.3 |
| xorriso | 1.5.6 |
| QEMU | 8.2.2（Debian 包版本 `1:8.2.2+ds-0ubuntu1.20`） |
| GDB | 15.1（Ubuntu 包版本 `15.1-1ubuntu1~24.04.1`） |
| rustc | 1.100.1（`20ddd0171`，2026-11-25） |
| Cargo | 1.100.1（`3acc79c0c`，2026-11-05） |

## Limine 依赖

分别记录引导器工具的版本和协议头文件的提交：

| 项目 | 位置 | 版本或提交 |
| --- | --- | --- |
| Limine 命令行工具 | `third_party/limine/limine` | 12.12.0 |
| Limine 协议头文件 | `third_party/limine-protocol/` | `877c2d4c50e170575f8b8e7fbf7b8fa89b1dc157` |

协议上游：<https://github.com/Limine-Bootloader/limine-protocol>。协议目录使用 Git 子模块，主仓库记录其固定提交。首次检出项目后执行：

```bash
git submodule update --init --recursive
```

检查本地工具版本和协议提交：

```bash
third_party/limine/limine --version
git -C third_party/limine-protocol rev-parse HEAD
```

Limine 二进制压缩包保存在 `third_party/limine-binary.tar.gz`。其下载来源 URL 和上游发行标签待补录，当前文件的 SHA256 为：

```text
c79f417dbda8f431c6907f1306da83205fe4200130d7d5011786d290e860ff40
```

可通过以下命令核对压缩包：

```bash
sha256sum third_party/limine-binary.tar.gz
```

## 启动约定

M0 使用以下固定配置：

| 项目 | 约定 |
| --- | --- |
| 内核架构 | x86_64，高半部内核 |
| 虚拟机 | QEMU，`q35` |
| CPU 数量 | 单核，`-smp 1` |
| 内存 | 256 MiB |
| 固件与引导 | QEMU 默认 BIOS，通过 Limine 从 ISO 引导 |
| 内核 ELF | `build/kernel.elf`，保留调试符号 |
| 启动镜像 | `build/kernel.iso` |
| 日志输出 | COM1 串口，重定向到当前终端 |

ISO 构建完成后，在仓库根目录运行：

```bash
qemu-system-x86_64 \
    -machine q35 \
    -smp 1 \
    -m 256M \
    -boot order=d \
    -cdrom build/kernel.iso \
    -display none \
    -serial stdio \
    -monitor none \
    -no-reboot \
    -no-shutdown
```

## 构建与调试入口

所有命令均在仓库根目录执行。

| 命令 | 行为 |
| --- | --- |
| `make` | 构建 `build/kernel.elf` |
| `make check-elf` | 用 `llvm-readelf` 查看内核入口、加载段与权限 |
| `make iso` | 构建内核并生成 `build/kernel.iso` |
| `make run` | 构建 ISO，启动 QEMU 并将 COM1 输出到终端 |
| `make debug` | 构建 ISO，在启动参数中追加 `-s -S`，等待 GDB 连接 |
| `make test STAGE=m0` | 清理 `build/`，重建 ISO，按顺序检查三条串口标记 |
| `make run PANIC_TEST=c` / `make run PANIC_TEST=rust` | 分别触发 C 或 Rust panic，打印回溯并停机 |

`make debug` 启动后，在另一终端连接 GDB：

```bash
gdb build/kernel.elf -ex 'target remote :1234'
```

M0.2 生成 ELF 后，使用以下命令核对入口、加载段、权限及节到段的映射：

```bash
readelf -h -l -W build/kernel.elf
```
