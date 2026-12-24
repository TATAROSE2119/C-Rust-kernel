#!/usr/bin/env python3
import os
import select
import subprocess
import sys
import time

EXPECTED = ["BOOT C", "BOOT RUST", "FFI OK"]
TIMEOUT_SEC = 15.0


def check_in_order(text: str, markers: list[str]) -> list[str]:
    pos = 0
    missing = []
    for marker in markers:
        idx = text.find(marker, pos)
        if idx == -1:
            missing.append(marker)
        else:
            pos = idx + len(marker)
    return missing


def main() -> int:
    qemu = sys.argv[1] if len(sys.argv) > 1 else "qemu-system-x86_64"
    iso = sys.argv[2] if len(sys.argv) > 2 else "build/kernel.iso"

    cmd = [
        qemu,
        "-machine", "q35",
        "-m", "256M",
        "-cdrom", iso,
        "-serial", "stdio",
        "-monitor", "none",
        "-display", "none",
        "-no-reboot",
        "-no-shutdown",
    ]

    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
    )

    assert proc.stdout is not None
    fd = proc.stdout.fileno()
    captured = ""
    deadline = time.monotonic() + TIMEOUT_SEC

    try:
        while time.monotonic() < deadline:
            remaining = max(0.0, deadline - time.monotonic())
            ready, _, _ = select.select([fd], [], [], min(0.2, remaining))
            if ready:
                chunk = os.read(fd, 4096)
                if not chunk:
                    break
                text = chunk.decode("utf-8", errors="replace")
                captured += text
                sys.stdout.write(text)
                sys.stdout.flush()

                if not check_in_order(captured, EXPECTED):
                    print("\n[M0 TEST] PASS: captured all markers in order.")
                    return 0
            elif proc.poll() is not None:
                break
    finally:
        if proc.poll() is None:
            proc.terminate()
            try:
                proc.wait(timeout=2.0)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()

    missing = check_in_order(captured, EXPECTED)
    print(f"\n[M0 TEST] FAIL: missing or out-of-order markers: {missing}")
    return 1


if __name__ == "__main__":
    sys.exit(main())