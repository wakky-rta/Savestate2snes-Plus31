#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# 2026-12-28  Savestate2snes Plus31 v0.2.0 in-game menu regression tests.
# See ../License-GPL3.txt. No warranty.
"""Exercise one live mock per core across several CLI connections.

    python tests/menu_cycle.py PATH_TO_PROBE

Python 3.10+, websockets 16, and the adjacent mockqusb.py are required.
No USB device, firmware image, actual ROM or user save is used.
"""

import argparse
import asyncio
import hashlib
import io
import json
from pathlib import Path
import struct
import sys
import tempfile

if __name__ == "__main__":
    sys.dont_write_bytecode = True

from websockets.asyncio.server import serve

from mockqusb import BASE, NB, SIZE, Cartridge


BLOCK = 32 * 1024
EXPECTED = [(p, BLOCK) for p in range(BASE, BASE + SIZE, BLOCK)]
SLOT, STATE = 0xFE100F, 0xFE100C
PRESENT, STAGED = 0xFF0716, 0xFF071B
MENU_CFG, MENU_GATE, PAD2 = 0xFF023D, 0xFF0710, 0xFF02D3


def require(condition, reason):
    if not condition:
        raise AssertionError(reason)


def image(core, kind):
    return hashlib.shake_256(f"menu-cycle:{core}:{kind}".encode()).digest(SIZE)


def check_bus(records, write):
    """Each readback byte must follow the completed PUT of the same block."""
    requested, completed = [], []
    verified = bytearray(SIZE)
    for record in records:
        event = record.get("Event")
        require(event not in {"Rejected", "PartialWrite"}, f"bus error {record}")
        if event == "PutDone":
            completed.append((record["address"], record["size"]))
            require(completed == requested, "missing or reordered PUT")
            continue
        op = record.get("Opcode")
        if op is None:
            continue
        require(op in {"DeviceList", "Name", "Attach", "Info", "AppVersion",
                       "GetAddress", "PutAddress", "Close"}, f"unexpected operation {op}")
        if op not in {"GetAddress", "PutAddress"}:
            continue
        address, length = (int(s, 16) for s in record["Operands"])
        if op == "PutAddress":
            require(write and record.get("Space") == "SNES" and not record.get("Flags"),
                    f"unexpected write {record}")
            requested.append((address, length))
            require(requested == EXPECTED[:len(requested)], "wrong PUT block or retry")
        elif completed and record.get("Space") == "SNES":
            # A single full read or several per-block reads are both acceptable.
            first = max(address, BASE)
            last = min(address + length, BASE + len(completed) * BLOCK)
            if last > first:
                verified[first-BASE:last-BASE] = b"\x01" * (last-first)
    require(requested == completed == (EXPECTED if write else []), "wrong transfer count")
    if write:
        require(all(verified), "incomplete readback of the 320 KiB state")


async def exercise(exe, root, core):
    root.mkdir()
    states, trace = root / "States", io.StringIO()
    cart = Cartridge(core, trace)
    mem = cart.mem
    mem[MENU_CFG] = mem[MENU_GATE] = 1
    mem[PAD2] = 0
    mem[SLOT], mem[STATE], mem[PRESENT], mem[STAGED] = 1, 0, 0, 0
    # Start a fresh game without any slot-4 save event from the fixture.
    struct.pack_into("<I", mem, NB+8, 0)
    mem[NB+32:NB+160] = bytes(128)
    cart.event(1, 1)
    cart.event(2, 2, mem[NB+6])
    a, b = image(core, "A"), image(core, "B")
    scratch = image(core, "overlay scratch")
    mem[BASE:BASE+SIZE] = bytes(SIZE)

    def save(data):
        mem[BASE:BASE+SIZE] = data
        mem[SLOT] = mem[STAGED] = 4
        mem[PRESENT] |= 8
        mem[STATE] = 4  # post-save cooldown, not an active capture
        cart.string(96, Path(cart.path).stem + "04.state", 64)
        cart.event(4, 2, 0x402)

    async def step(label, action, expected, status=0, write=False, partial=False):
        trace.seek(0)
        trace.truncate()
        child = await asyncio.create_subprocess_exec(
            str(exe), str(port), action, str(states), "A", cwd=root,
            stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.STDOUT)
        try:
            output, _ = await asyncio.wait_for(child.communicate(), 30)
        except asyncio.TimeoutError as exc:
            child.kill()
            await child.wait()
            raise AssertionError(f"{core}/{label}: timeout") from exc
        records = [json.loads(line) for line in trace.getvalue().splitlines()]
        try:
            require(any(r.get("Opcode") == "GetAddress" for r in records), "no memory check")
            if partial:
                require([r["Operands"] for r in records if r.get("Opcode")=="PutAddress"]
                        == [["F00000","8000"]], "wrote after menu opened")
            else:
                check_bus(records, write)
            require(child.returncode == status, f"unexpected exit {child.returncode}")
            require(mem[BASE:BASE+SIZE] == expected, "wrong resident state bytes")
            require(mem[MENU_CFG] == mem[MENU_GATE] == 1 and mem[PAD2] == 0,
                    "menu or controller configuration changed")
            if action != "scan":
                files = list(states.rglob("*.svt"))
                require(len(files) == 1 and files[0].read_bytes() == a, "PC archive changed")
        except AssertionError as exc:
            raise AssertionError(f"{core}/{label}: {exc}\n"
                                 f"{output.decode('utf-8', 'replace')}\n{records[-4:]}") from exc
        print(f"{core} {label} ... ok", flush=True)

    async with serve(cart.handle, "127.0.0.1", 0, compression=None,
                     close_timeout=1, origins=[None, ""]) as server:
        port = server.sockets[0].getsockname()[1]
        await step("scan before save", "scan", bytes(SIZE))
        save(a)
        await step("pull in cooldown", "pull", a)
        # Save a second point on the console only. The SD copy of B survives
        # each overlay cycle, even when the PC previously staged A in PSRAM.
        save(b)
        for cycle in (1, 2):
            mem[STATE] = mem[STAGED] = 0
            mem[BASE:BASE+SIZE] = scratch
            await step(f"overlay {cycle} blocks USB writes", "push", scratch, status=1)
            # Re-selecting slot 4 preloads its SD image, not a new save event.
            mem[BASE:BASE+SIZE] = b
            mem[STAGED] = 4
            await step(f"re-stage {cycle} and restore A", "push", a, write=True)


        # Force a menu transition between the first and second blocks, and
        # restart the CLI to ensure the on-disk interlock survives app exits.
        save(b)
        cart.scenario = "overlay-after-put"
        cart.wrote = False
        await step("interrupted upload", "push", a[:BLOCK]+b[BLOCK:], status=1, partial=True)
        require(len(list(root.glob(".plus31-transfer-*")))==1, "no interruption marker")
        mem[STAGED]=4
        mem[BASE:BASE+SIZE]=b
        cart.scenario = core
        await step("old session blocked", "push", b, status=1)
        save(b)
        await step("fresh save recovers", "push", a, write=True)
        require(not list(root.glob(".plus31-transfer-*")), "stale interruption marker")

async def main(exe):
    with tempfile.TemporaryDirectory(prefix="plus31-menu-") as temp:
        for core in ("ok", "super-fx"):
            await exercise(exe, Path(temp).resolve() / core, core)
    print("PASS: 18 menu-cycle probes, 2 cores, 6 rejected, 2 interrupted and 6 verified pushes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    asyncio.run(main(parser.parse_args().executable.resolve(strict=True)))
