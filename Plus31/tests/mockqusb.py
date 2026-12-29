#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# 2026-12-28  Added a loopback-only QUsb2Snes simulator for the sd2snes+ 3.1
# practice-state changes to Savestate2snes. See ../License-GPL3.txt. No warranty.
"""Test double, not a device bridge. All game and state bytes are synthetic.

Run with Python 3.10+ and websockets 16. Example:
    python tests/mockqusb.py --port 23177 --scenario ok --log trace.jsonl

Use a fresh process for each case. Memory survives reconnects within a case.
See ludufre/sd2snes tag v3.1, src/{netblk,memmap,savestate,snes}.h, and
Skarsnik/QUsb2snes core/{wsservercommands,websocketclient}.cpp.
"""

import argparse
import asyncio
import hashlib
import json
import struct
import zlib
from contextlib import nullcontext

from websockets.asyncio.server import serve
from websockets.exceptions import ConnectionClosed


DEVICE = "SD2SNES COM3"
NB = 0xFF41C0
BASE, SIZE = 0xF00000, 0x50000
SCENARIOS = (
    "cooldown", "bad-state", "overlay-after-put", "sram-after-put", "long-path",
    "sd-size", "sd-short", "sd-change", "sd-foreign", "nonascii", "menu-mismatch", "late-overlay",
    "ok", "flags-crc", "menu", "overlay", "menu-enabled", "wrong-rom",
    "rom-changed", "no-slot", "wrong-slot", "stale-slot", "busy", "slot-busy",
    "invalid-fw", "bad-abi", "bad-magic", "patched", "hardcore", "linkplay",
    "no-event", "no-hook", "no-states", "no-slots", "no-device", "two-devices",
    "cut-read", "cut-write", "corrupt", "menu-after-put", "slot-after-put",
    "rom-after-put", "ff-read", "state-b", "seq-after-put",
    "super-fx", "sa1", "sram-after-save", "stale-event", "second-read-changed",
)


