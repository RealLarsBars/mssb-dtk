#!/usr/bin/env python3
"""Lets a build with ONLINE_TEST in Dolphin play against a Wii (or another Dolphin) on the home network.

    python online_helper.py [--ip THIS_PC'S_ADDRESS] [--pid DOLPHIN'S_PROCESS]

On a Wii the kernel of Nintendont passes what the game asks for on to the network. In Dolphin this program does: it finds
the game's netHost (src/main/mods/net_sockets.c) in Dolphin's memory, and does the same with a socket of this computer.
It reads and writes nothing else in Dolphin, and only talks to port 29317 of the home network.
"""

import argparse
import collections
import os
import socket
import struct
import subprocess
import sys
import time

GAME_ID = b"GYQEMD"
MAGIC = b"ONLINETESTHOST1\0"
MEMORY = 0x1800000
# Host: magic, isThere, kept, two words, then Shared: asked and answered (64 bytes each) and the slots
THERE, KEPT, SHARED = 0x10, 0x14, 0x20
ANSWERED, SLOTS = SHARED + 0x40, SHARED + 0x80
SLOT_BYTES = 0x20
SLOT_COUNT = 8
BIND, CLOSE, RECEIVE, SEND, SOCKET, GET_OPTION, STARTUP = 0x02, 0x03, 0x0C, 0x0D, 0x0F, 0x1C, 0x26
FAILED = -1
WINDOWS = sys.platform == "win32"

if WINDOWS:
    import ctypes
    from ctypes import wintypes

    kernel = ctypes.WinDLL("kernel32", use_last_error=True)
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    for function in (kernel.ReadProcessMemory, kernel.WriteProcessMemory):
        function.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                             ctypes.POINTER(ctypes.c_size_t)]

    class Region(ctypes.Structure):
        _fields_ = [("base", ctypes.c_void_p), ("allocation", ctypes.c_void_p), ("allocationProtect", wintypes.DWORD),
                    ("partition", wintypes.WORD), ("size", ctypes.c_size_t), ("state", wintypes.DWORD),
                    ("protect", wintypes.DWORD), ("type", wintypes.DWORD)]

    kernel.VirtualQueryEx.restype = ctypes.c_size_t
    kernel.VirtualQueryEx.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.POINTER(Region), ctypes.c_size_t]

    def find_dolphins():
        text = subprocess.run(["tasklist", "/fo", "csv", "/nh"], capture_output=True, text=True).stdout
        rows = [line.strip('"').split('","') for line in text.splitlines()]
        return [int(row[1]) for row in rows if len(row) > 1 and "dolphin" in row[0].lower()]

    class Process:
        def __init__(self, pid):
            # Query, read, write
            self.handle = kernel.OpenProcess(0x0400 | 0x0010 | 0x0020 | 0x0008, False, pid)
            if not self.handle:
                raise OSError("can't open Dolphin")

        def get_regions(self):
            region, at = Region(), 0
            while kernel.VirtualQueryEx(self.handle, at, ctypes.byref(region), ctypes.sizeof(region)):
                base = region.base or 0
                if region.state == 0x1000 and region.type == 0x40000 and region.size >= MEMORY:  # in use, and mapped
                    yield base
                at = base + region.size

        def read(self, at, size):
            buffer, done = ctypes.create_string_buffer(size), ctypes.c_size_t()
            if not kernel.ReadProcessMemory(self.handle, at, buffer, size, ctypes.byref(done)):
                raise OSError("can't read Dolphin")
            return buffer.raw

        def write(self, at, data):
            done = ctypes.c_size_t()
            if not kernel.WriteProcessMemory(self.handle, at, bytes(data), len(data), ctypes.byref(done)):
                raise OSError("can't write Dolphin")

        def close(self):
            kernel.CloseHandle(self.handle)
