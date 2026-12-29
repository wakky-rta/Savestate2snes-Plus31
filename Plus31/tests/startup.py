#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# 2026-12-28. Pre-handler state, slot choice, save, upload and guard tests.
# Only the three metadata ranges are replayed. ROM, payload, queue and path
# are artificial. No user identifiers or gameplay data are needed.
import asyncio
import io
import json
import struct
import sys
import tempfile
from pathlib import Path
from websockets.asyncio.server import serve
from mockqusb import Cartridge, BASE, SIZE, NB
from run import audit, probe, require, sample

def before_handler(cart):
    m=cart.mem
    m[NB:NB+32]=bytes.fromhex(
        '4e 42 02 02 00 02 16 08 02 00 00 00 00 00 00 00 '
        'a0 00 c0 00 60 00 c0 01 7f bf 00 02 ff 00 00 00')
    m[0xFF0710:0xFF0720]=bytes.fromhex('01 a5 00 00 01 01 03 01 00 00 00 01 55 00 00 00')
    m[0xFE1000:0xFE1014]=bytes.fromhex(
        '01 01 10 10 20 10 55 55 55 55 55 55 00 55 0a 01 00 20 01 55')
    m[0xFF023D],m[0xFF02D3]=1,0
    m[NB+48:NB+160]=bytes(112)
    struct.pack_into('<I', m, NB+44, 0x16)

async def exercise(exe,root):
    log=io.StringIO()
    cart=Cartridge("super-fx",log)
    m=cart.mem
    before_handler(cart)
    async def step(label,action,expect=0,writes="none",need=()):
        log.seek(0)
        log.truncate()
        code,out=await probe(exe,port,action,root/"States","A",root)
        audit([json.loads(line) for line in log.getvalue().splitlines()],writes)
        require(code==expect and all(token in out for token in need),
                f"{label} unexpected probe {code} {out}")
        print("startup",label,"... ok",flush=True)

    async with serve(cart.handle,"127.0.0.1",0,compression=None,close_timeout=1,
                     origins=[None,""]) as srv:
        port=srv.sockets[0].getsockname()[1]
        await step("GSU slot1 00 55","scan",need=("state=0 ","slot=1","staged=1","mask=3","phase=init","ready=0"))
        await step("no capture before first save","pull",1)
        m[0xFE100D]=0xA5
        await step("unused byte A5","scan",need=("phase=init","ready=0"))
        m[0xFE100D]=0
        m[0xFE1000:0xFE1002]=b"\0\0"
        m[0xFE100F]=4
        await step("selected only","scan",need=("slot=4","ready=0"))
        await step("selection alone blocks capture","pull",1)
        m[0xFF071B]=4
        m[0xFF0716]=11
        m[0xFE100C]=3
        cart.event(4,2,0x402)
        m[BASE:BASE+SIZE]=sample("startup-A")
        await step("save confirmed","scan",need=("save4=3","ready=1","phase=cooldown"))
        await step("archive A","pull")
        m[BASE:BASE+SIZE]=sample("startup-B")
        m[0xFE100C]=0
        cart.event(4,2,0x402)
        m[0xFE100D]=0x55
        await step("high byte after init","push",1)
        m[0xFE100D]=0
        m[0xFE1001]=1
        await step("pending request","push",1)
        m[0xFE1000]=1
        await step("init with old event","push",1)
        m[0xFE1000:0xFE1002]=b"\0\0"
        m[0xFE100C]=1
        await step("busy","push",1)
        m[0xFE100C]=0
        await step("restore A","push",0,"full")
        require(m[BASE:BASE+SIZE]==sample("startup-A"),"wrong data")
        require(m[0xFF023D]==1 and m[0xFF02D3]==0,"menu or P2 changed")
    print("PASS: 12 startup probes, first save, blocked transfers and verified Super FX restore")

if __name__=="__main__":
    with tempfile.TemporaryDirectory(prefix="startup-plus31-") as t:
        asyncio.run(exercise(Path(sys.argv[1]).resolve(strict=True),Path(t).resolve()))
