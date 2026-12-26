"""Exercise the actual master, room process and browser on loopback only."""
import contextlib
import hashlib
import os
from pathlib import Path
import shutil
import socket
import ssl
import struct
import subprocess
import sys
import tempfile
import time

master, server, probe = (str(Path(arg).resolve()) for arg in sys.argv[1:4])
openssl = sys.argv[4] if len(sys.argv) > 4 else "openssl"
with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
    sock.bind(("127.0.0.1", 0))
    port = str(sock.getsockname()[1])
address = "127.0.0.1:" + port


@contextlib.contextmanager
def run(cwd, *command):
    process = subprocess.Popen(command, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    try:
        if not process.stdout.readline():
            raise RuntimeError(f"could not start {command[0]}")
        yield process
    finally:
        process.terminate()
        process.wait(timeout=5)


def check_count(players, tls=None, expected_map="DM1"):
    deadline = time.monotonic() + 15
    while True:
        if tls is not None:
            controls = b"i 0 0 0 -1 0 0 6.75"
            tls.sendall(struct.pack("!I", len(controls)) + controls)
        line = subprocess.check_output([probe, port], text=True, timeout=8).strip()
        if players is None and not line:
            return
        if players is not None and line:
            endpoint, count, capacity, mode, arena, ping = line.split()
            if (endpoint, count, capacity, mode, arena) == (
                    "127.0.0.1:21452", str(players), "8", "DM", expected_map) and int(ping) >= 0:
                print("Browser:", line, flush=True)
                return
        if time.monotonic() >= deadline:
            raise RuntimeError(f"expected {players} players, got {line!r}")
        time.sleep(0.3)


with tempfile.TemporaryDirectory() as root:
    work = Path(root)
    subprocess.run([openssl, "req", "-x509", "-newkey", "rsa:2048", "-nodes",
                    "-keyout", "key.pem", "-out", "cert.pem", "-days", "1",
                    "-subj", "/CN=localhost", "-addext", "subjectAltName=DNS:localhost"],
                   cwd=root, check=True, stderr=subprocess.DEVNULL)
    cert = work / "cert.pem"
    (work / "room.pem").write_bytes(cert.read_bytes() + (work / "key.pem").read_bytes())
    (work / "rcon.sha256").write_text("0" * 64)
    (work / "server.cfg").write_text('sv_name "Directory Test"\nsv_register 1\nsv_map dm1\n'
                                     'sv_port 21451\nmaster_server "127.0.0.1:21453"\n')
    with run(root, master, "--bind", address):
        check_count(None)
        (work / "bad.cfg").write_text("# deliberate error\nsv_port 70000\n")
        bad = subprocess.run([server, "--check-local", "--config", "bad.cfg"], cwd=root,
                             capture_output=True, timeout=5)
        if bad.returncode != 2 or b"line 2" not in bad.stderr:
            raise RuntimeError("invalid config was not rejected at line 2")
        with run(root, server, "--check-local", "--master", address) as game:
            check_count(0)
            context = ssl.create_default_context(cafile=str(cert))
            with socket.create_connection(("127.0.0.1", 21452), timeout=5) as raw:
                with context.wrap_socket(raw, server_hostname="localhost") as tls:
                    with tls.makefile("rb") as stream:
                        size, = struct.unpack("!I", stream.read(4))
                        if stream.read(size) != b"hello 1 Directory Test":
                            raise RuntimeError("game handshake failed")
                        # Keep the player's slot alive across a registration refresh.
                        check_count(1, tls)
            check_count(0)
            time.sleep(0.25)
            if len(sys.argv) > 5:
                transport = str(Path(sys.argv[5]).resolve())
                env = dict(os.environ, LOCALAPPDATA=root, XDG_CONFIG_HOME=root)
                trusted = work / "Tee3D" / "trusted"
                trusted.mkdir(parents=True)
                pin = trusted / "127.0.0.1_21452.sha256"
                der = ssl.PEM_cert_to_DER_cert(cert.read_text())
                pin.write_text(hashlib.sha256(der).hexdigest())
                subprocess.run([transport], cwd=root, env=env, check=True, timeout=15)
                pin.write_text("0" * 64)
                subprocess.run([transport, "--reject"], cwd=root, env=env, check=True, timeout=10)
        log = game.stderr.read()
        for event in [b"event=start", b"event=map_loaded map=DM1", b"event=join player=1",
                      b"event=leave player=1"]:
            if event not in log:
                raise RuntimeError(f"missing room log event {event!r}")
        # Exercise restart and explicit config path. Confirm the existing
        # registration gets updated, not duplicated or silently reused.
        (work / "restart.cfg").write_text('sv_map baseplate\nsv_register 0\n')
        with run(root, server, "--check-local", "--config", "restart.cfg", "--master", address):
            check_count(0, expected_map="Baseplate")
        # Install the same binary in a separate directory, leaving release
        # resources untouched. The working directory still contains no maps.
        install = work / "custom"
        maps = install / "resources" / "maps"
        maps.mkdir(parents=True)
        custom = shutil.copy(server, install)
        for name in ("baseplate.map", "dm1.map"):
            shutil.copy(Path(server).parent / "resources" / "maps" / name, maps)
        (work / "restart.cfg").write_text("sv_map Courtyard\n")
        args = [custom, "--check-local", "--config", "restart.cfg", "--master", address]
        fixture = Path(__file__).parent / "fixtures" / "maps" / "courtyard.map"
        def expect_map_error(error):
            failure = subprocess.run(args, cwd=root, capture_output=True, timeout=5)
            if failure.returncode != 2 or error not in failure.stderr:
                raise RuntimeError(f"expected {error!r}: {failure.stderr!r}")

        expect_map_error(b"Unknown sv_map")
        damaged = bytearray(fixture.read_bytes())
        damaged[-1] ^= 1
        (maps / fixture.name).write_bytes(damaged)
        expect_map_error(b"courtyard.map: map checksum mismatch")
        shutil.copy(fixture, maps)
        with run(root, *args):
            check_count(0, expected_map="Courtyard")
        print("Room stopped; waiting for the 35-second lease to expire.", flush=True)
        time.sleep(35)
        check_count(None)
    if subprocess.run([probe, port], timeout=8).returncode != 3:
        raise RuntimeError("offline master was not reported as unavailable")
    print("Directory integration passed.", flush=True)
