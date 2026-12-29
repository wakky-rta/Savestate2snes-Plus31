#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# 2026-12-28  Added integration tests for the sd2snes+ 3.1 practice-state
# changes to Savestate2snes. See ../License-GPL3.txt. No warranty.
"""Run the compiled probe against fresh, loopback-only QUsb2Snes test doubles.

    python tests/run.py PATH_TO_PROBE

Requires Python 3.10+ and websockets 16. No real device or game files are used.
The probe takes PORT, ACTION, DIRECTORY, NAME as positional arguments.
"""

import argparse
import asyncio
import hashlib
import json
import socket
import sys
import tempfile
from pathlib import Path

if __name__ == "__main__":
    sys.dont_write_bytecode = True  # Keep the test tree read-only.

from websockets.asyncio.server import serve

from mockqusb import BASE, SIZE, Cartridge


NAMES = ("EX-8.1", "EX-8.2", "EX-9", "EX-10", "ワンダ練習", "ヨッシー落下")


def require(ok, message):
    if not ok:
        raise AssertionError(message)


def sample(name):
    return hashlib.shake_256(("test:" + name).encode()).digest(SIZE)


def audit(records, writes):
    """Check the requested and accepted writes separately, including partial I/O."""
    puts = []
    done = []
    readback = []
    for op in records:
        if op.get("Event") == "PutDone":
            done.append((op["address"], op["size"]))
        require(op.get("Event") != "Rejected", f"mock rejected the command: {op}")
        if "Opcode" not in op:
            continue
        code = op["Opcode"]
        require(code in {"Name", "DeviceList", "Attach", "Info", "AppVersion",
                         "GetAddress", "PutAddress", "GetFile", "Close"}, f"unexpected command {code}")
        if code not in {"PutAddress", "GetAddress"}:
            continue
        address, size = (int(s, 16) for s in op["Operands"])
        if code == "PutAddress":
            require(not op.get("Flags") and op["Space"] == "SNES", "unexpected PUT flags/space")
            require(BASE <= address < address+size <= BASE+SIZE, "out-of-range PUT attempted")
            puts.append((address, size))
        elif puts and op["Space"] == "SNES" and BASE <= address < BASE+SIZE:
            readback.append((address, size))
    expected = [(BASE+n, 0x8000) for n in range(0, SIZE, 0x8000)]
    if writes == "none":
        require(not puts and not done, f"unexpected write {puts[:3]}")
    elif writes == "cut":
        require(puts == expected[:1] and not done, "partial transfer was retried or skipped")
        require(any(r.get("Event") == "PartialWrite" for r in records),
                "did not exercise the partial write")
    elif writes in ("first", "fifth"):
        limit = 1 if writes == "first" else 5
        require(puts == done == expected[:limit], "failed to stop at first anomaly")
    else:
        require(puts == done == expected, "expected ordered writes of exactly 320 KiB")
        require(readback == expected + [(BASE+n, 0x10000) for n in range(0,SIZE,0x10000)],
                "missing per-block or full state readback")
    return len(puts)


async def probe(executable, port, action, directory, name, cwd):
    process = await asyncio.create_subprocess_exec(
        str(executable), str(port), action, str(directory), name, cwd=cwd,
        stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.STDOUT,
    )
    try:
        output, _ = await asyncio.wait_for(process.communicate(), 25)
    except asyncio.TimeoutError as exc:
        process.kill()
        await process.wait()
        raise AssertionError("probe timeout") from exc
    code = process.returncode
    text = output.decode("utf-8", "replace").strip()
    require(0 <= code < 256, f"probe crashed ({code}) {text}")
    return code, text