class Cartridge:
    def __init__(self, scenario, log):
        self.scenario, self.log = scenario, log
        self.wrote = self.faulted = False
        self.state_reads = self.file_reads = 0
        self.version = "3.0.1" if scenario == "invalid-fw" else "3.1"
        self.path = "/Other.smc" if scenario == "wrong-rom" else "/MW.smc"
        if scenario == "long-path":
            self.path = "/" + "a"*108 + "/MW.smc"
        if scenario == "nonascii":
            self.path = "/練習.smc"
        self.devices = [DEVICE]
        if scenario == "no-device":
            self.devices.clear()
        elif scenario == "two-devices":
            self.devices.append("SD2SNES COM4")

        self.cmd = bytearray(0x10000)
        self.cmd[0x2BC0:0x2BC8] = bytes([0x53, 0xAC, 3, int(scenario != "no-hook"), 1, 0, 0, 0])
        m = self.mem = bytearray(1 << 24)
        # A synthetic, headerless 1 MiB LoROM with a consistent checksum.
        h = 0x7FC0
        m[h:h+21] = b"MARIO & WARIO".ljust(21)
        m[h+21:h+28] = bytes([0x20, 0, 10, 0, 0, 1, int(scenario == "rom-changed")])
        struct.pack_into("<H", m, h+60, 0x8000)
        checksum = (sum(m[:0x100000]) + 510) & 0xFFFF
        struct.pack_into("<HH", m, h+28, checksum ^ 0xFFFF, checksum)

        slot = 3 if scenario == "wrong-slot" else 4
        hook, states, slots = (int(scenario != f"no-{s}") for s in ("hook", "states", "slots"))
        menu = int(scenario in ("menu-enabled", "overlay", "overlay-after-put", "late-overlay", "cooldown", "menu-mismatch"))
        m[0xFF0111:0xFF0113] = bytes([hook, 1])
        struct.pack_into("<BBBHHH", m, 0xFF01A3, states, 10, slots, 0x1010, 0x1020, 0x2000)
        m[0xFF023D], m[0xFF02D3] = menu, 1
        struct.pack_into("<H", m, 0xFF0247, 0x4230)
        m[0xFF0710], m[0xFF0715] = menu, 1
        # Leave the synthetic path and header unchanged to isolate core identity.
        m[0xFF0713] = int(scenario == "sa1")
        m[0xFF0714] = int(scenario == "super-fx")
        m[0xC80000:0xC80005] = b"IGMN\x05"
        m[0xFF0716] = 0 if scenario == "no-slot" else 1 << (slot-1)
        m[0xFF071B] = 0 if scenario in ("no-slot", "overlay", "stale-slot") else slot
        struct.pack_into("<HH", m, 0xFE1002, 0x1010, 0x1020)
        m[0xFE100C] = int(scenario == "busy")
        if scenario == "cooldown": m[0xFE100C] = 15
        if scenario == "bad-state": m[0xFE100C] = 16
        if scenario == "menu-mismatch": m[0xFF0710] = 0
        m[0xFE100E], m[0xFE100F] = 10, slot | (0x80 if scenario == "slot-busy" else 0)
        struct.pack_into("<HB", m, 0xFE1010, 0x2000, states)
        # Deliberately no real game state or executable payload.
        m[BASE:BASE+SIZE] = hashlib.shake_256(
            b"mock-B" if scenario == "state-b" else b"mock-A"
        ).digest(SIZE)

        flags = 2 * hook | {"patched": 1, "super-fx": 4, "sa1": 4, "hardcore": 8, "linkplay": 32,
                            "flags-crc": 128}.get(scenario, 0)
        crc = zlib.crc32(m[:0x100000]) if flags & 0x80 else 0
        struct.pack_into("<2sBBHBBIIHHHH", m, NB, b"NB", 2, 2, 512, flags, 8,
                         0, crc, 160, 192, 96, 448)
        lpmap = {"super-fx": 2, "sa1": 3}.get(scenario, 1)
        m[NB+24:NB+29] = bytes([0x7F, 0xBF, 0, lpmap, 0xFF])
        self.string(160, self.version, 32)
        self.string(192, self.path, 256)
        self.event(1, 1)
        self.event(2, 2, flags)
        if scenario not in ("no-slot", "no-event", "no-states", "no-hook", "hardcore", "linkplay"):
            self.event(4, 2, 2 | slot << 8)
            self.string(96, f"{self.path[1:-4]}{slot:02d}.state", 64)
        if scenario == "menu":
            self.enter_menu()
        elif scenario == "sram-after-save":
            self.event(4, 2, 0x101)  # NB_SAVE_SRM, battery slot 1
            self.string(96, "MW.srm", 64)
        elif scenario == "stale-event":
            # The latest state belongs to an earlier launch of the same path.
            self.event(3, 0)
            self.event(1, 1)
            self.event(2, 2, flags)
        elif scenario == "bad-abi":
            m[NB+2] = 1
        elif scenario == "bad-magic":
            m[NB] = 0

    def string(self, offset, text, length):
        self.mem[NB+offset:NB+offset+length] = text.encode("utf-8")[:length-1].ljust(length, b"\0")

    def event(self, kind, mode, arg=0):
        seq, = struct.unpack_from("<I", self.mem, NB+8)
        struct.pack_into("<BBHI", self.mem, NB+32+8*(seq % 8), kind, mode, (seq+1) & 0xFFFF, arg)
        struct.pack_into("<I", self.mem, NB+8, seq+1)

    def enter_menu(self):
        self.event(3, 0)
        self.event(1, 1)
        self.path, self.mem[NB+3] = "/sd2snes/m3nu.bin", 1

    def trace(self, record):
        if self.log:
            print(json.dumps(record, separators=(",", ":")), file=self.log, flush=True)

    async def get(self, ws, space, address, size):
        bank = self.cmd if space == "CMD" else self.mem
        if not 0 <= address < address+size <= len(bank):
            raise ValueError("invalid read range")
        data = bank[address:address+size]
        if space == "SNES" and address < BASE+SIZE and address+size > BASE:
            pos = max(0, BASE-address)
            if address <= BASE:
                self.state_reads += 1
                if self.scenario == "second-read-changed" and self.state_reads == 2:
                    self.mem[BASE] ^= 1
                    data[pos] = self.mem[BASE]
                    self.trace({"Event": "ChangedBetweenReads", "address": BASE})
            if self.scenario == "cut-read":
                await ws.send(bytes(data[:min(512, size//2)]))
                await ws.close(1011, "simulated read interruption")
                return
            if self.scenario == "ff-read":
                data[:] = b"\xff" * size
            if self.scenario == "corrupt" and self.wrote and not self.faulted:
                data[pos] ^= 1
                self.faulted = True
                self.trace({"Event": "CorruptedRead", "address": address+pos})
        for i in range(0, size, 1024):
            await ws.send(bytes(data[i:i+1024]))

    async def put(self, ws, space, address, size):
        if space != "SNES" or not BASE <= address < address+size <= BASE+SIZE:
            raise ValueError("write outside mock state buffer")
        received = 0
        while received < size:
            data = await asyncio.wait_for(ws.recv(), 10)
            if not isinstance(data, bytes) or not data or received+len(data) > size:
                raise ValueError("invalid binary payload")
            start = address + received
            if self.scenario == "cut-write":
                n = min(512, size//2, len(data))
                self.mem[start:start+n] = data[:n]
                self.trace({"Event": "PartialWrite", "address": start, "size": n})
                # A cable pull has no WebSocket close handshake. Waiting for
                # one here can deadlock behind already queued binary chunks.
                ws.transport.abort()
                return
            self.mem[start:start+len(data)] = data
            received += len(data)
        self.trace({"Event": "PutDone", "address": address, "size": received,
                    "sha256": hashlib.sha256(self.mem[address:address+size]).hexdigest()})
        if self.scenario == "late-overlay" and address == BASE+4*0x8000:
            self.mem[0xFF071B] = 0
        if self.wrote:
            return
        self.wrote = True
        if self.scenario == "overlay-after-put":
            self.mem[0xFF071B] = 0
        elif self.scenario == "sram-after-put":
            self.event(4, 2, 0x101)
        elif self.scenario == "menu-after-put":
            self.enter_menu()
        elif self.scenario == "slot-after-put":
            self.mem[0xFE100F] = 3
        elif self.scenario == "rom-after-put":
            self.path = "/Other.smc"
            self.string(192, self.path, 256)
            self.event(2, 2, 2)
        elif self.scenario == "seq-after-put":
            self.event(4, 2, 0x402)

    async def handle(self, ws):
        attached = False
        try:
            async for message in ws:
                if not isinstance(message, str):
                    raise ValueError("unexpected binary message")
                req = json.loads(message)
                self.trace(req)
                op, args = req["Opcode"], req.get("Operands", [])
                space = req.get("Space", "SNES")
                if op == "Name":
                    continue
                if op == "DeviceList":
                    results = self.devices
                elif op == "AppVersion":
                    results = ["QUsb2Snes-0.7.42"]
                elif op == "Attach":
                    if len(args) != 1 or args[0] not in self.devices:
                        raise ValueError("unknown mock device")
                    attached = True
                    continue
                elif not attached:
                    raise ValueError("attach first")
                elif op == "Info":
                    results = [self.version, "SD2SNES", self.path[:100], "FEAT_213F", "HAS_EXTENDED_LIST"]
                elif op == "GetFile":
                    if args != ["/sd2snes/states/MW/MW04.state"]:
                        raise ValueError("unexpected card path")
                    self.file_reads += 1
                    if self.scenario == "sd-size":
                        await ws.send(json.dumps({"Results": ["4fffe"]}))
                        continue
                    await ws.send(json.dumps({"Results": ["50000"]}))
                    data = bytes(self.mem[BASE:BASE+SIZE])
                    if self.scenario == "sd-foreign":
                        data = hashlib.shake_256(b"from card").digest(SIZE)
                    if self.scenario == "sd-change" and self.file_reads > 1:
                        data = bytes([data[0] ^ 1]) + data[1:]
                    if self.scenario == "sd-short":
                        await ws.send(data[:900])
                        await ws.close(1000, "sd short")
                        return
                    for i in range(0, SIZE, 977):
                        await ws.send(data[i:i+977])
                    continue
                elif op in ("GetAddress", "PutAddress"):
                    if len(args) != 2 or space not in ("SNES", "CMD") or req.get("Flags"):
                        raise ValueError("only single, unflagged requests supported")
                    address, size = (int(s, 16) for s in args)
                    method = self.get if op == "GetAddress" else self.put
                    await method(ws, space, address, size)
                    if ws.transport.is_closing():
                        return
                    continue
                elif op == "Close":
                    return
                else:
                    raise ValueError("unsupported opcode")
                await ws.send(json.dumps({"Results": results}))
        except ConnectionClosed:
            pass
        except (KeyError, ValueError, TypeError, TimeoutError) as exc:
            self.trace({"Event": "Rejected", "reason": str(exc)})
            await ws.close(1008, "invalid mock request")


async def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=23177)
    parser.add_argument("--scenario", choices=SCENARIOS, default="ok")
    parser.add_argument("--log", help="append JSON lines for requests and write results")
    args = parser.parse_args()
    with (open(args.log, "a", encoding="utf-8") if args.log else nullcontext()) as log:
        cart = Cartridge(args.scenario, log)
        async with serve(cart.handle, "127.0.0.1", args.port, compression=None,
                         close_timeout=1, origins=[None, ""]):
            print(f"READY ws://127.0.0.1:{args.port} {args.scenario}", flush=True)
            await asyncio.Future()


if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        pass