else:
    def find_dolphins():
        found = subprocess.run(["pgrep", "-f", "^[^ ]*dolphin-emu"], capture_output=True, text=True).stdout
        return [int(pid) for pid in found.split()]

    class Process:
        def __init__(self, pid):
            self.pid = pid
            self.file = os.open(f"/proc/{pid}/mem", os.O_RDWR)

        def get_regions(self):
            with open(f"/proc/{self.pid}/maps") as maps:
                for line in maps:
                    start, end = (int(x, 16) for x in line.split()[0].split("-"))
                    if "rw-s" in line and end - start >= MEMORY:
                        yield start

        def read(self, at, size):
            data = os.pread(self.file, size, at)
            if len(data) != size:
                raise OSError("can't read Dolphin")
            return data

        def write(self, at, data):
            os.pwrite(self.file, data, at)

        def close(self):
            os.close(self.file)


class Game:
    """The memory of a Dolphin in which the game runs."""

    def __init__(self, process, base, host):
        self.process, self.base, self.host = process, base, host

    def read(self, offset, size):
        return self.process.read(self.host + offset, size)

    def write(self, offset, data):
        self.process.write(self.host + offset, data)

    def translate(self, address, size):
        offset = address & 0x1FFFFFF
        if offset + size > MEMORY:
            raise ValueError("an address outside the game's memory")
        return self.base + offset


def find_game(pids):
    for pid in pids:
        try:
            process = Process(pid)
        except OSError:
            continue
        try:
            for base in process.get_regions():
                if process.read(base, 6) == GAME_ID:
                    at = process.read(base, MEMORY).find(MAGIC)
                    if at >= 0:
                        return Game(process, base, base + at)
        except OSError:
            pass
        process.close()
    return None


def get_own_address():
    """The address of the network that the internet is on. Connecting a UDP socket sends nothing."""
    probe = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        probe.connect(("192.0.2.1", 9))
        return probe.getsockname()[0]
    finally:
        probe.close()


def get_broadcast(ip):
    return "127.255.255.255" if ip.startswith("127.") else ip.rsplit(".", 1)[0] + ".255"


def to_number(ip):
    return struct.unpack(">I", socket.inet_aton(ip))[0]


class Network:
    def __init__(self, ip):
        self.ip, self.broadcast = ip, get_broadcast(ip)
        self.sockets = []
        self.inbox = collections.deque(maxlen=64)
        self.sent = self.received = 0

    def open(self, port):
        self.close()
        addresses = [self.ip]
        if not WINDOWS:  # there, a socket with an address of its own doesn't get what goes to everyone
            addresses += [self.broadcast, "255.255.255.255"]
        for address in addresses:
            one = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            one.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
            if WINDOWS:
                try:
                    one.ioctl(0x9800000C, False)  # an answer "nobody is there" isn't an error of this socket
                except (OSError, ValueError):
                    pass
            else:
                one.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            one.setblocking(False)
            self.sockets.append(one)
            one.bind((address, port))

    def close(self):
        for one in self.sockets:
            one.close()
        self.sockets = []
        self.inbox.clear()

    def send(self, address, port, data):
        self.sockets[0].sendto(data, (address, port))
        self.sent += 1

    def update(self):
        for one in self.sockets:
            while True:
                try:
                    data, sender = one.recvfrom(2048)
                except OSError:
                    break
                if sender[0] != self.ip:
                    self.inbox.append((data, sender))
                    self.received += 1


