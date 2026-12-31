"""Check first start, TLS lobby and persistence without exposing a public server."""
import hashlib
from pathlib import Path
import socket
import ssl
import subprocess
import sys
import tempfile
import time


def check(binary, root, port):
    with subprocess.Popen([binary, "--check-local", "--port", str(port)], cwd=root,
                          stdout=subprocess.PIPE, text=True) as server:
        try:
            deadline = time.monotonic() + 8
            while True:
                try:
                    sock = socket.create_connection(("127.0.0.1", port), timeout=2)
                    break
                except ConnectionRefusedError:
                    if server.poll() is not None or time.monotonic() >= deadline:
                        raise
                    time.sleep(.05)
            cert = root / "ninslash/room.pem"
            context = ssl.create_default_context(cafile=str(cert))
            context.check_hostname = False
            with sock, context.wrap_socket(sock, server_hostname="rooms1.tee3d.invalid") as tls:
                digest = hashlib.sha256(tls.getpeercert(binary_form=True)).hexdigest()
                with tls.makefile("rb") as stream:
                    assert stream.read(10) == b"\x00\x00\x00\x06rooms1"
        finally:
            server.terminate()
            stdout, _ = server.communicate(timeout=3)
        assert digest in stdout and "RCON password (" not in stdout
        assert not (root / "room.pem").exists() and not (root / "rcon.sha256").exists()
        return digest, (root / "ninslash/rcon.sha256").read_bytes()


if __name__ == "__main__":
    binary = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for value in ("0", "65536", "1x"):
            assert subprocess.run([binary, "--port", value], cwd=root, timeout=2).returncode == 1
        assert not (root / "ninslash").exists()
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        initial = check(binary, root, port)
        assert len(initial[1]) == 64
        assert check(binary, root, port) == initial
