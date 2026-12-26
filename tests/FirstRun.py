"""Start fresh, isolated copies of the room; drive the real client confirmation flow."""
from contextlib import contextmanager
import hashlib
import os
from pathlib import Path
import re
import shutil
import ssl
import subprocess
import sys
import tempfile
from threading import Timer


@contextmanager
def room(server, work):
    proc = subprocess.Popen([server, "--check-local"], cwd=work, stdin=subprocess.DEVNULL,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    timer = Timer(45, proc.kill)
    timer.start()
    try:
        banner = proc.stdout.readline()
        if b"TCP+UDP 21452" not in banner:
            raise RuntimeError(f"unexpected server startup, exit={proc.poll()}")
        if b"127.0.0.1:21452" not in proc.stdout.readline():
            raise RuntimeError("missing local connection instructions")
        line = proc.stdout.readline().strip()
        if not re.fullmatch(rb"Certificate SHA-256: [a-f0-9]{64}", line):
            raise RuntimeError("missing certificate fingerprint")
        yield line.split()[-1].decode("ascii")
    finally:
        timer.cancel()
        if proc.poll() is None:
            proc.terminate()
        output, log = proc.communicate(timeout=5)
        if b"RCON password (shown once" in output + log:
            raise RuntimeError("password printed to redirected output")


def check(server, probe, example, install=None):
    with tempfile.TemporaryDirectory() as tmp:
        root = install or Path(tmp)
        cfg = root / "server.cfg"
        if not install:
            shutil.copyfile(example, cfg)
        identity = root / "room.pem"
        verifier = root / "rcon.sha256"
        with room(server, root) as shown:
            pem = identity.read_text(encoding="ascii")
            der = ssl.PEM_cert_to_DER_cert(pem.split("-----END CERTIFICATE-----")[0]
                                            + "-----END CERTIFICATE-----")
            if hashlib.sha256(der).hexdigest() != shown:
                raise RuntimeError("server displayed the wrong fingerprint")
            if not re.fullmatch(r"[a-f0-9]{64}", verifier.read_text(encoding="ascii")):
                raise RuntimeError("invalid RCON verifier")
            if os.name != "nt" and any(p.stat().st_mode & 0o077 for p in (identity, verifier)):
                raise RuntimeError("credentials readable by group or others")
            user = str(root / "user")
            env = dict(os.environ, LOCALAPPDATA=user, XDG_CONFIG_HOME=user, HOME=user)
            subprocess.run([probe, shown], cwd=root, check=True, timeout=36, env=env)

        original = [path.read_bytes() for path in (identity, verifier, cfg)]
        with room(server, root) as again:
            if shown != again or original != [p.read_bytes() for p in (identity, verifier, cfg)]:
                raise RuntimeError("restarting replaced room credentials or settings")
        for path in (identity, verifier):
            valid = path.read_bytes()
            path.write_bytes(b"broken")
            result = subprocess.run([server, "--check-local"], cwd=root, capture_output=True, timeout=6)
            if result.returncode != 1 or path.read_bytes() != b"broken":
                raise RuntimeError(f"invalid {path.name} must fail without overwriting it")
            path.write_bytes(valid)
        other = root / "other"
        other.mkdir()
        with room(server, other) as separate:
            if separate == shown or (other / "rcon.sha256").read_bytes() == original[1]:
                raise RuntimeError("two rooms received the same credentials")
            subprocess.run([probe, shown, "--changed"], cwd=root, check=True, timeout=12, env=env)
        verifier.rename(root / "old.sha256")
        with room(server, root) as reset:
            if reset != shown or verifier.read_bytes() == original[1]:
                raise RuntimeError("RCON reset must rotate only the password")
        print("Fresh room, independent credentials, restart and invalid settings passed")


if __name__ == "__main__":
    check(*(Path(name).resolve() for name in sys.argv[1:]))