class Kernel:
    """Nintendont's part, for one run of the game."""

    def __init__(self, game, network, kept):
        self.game, self.network, self.kept = game, network, kept
        self.answered = [0] * SLOT_COUNT
        self.receiving = None

    def update(self):
        """False when the game has to be looked for again."""
        game = self.game
        head = game.read(0, SHARED + SLOT_COUNT)
        if head[:16] != MAGIC:
            return False
        is_there, kept = struct.unpack_from(">2I", head, THERE)
        if not is_there:  # it just started
            self.network.close()
            self.answered = [0] * SLOT_COUNT
            self.receiving = None
            game.write(ANSWERED, bytes(0x40))
            game.write(KEPT, struct.pack(">I", self.kept))
            game.write(THERE, struct.pack(">I", 1))
            print("The game is running. Hold Z while it starts, or X+Y+START on its main menu.", flush=True)
            return True
        self.kept = kept
        asked = head[SHARED:]
        is_changed = False
        for slot in range(SLOT_COUNT):
            command = asked[slot]
            if command == 0:
                if self.answered[slot]:
                    self.answered[slot] = 0
                    is_changed = True
            elif not self.answered[slot]:
                self.answered[slot] = command
                # Before the command: once that is finished, the game soon asks for the next one in the same slot, and
                # has to see this answer go first
                game.write(ANSWERED, bytes(self.answered))
                self.start(slot, command)
        if is_changed:
            game.write(ANSWERED, bytes(self.answered))
        self.network.update()
        self.give()
        return True

    def finish(self, slot, result):
        at = SLOTS + slot * SLOT_BYTES + 24
        self.game.write(at + 4, struct.pack(">i", result))
        self.game.write(at, bytes(4))  # not busy any more: the last thing, as the game waits for it

    def start(self, slot, command):
        words = struct.unpack(">6I", self.game.read(SLOTS + slot * SLOT_BYTES, 24))
        network = self.network
        result = 0
        try:
            if command == RECEIVE:
                self.receiving = slot, words
                return
            if command == SEND:
                data = self.game.process.read(self.game.translate(words[1], words[2]), words[2])
                if not network.sockets:  # this program was started again in the middle of it
                    network.open(words[4] & 0xFFFF)
                network.send(socket.inet_ntoa(struct.pack(">I", words[5])), words[4] & 0xFFFF, data)
                result = len(data)
            elif command == GET_OPTION:
                answer = struct.pack(">3I", to_number(network.ip), 0xFFFFFF00, to_number(network.broadcast))
                self.game.process.write(self.game.translate(words[1], words[2]), answer[:words[2]])
            elif command == SOCKET:
                result = 5
            elif command == BIND:
                network.open(words[1] & 0xFFFF)
                print(f"Online as {network.ip}", flush=True)
            elif command == CLOSE:
                network.close()
                if self.receiving is not None:
                    self.finish(self.receiving[0], FAILED)
                    self.receiving = None
                print(f"Offline. Sent {network.sent}, received {network.received}", flush=True)
            elif command != STARTUP:
                result = FAILED
        except (OSError, IndexError) as error:
            print(f"Command {command:#x} failed: {error}", flush=True)
            result = FAILED
        self.finish(slot, result)

    def give(self):
        if self.receiving is None or not self.network.inbox:
            return
        slot, words = self.receiving
        data, (address, port) = self.network.inbox.popleft()
        data = data[:words[2]]
        self.receiving = None
        self.game.process.write(self.game.translate(words[1], words[2]), data)
        self.game.write(SLOTS + slot * SLOT_BYTES + 16, struct.pack(">2I", 0x08020000 | port, to_number(address)))
        self.finish(slot, len(data))


def main():
    parser = argparse.ArgumentParser(description="Online play for the game in Dolphin. Keep this open while playing.")
    parser.add_argument("--ip", help="this computer's address on the home network, if the one it finds is wrong")
    parser.add_argument("--pid", type=int, help="Dolphin's process, if more than one is open")
    options = parser.parse_args()
    network = Network(options.ip or get_own_address())
    if WINDOWS:
        ctypes.WinDLL("winmm").timeBeginPeriod(1)  # or each sleep takes 16 ms
    print(f"This PC is {network.ip}. Waiting for the game in Dolphin. Keep this window open.", flush=True)
    kept = 0
    while True:
        game = find_game([options.pid] if options.pid else find_dolphins())
        if game is None:
            time.sleep(0.25)
            continue
        kernel_part = Kernel(game, network, kept)
        try:
            while kernel_part.update():
                time.sleep(0.0005)
        except (OSError, ValueError) as error:
            print(f"Lost the game: {error}", flush=True)
        kept = kernel_part.kept
        network.close()
        game.process.close()


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
