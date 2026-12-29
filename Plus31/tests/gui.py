#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# 2026-12-30. Loopback only, no physical hardware or game required.
"""Run python -B tests/gui.py PATH_TO_GUI_TEST [manual|direct|options|all].
Build with qmake CONFIG+=guitest. GUI_CAPTURE=1 also writes screenshots.
"""
import asyncio
import io
import json
import os
from pathlib import Path
import sys
import tempfile
from websockets.asyncio.server import serve
from mockqusb import Cartridge, BASE, SIZE, NB
from run import audit, sample
from startup import before_handler

class GuiCart(Cartridge):
    def __init__(self, folder):
        super().__init__("super-fx",io.StringIO())
        self.folder=folder
        before_handler(self)
        self.uploads=[]
        self.traces={}
    async def get(self,ws,space,address,size):
        if address==NB:
            for p in self.folder.glob("save*"):
                m=self.mem
                m[0xFE1000:0xFE1002]=bytes(2)
                m[0xFE100C:0xFE100E]=bytes([4,0])
                m[0xFF071B]=m[0xFE100F]=4
                m[0xFF0716]|=8
                self.event(4,2,0x402)
                m[BASE:BASE+SIZE]=sample(p.name)
                p.unlink()
        await super().get(ws,space,address,size)
    async def put(self,ws,space,address,size):
        await super().put(ws,space,address,size)
        if address+size==BASE+SIZE:
            self.uploads.append(bytes(self.mem[BASE:BASE+SIZE]))

async def manual(options=False):
    with tempfile.TemporaryDirectory() as tmp:
        cart=GuiCart(Path(tmp))
        async with serve(cart.handle, "127.0.0.1", 0, compression=None) as server:
            env=dict(os.environ, QT_QPA_PLATFORM="offscreen", PLUS31_TEST_SYNC=tmp,PLUS31_GUI_DIRECT_SLOT="0",
                     PLUS31_GUI_OPTIONS=str(int(options)))
            proc=await asyncio.create_subprocess_exec(str(Path(sys.argv[1]).resolve()),
                                                     str(server.sockets[0].getsockname()[1]),env=env)
            try:
                rc=await asyncio.wait_for(proc.wait(),65)
            except asyncio.TimeoutError:
                proc.kill()
                raise
            if rc: raise SystemExit(f"GUI failed ({rc})")
        assert cart.file_reads==2
        assert cart.uploads==[sample(x) for x in ("saveA","saveB","save6")]
        # One verified write per explicit load, no writes on any other action.
        events=[json.loads(line) for line in cart.log.getvalue().splitlines()]
        blocks=[]
        for event in events:
            if event.get("Opcode")=="DeviceList" or not blocks: blocks.append([])
            blocks[-1].append(event)
        count=0
        for block in blocks:
            writing=any(e.get("Opcode")=="PutAddress" for e in block)
            count+=int(writing)
            audit(block,"full" if writing else "none")
        assert count==3
        print("PASS: three exact GUI transfers with byte-for-byte readbacks, WRAM/settings/commands untouched")

async def direct(slot,ports="22",profile="ok",options=False):
    import direct04 as hw
    with tempfile.TemporaryDirectory() as tmp:
        d=hw.DirectDevice(profile,slot=slot,ajr=0 if "1" in ports else 1)
        legacy_block=profile=="mode2" and slot!=4
        seq=d.seq
        a,b=hw.image("A"),hw.image("B")
        d.live=a
        previous=dict(d.sd)
        async def events():
            for name in ("sceneB","pad2-off"):
                path=Path(tmp)/name
                while not path.exists():
                    await asyncio.sleep(0.01)
                if name=="sceneB": d.live=b
                else: d.set_case("pad2-off")
                path.unlink()
        async with serve(d.handle,"127.0.0.1",0,compression=None,close_timeout=1) as server:
            env=dict(os.environ,QT_QPA_PLATFORM="offscreen",PLUS31_TEST_SYNC=tmp,
                     PLUS31_GUI_DIRECT_SLOT=str(slot), PLUS31_GUI_PORTS=ports,
                     PLUS31_GUI_PADSELECT=profile, PLUS31_GUI_OPTIONS=str(int(options)))
            proc=await asyncio.create_subprocess_exec(str(Path(sys.argv[1]).resolve()),
                                                      str(server.sockets[0].getsockname()[1]),env=env)
            listener=None if legacy_block else asyncio.create_task(events())
            try:
                rc=await asyncio.wait_for(proc.wait(),100)
                if rc: raise RuntimeError(f"GUI {profile} slot {slot} failed ({rc}), operations={d.operations}, errors={d.errors}")
                if listener: await asyncio.wait_for(listener,2)
            finally:
                if proc.returncode is None:
                    proc.kill()
                    await proc.wait()
                if listener: listener.cancel()
        assert not d.errors,d.errors
        assert d.mem[hw.G+11]==slot and d.mem[hw.BASE:hw.BASE+hw.SIZE]==d.sd[slot]
        if legacy_block:
            assert d.seq==seq and d.sd==previous and d.live==a and d.mem[hw.CS+15]==slot
            assert not (d.operations or d.writes or d.pulses or d.uploads or d.loaded)
            print(f"PASS: legacy PadSelect 2P slot {slot}, F9 blocked before any write or gesture")
            return
        assert d.seq==seq+2
        assert d.sd=={**previous,4:b}
        assert d.loaded==d.uploads==[a,a,b]
        assert d.live==b and d.mem[hw.CS+15]==slot
        statePrefix="p1_" if ports[0]=="1" else ""
        slotPrefix="p1_" if ports[1]=="1" else ""
        operations=[]
        for verb in ("save4","save4","load4","load4",None,"load4"):
            if slot!=4: operations.append(slotPrefix+"switch4")
            if verb: operations.append(statePrefix+verb)
            if slot!=4: operations.append(slotPrefix+f"switch{slot}")
        assert d.operations==operations,(d.operations,operations)
        assert d.sources==[1 if op.startswith("p1_") else 2 for op in operations],d.sources
        if profile=="mode2-slots":
            assert ports=="22" and d.sources==[2]*17
            expected=[]
            for gesture in (hw.SAVE,hw.SAVE,hw.LOAD,hw.LOAD,None,hw.LOAD):
                expected.append(hw.SLOT[4])
                if gesture is not None: expected.append(gesture)
                expected.append(hw.SLOT[slot])
            assert d.pulses==expected,(d.pulses,expected)
        print(f"PASS: {profile}, slot {slot}, ports {ports}, two F9 captures, three loads, F7, exact original slot, no fallback or retry")

async def main():
    mode=sys.argv[2] if len(sys.argv)>2 else "all"
    if mode not in ("manual","direct","options","all"):
        raise SystemExit("expected manual, direct, options or all")
    if mode in ("manual","all"): await manual()
    if mode in ("direct","all"):
        await direct(3,"22","mode2")
        await direct(1,"22","mode2-slots")
        for slot,routing in [(2,"12"),(3,"21"),(4,"22"),(1,"22")]:
            await direct(slot,routing)
    if mode in ("options","all"):
        # The same transfer checks and gesture counts must hold when prompts
        # are changed in the UI. No extra write on cancel or reconfiguration.
        await direct(1,"22","mode2-slots",options=True)
        await manual(options=True)
        print("PASS: independent save/load confirmation settings in direct and manual GUI flows")

if __name__=="__main__":
    asyncio.run(main())
