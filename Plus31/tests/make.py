#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Added 2026-12-28. Read-only F9 integration tests for the Plus31 backend.
"""Run with python tests/make.py PATH_TO_PROBE. No device or ROM required."""

import asyncio
import hashlib
import io
import json
import struct
import sys
import tempfile
from pathlib import Path

sys.dont_write_bytecode = True
from websockets.asyncio.server import serve
from mockqusb import BASE, NB, SIZE, Cartridge
from run import audit, probe, require, sample
from startup import before_handler


class MakeCartridge(Cartridge):
    """Inject simulated controller activity on NETBLK reads, never on wall time."""

    def __init__(self, folder, events, scenario):
        super().__init__(scenario, io.StringIO())
        if scenario == "super-fx":
            before_handler(self)
        self.cancel = folder / "cancel-make"
        self.steps = list(events)
        self.poll = 0
        self.image_at = []
        self.last_save = 0

    def step(self, event):
        m = self.mem
        if event == "idle":
            return
        if event == "sram":
            self.event(4, 2, 0x101)
        elif event == "select":
            m[0xFE1000:0xFE1002] = b"\0\0"
            m[0xFE100D] = 0
            m[0xFE100F] = 4
        elif event in ("other", "save", "newer"):
            slot = 3 if event == "other" else 4
            m[0xFF0716] |= 1 << (slot-1)
            m[0xFE100F] = m[0xFF071B] = slot
            self.event(4, 2, (slot << 8) | 2)
            m[BASE:BASE+SIZE] = sample(event)
            if slot == 4:
                self.last_save, = struct.unpack_from("<I", m, NB+8)
        elif event == "busy":
            m[0xFE100C] = 1
        elif event == "cooldown":
            m[0xFE100C] = 4
        elif event == "restart":
            self.event(3, 0)
            self.event(1, 1)
            self.event(2, 2, m[NB+6])
        elif event == "reboot":
            struct.pack_into("<I", m, NB+8, 1)
        elif event == "gap":
            for _ in range(9):
                self.step("sram")
        elif event == "header":
            m[0x7FC0] ^= 1
        elif event == "overlay":
            m[0xFF071B] = 0
        elif event == "cancel":
            self.cancel.touch()
        else:
            raise AssertionError(event)

    async def get(self, ws, space, address, size):
        if address == NB:
            self.poll += 1
            # First scan, then a second connection with Make's own baseline.
            if self.poll == 1 and self.scenario == "changed-device":
                self.devices = ["SD2SNES COM8"]
            if self.poll == 2 and self.scenario == "between":
                self.step("save")
            if self.poll > 2 and self.steps:
                for event in self.steps.pop(0).split():
                    self.step(event)
        if BASE <= address < BASE+SIZE:
            self.image_at.append((address, size))
        await super().get(ws, space, address, size)


async def exercise(exe, root):
    count = 0

    async def case(name, *events, scenario="menu-enabled", outcome="reject"):
        nonlocal count
        count += 1
        work = root / name
        work.mkdir()
        cart = MakeCartridge(work, events, scenario)
        async with serve(cart.handle, "127.0.0.1", 0, compression=None,
                         close_timeout=1, origins=[None, ""]) as srv:
            code, text = await probe(exe, srv.sockets[0].getsockname()[1], "make",
                                     work / "States", "A", work)
        records = [json.loads(line) for line in cart.log.getvalue().splitlines()]
        audit(records, "none")
        require(not any(r.get("Opcode") == "GetFile" for r in records), "unexpected SD read")
        require(code == (0 if outcome == "ok" else 1) and not cart.steps, f"{name}: {text}")
        require(("CANCELLED" in text) == (outcome == "cancel"), f"{name}: {text}")
        require(text.count("ARMED") == int(scenario != "changed-device"), f"{name}: {text}")
        if scenario == "changed-device":
            require(sum(r.get("Opcode") == "Attach" for r in records) == 1, "wrong attach")
        images = list(work.rglob("*.svt"))
        manifests = list(work.rglob("*.svt.json"))
        if outcome == "ok":
            require(text.count("CAPTURED") == 1 and f"DONE {cart.last_save}" in text, text)
            require(len(images) == len(manifests) == 1 and
                    images[0].with_suffix(".svt.json") == manifests[0], "incomplete file pair")
            data = images[0].read_bytes()
            meta = json.loads(manifests[0].read_text(encoding="utf-8"))
            require(data == sample("save") and hashlib.sha256(data).hexdigest() == meta["sha256"],
                    f"{name}: wrong image or hash")
            require(cart.image_at == [(BASE+i, n) for n in (65536, 32768)
                                      for i in range(0, SIZE, n)], "missing read verification")
        else:
            require(not images and not manifests, "failed Make created a file")
            if scenario == "second-read-changed":
                require(cart.state_reads == 2, "read mismatch not exercised")
            else:
                require(not cart.image_at, f"{name}: premature image read")
        print("make", name, "... ok", flush=True)

    await case("already-valid", "idle", "cancel", outcome="cancel")
    await case("save-before-arming", "cancel", scenario="between", outcome="cancel")
    await case("ignore-SRAM-and-slot3", "sram", "other", "select", "save sram", outcome="ok")
    await case("SuperFX-first-save", "select", "save busy", "idle", "cooldown",
               scenario="super-fx", outcome="ok")
    await case("ring-wrap", "sram " * 7 + "save", outcome="ok")
    await case("same-game-restart", "restart save")
    await case("counter-reset", "reboot")
    await case("lost-history", "gap save")
    await case("wrong-device", scenario="changed-device")
    await case("changed-ROM", "save", "header")
    await case("double-save", "save newer")
    await case("newer-during-handoff", "save", "newer")
    await case("overlay-after-save", "save overlay")
    await case("cancel-at-handoff", "save", "cancel", outcome="cancel")
    await case("changed-between-reads", "save", scenario="second-read-changed")
    print(f"PASS: {count} Make probes, fresh slot 4, two cores, cancellation, identity and no writes")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="make-plus31-") as folder:
        asyncio.run(exercise(Path(sys.argv[1]).resolve(strict=True), Path(folder).resolve()))
