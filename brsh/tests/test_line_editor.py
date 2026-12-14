#!/usr/bin/env python3
import fcntl
import os
import pty
import select
import struct
import termios
import time


def read_until(master, output, marker, start=0, timeout=5):
    deadline = time.monotonic() + timeout
    while marker not in output[start:] and time.monotonic() < deadline:
        readable, _, _ = select.select([master], [], [], 0.1)
        if readable:
            try:
                output.extend(os.read(master, 8192))
            except OSError:
                break
    if marker not in output[start:]:
        raise AssertionError(f"esperava {marker!r}; saída recebida: {bytes(output)!r}")


def main():
    binary = os.path.abspath(os.sys.argv[1] if len(os.sys.argv) > 1 else "bin/brsh")
    pid, master = pty.fork()
    if pid == 0:
        fcntl.ioctl(0, termios.TIOCSWINSZ, struct.pack("HHHH", 24, 20, 0, 0))
        os.execv(binary, [binary])

    output = bytearray()
    prompt = b"@(BR)SH > "
    try:
        read_until(master, output, prompt)

        start = len(output)
        os.write(master, b"IMPRIMIR antigo\r")
        read_until(master, output, b"antigo\r\n", start)
        read_until(master, output, prompt, start)

        start = len(output)
        os.write(master, b"IMPRIMIR rascunho\x1b[5~\x1b[D\x1b[6~-novo\r")
        read_until(master, output, b"antigo-novo\r\n", start)
        read_until(master, output, prompt, start)

        start = len(output)
        os.write(master, b"IMPRIMIR 123456789012345\x7f\x1b[6~\r")
        read_until(master, output, b"12345678901234\r\n", start)
        read_until(master, output, prompt, start)

        start = len(output)
        os.write(master, b"SAIR 0\r")
        read_until(master, output, "SAINDO... ATÉ LOGO!".encode(), start)
        _, status = os.waitpid(pid, 0)
        if not os.WIFEXITED(status) or os.WEXITSTATUS(status) != 0:
            raise AssertionError(f"status inesperado do brsh: {status}")
    except Exception:
        try:
            os.kill(pid, 9)
            os.waitpid(pid, 0)
        except ChildProcessError:
            pass
        raise
    finally:
        os.close(master)


if __name__ == "__main__":
    main()