class Suite:
    def __init__(self, executable, root):
        self.executable = executable
        self.root = root
        self.states = root / "States"
        self.count = 0

    async def case(self, scenario, action, name=NAMES[0], *, success=False,
                   writes="none", initial=None, expected=None):
        self.count += 1
        label = f"{self.count:02d} {scenario} {action} {name}"
        folder = self.root / f"case-{self.count:02d}"
        folder.mkdir()
        print(label, end=" ... ", flush=True)
        with (folder / "trace.jsonl").open("w+", encoding="utf-8") as log:
            cart = Cartridge(scenario, log)
            if initial is not None:
                cart.mem[BASE:BASE+SIZE] = initial
            if scenario == "offline":
                # Reserve an unlistened port. Never fall back to an actual QUsb2Snes.
                with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as s:
                    s.bind(("127.0.0.1", 0))
                    code, text = await probe(self.executable, s.getsockname()[1], action,
                                             self.states, name, folder)
            else:
                async with serve(cart.handle, "127.0.0.1", 0, compression=None,
                                 close_timeout=1, origins=[None, ""]) as server:
                    port = server.sockets[0].getsockname()[1]
                    code, text = await probe(self.executable, port, action, self.states, name, folder)
            log.seek(0)
            records = [json.loads(line) for line in log]
        try:
            require((code == 0) == success, f"unexpected exit code {code}")
            n = audit(records, writes)
            files = [op for op in records if op.get("Opcode")=="GetFile"]
            if success and action=="sd":
                require(len(files)==2, "need two independent GetFile results")
            if action!="sd":
                require(not files,"unexpected GetFile")
            if scenario == "second-read-changed":
                require(any(r.get("Event") == "ChangedBetweenReads" for r in records),
                        "did not exercise a state change between reads")
            if scenario == "corrupt":
                require(any(r.get("Event") == "CorruptedRead" for r in records),
                        "did not exercise corruption during readback")
            if expected is not None:
                require(cart.mem[BASE:BASE+SIZE] == expected, "wrong image in mock PSRAM")
        except AssertionError as exc:
            raise AssertionError(f"{label}: {exc}\n{text}\nlast operations: {records[-5:]}") from exc
        print(f"ok ({n} PUT{'s' if n != 1 else ''})")

    def files(self):
        images = {p: p.read_bytes() for p in self.states.rglob("*.svt")}
        manifests = {p.with_suffix("") for p in self.states.rglob("*.svt.json")}
        require(manifests == images.keys(), "missing or orphaned metadata")
        for path, data in images.items():
            meta = json.loads(path.with_suffix(".svt.json").read_text(encoding="utf-8"))
            require(meta["game"] == path.parent.parent.name and meta["size"] == len(data) == SIZE
                    and meta["sha256"] == hashlib.sha256(data).hexdigest(),
                    f"wrong game, size or SHA-256 in metadata for {path.name}")
        return images

    async def run(self):
        await self.case("ok", "scan", success=True)
        await self.case("sram-after-save", "scan", success=True)
        await self.case("offline", "scan")
        for scenario in ("menu-enabled","wrong-slot","overlay","no-slot","no-event","busy",
                         "slot-busy","stale-event","stale-slot","cooldown","long-path","nonascii"):
            await self.case(scenario, "scan", success=True)
        for scenario in ("no-device", "two-devices", "menu", "menu-mismatch", "bad-state",
                         "invalid-fw", "bad-abi", "bad-magic", "no-hook", "no-states",
                         "no-slots", "patched", "hardcore", "linkplay", "sa1"):
            await self.case(scenario, "scan")

        # Six independent images of one game must survive using just physical slot four.
        for name in NAMES:
            await self.case("ok", "pull", name, success=True, initial=sample(name))
        saved = self.files()
        require(len(saved) == len(NAMES), "expected six separate files")
        parents = {p.parent for p in saved}
        require(len(parents) == 1, "a single game must have one Practice directory")
        practice = parents.pop()
        require(practice.name == "Practice" and practice.parent.parent == self.states,
                "unexpected state directory layout")
        for name in NAMES:
            require(saved.get(practice / (name + ".svt")) == sample(name),
                    f"payload or filename did not round-trip for {name}")
            await self.case("state-b", "push", name, success=True, writes="full",
                            expected=sample(name))

        await self.case("state-b", "pull")  # collision
        await self.case("ok", "pull", "../outside")
        await self.case("ok", "push", "../outside")
        require(not list(self.root.rglob("outside.svt")), "traversal created a file")
        for scenario in ("cut-read", "ff-read", "second-read-changed"):
            await self.case(scenario, "pull", "incomplete")
        require(self.files() == saved, "a failed pull changed the library")
        for scenario in ("wrong-rom", "rom-changed", "flags-crc", "super-fx", "invalid-fw",
                         "no-slot", "busy", "menu", "overlay", "cut-read", "no-event", "stale-event",
                         "wrong-slot", "stale-slot", "slot-busy", "bad-state", "menu-mismatch"):
            await self.case(scenario, "push")

        # An otherwise identical ROM with a reported CRC belongs to a different identity.
        await self.case("flags-crc", "pull", success=True, initial=sample("CRC"))
        extra = self.files().keys() - saved.keys()
        require(len(extra) == 1 and next(iter(extra)).parent != practice,
                "identity with a reported CRC was not isolated")
        await self.case("flags-crc", "push", success=True, writes="full", expected=sample("CRC"))
        await self.case("super-fx", "pull", success=True, initial=sample("GSU"))
        require(len({p.parent for p in self.files()}) == 3, "Super FX identity was not isolated")
        await self.case("super-fx", "push", success=True, writes="full", expected=sample("GSU"))
        await self.case("ok", "push", success=True, writes="full", expected=sample(NAMES[0]))

        target = practice / (NAMES[0] + ".svt")
        original = saved[target]
        sidecar = target.with_suffix(".svt.json")
        metadata = sidecar.read_bytes()
        try:
            sidecar.unlink()
            await self.case("ok", "push")
            altered = json.loads(metadata)
            altered["game"] = next(iter(extra)).parent.parent.name  # valid ID, different game
            sidecar.write_text(json.dumps(altered), encoding="utf-8")
            await self.case("ok", "push")
        finally:
            sidecar.write_bytes(metadata)
        try:
            for damaged in (original[:-1], bytes([original[0] ^ 1]) + original[1:]):
                target.write_bytes(damaged)
                await self.case("ok", "push")
        finally:
            target.write_bytes(original)

        for scenario in ("menu-enabled","cooldown","sram-after-put"):
            await self.case(scenario, "push", success=True, writes="full", expected=sample(NAMES[0]))
        await self.case("menu-enabled","sd","SD-4",success=True,initial=sample("disk"))
        require(self.files()[practice/"SD-4.svt"] == sample("disk"), "SD bytes changed")
        await self.case("sd-foreign","sd","SD-original",success=True)
        require(self.files()[practice/"SD-original.svt"] == hashlib.shake_256(b"from card").digest(SIZE),
                "GetFile used PSRAM by mistake")
        before = self.files()
        for scenario in ("sd-short", "sd-size", "sd-change", "nonascii", "overlay", "no-event"):
            await self.case(scenario,"sd","invalid")
        await self.case("cut-write", "push", writes="cut")
        for scenario in ("corrupt", "menu-after-put", "slot-after-put",
                         "rom-after-put", "seq-after-put", "overlay-after-put"):
            await self.case(scenario, "push", writes="first")
        await self.case("late-overlay","push",writes="fifth")
        require(self.files() == before, "a failed transfer changed a library file")
        print(f"PASS: {self.count} probe runs, six distinct states and three game identities")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path, help="path to the compiled integration probe")
    binary = parser.parse_args().executable.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="sd2snes-plus-test-") as temp:
        asyncio.run(Suite(binary, Path(temp).resolve()).run())
