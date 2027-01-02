"""Keep this open while you test. It finds the 3DS in your home network, copies the test's logs to the logs folder,
and sends the app in this folder to the 3DS if that one is another version. The app has to be open on the 3DS, before a
match or after it. Close the window to stop.
"""

import re
import socket
import struct
import sys
import time
import zlib
from pathlib import Path

PORT = 29318
HERE = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(__file__).resolve().parent
KEY = (Path(__file__).resolve().parent / "key.txt").read_text().strip()
BROADCAST = sys.argv[2] if len(sys.argv) > 2 else None
APPS = {"baseball-graphics-test", "baseball-speed-test"}


def say(text):
    line = f"{time.strftime('%H:%M:%S')}  {text}"
    print(line, flush=True)
    (HERE / "logs").mkdir(exist_ok=True)
    with open(HERE / "logs/helper.txt", "a", encoding="utf-8") as file:
        file.write(time.strftime("%Y-%m-%d ") + line + "\n")


def addresses():
    """This PC's own addresses, as a broadcast goes out through only one of them."""
    try:
        found = {a[4][0] for a in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET)}
    except OSError:
        found = set()
    return sorted(found | {"0.0.0.0"})


def find():
    """The address of a 3DS that waits, or None."""
    callers = []
    try:
        for address in addresses():
            try:
                caller = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
                caller.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
                caller.bind((address, 0))
                caller.setblocking(False)
                callers.append(caller)
                targets = [BROADCAST] if BROADCAST else ["255.255.255.255"]
                if not BROADCAST and address != "0.0.0.0":
                    targets.append(address.rsplit(".", 1)[0] + ".255")
                for target in targets:
                    caller.sendto(b"MSSB3DS?", (target, PORT))
            except OSError:
                continue
        end = time.time() + 1
        while time.time() < end:
            for caller in callers:
                try:
                    data, who = caller.recvfrom(64)
                except OSError:
                    continue
                if data == b"MSSB3DS!":
                    return who[0]
            time.sleep(0.05)
    finally:
        for caller in callers:
            caller.close()
    return None


def get(link, size):
    data = bytearray()
    while len(data) < size:
        part = link.recv(min(65536, size - len(data)))
        if not part:
            raise OSError("the 3DS stopped talking")
        data += part
    return bytes(data)


def get_line(link):
    line = bytearray()
    while not line.endswith(b"\n"):
        line += get(link, 1)
    return line.decode("utf-8", "replace").rstrip("\n")


def build_of(data):
    found = re.search(rb"MSSB3DS-BUILD:([0-9a-f]{6,15})\0", data)
    return found.group(1).decode() if found else None


def same_end(old, new):
    """How many bytes at the end are the same."""
    low, high = 0, min(len(old), len(new))
    while low < high:
        middle = (low + high + 1) // 2
        if old[-middle:] == new[-middle:]:
            low = middle
        else:
            high = middle - 1
    return low


def fetch_logs(link, app):
    folder = HERE / "logs" / app
    folder.mkdir(parents=True, exist_ok=True)
    link.sendall(b"L")
    names = []
    while line := get_line(link):
        size, path = line.split(" ", 1)
        names.append((int(size), path))
    for size, path in names:
        name = re.sub(r"[^A-Za-z0-9._-]", "_", path.rsplit("/", 1)[-1])
        to = folder / name
        if name.startswith(".") or size > 50_000_000 or (to.exists() and to.stat().st_size == size) or not 0 < len(path.encode()) < 256:
            continue
        link.sendall(b"G" + bytes([len(path.encode())]) + path.encode())
        size = struct.unpack("<I", get(link, 4))[0]
        to.write_bytes(get(link, size))
        say(f"Got {name} ({size / 1024:.0f} KB)")


def send_app(link, app, build):
    """True if a new version went there."""
    file = HERE / f"{app}.3dsx"
    if not file.exists():
        return False
    new = file.read_bytes()
    now = build_of(new)
    # A file that is still being copied here isn't whole yet
    if now is None or new[:4] != b"3DSX" or time.time() - file.stat().st_mtime < 5:
        return False
    sent = HERE / "sent"
    sent.mkdir(exist_ok=True)
    if now == build:  # kept, so that the next time only what differs has to go there
        kept = sent / f"{app}-{now}.3dsx"
        if not kept.exists():
            kept.write_bytes(new)
        return False
    old = sent / f"{app}-{build}.3dsx"
    same = same_end(old.read_bytes(), new) if old.exists() else 0
    (sent / f"{app}-{now}.3dsx").write_bytes(new)
    say(f"Sending the new version ({(len(new) - same) / 1e6:.1f} MB)...")
    began = time.time()
    link.settimeout(60)
    link.sendall(b"P" + struct.pack("<3I", len(new), zlib.crc32(new), same) + new[:len(new) - same])
    while (answer := struct.unpack("<I", get(link, 4))[0]) == 2:
        pass
    if answer:
        say("The 3DS couldn't save it. The old version is still there.")
        old.unlink(missing_ok=True)  # the whole file the next time
        return False
    for other in sent.glob(f"{app}-*.3dsx"):
        if other.name != f"{app}-{now}.3dsx":
            other.unlink()
    say(f"The 3DS has the new version after {time.time() - began:.0f} s. It starts by itself, or from the Homebrew Launcher.")
    return True


def visit(address):
    with socket.create_connection((address, PORT), timeout=10) as link:
        link.sendall(KEY.encode().ljust(32, b"\0"))
        head = get(link, 64).decode("ascii", "replace")
        app, version, build = head[:32].strip(), head[32:48].strip(), head[48:].strip()
        if app not in APPS:
            return None
        fetch_logs(link, app)
        if not send_app(link, app, build):
            link.sendall(b"Q")
        return app, version


def main():
    say("Waiting for the 3DS. Leave this window open, and open the test on the 3DS.")
    last, failed = None, 0
    while True:
        address = find()
        if address is None:
            last = None
            time.sleep(1)
            continue
        try:
            seen = visit(address)
            if seen and seen != last:
                say(f"The 3DS is here: {seen[0]}, version {seen[1]}")
            last, failed = seen, 0
        except (OSError, ValueError, struct.error) as error:
            failed += 1
            if failed in (1, 20):
                say(f"Lost the 3DS: {error}")
        time.sleep(2)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
