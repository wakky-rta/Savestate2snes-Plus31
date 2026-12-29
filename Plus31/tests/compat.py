#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# 2026-12-30. Optional bidirectional migration check with a compiled v0.5.1 probe.
import asyncio
import io
import json
from pathlib import Path
import sys
import tempfile
from websockets.asyncio.server import serve
from mockqusb import Cartridge, BASE, SIZE
from run import sample, require, probe, audit

async def check():
    old,new=[Path(p).resolve(strict=True) for p in sys.argv[1:]]
    for core in ["ok","super-fx"]:
        with tempfile.TemporaryDirectory() as root:
            archive=Path(root)/"States"
            for creator,reader,title in [(old,new,"0.5.1 の地点"),(new,old,"0.5.2 の地点")]:
                log=io.StringIO()
                cart=Cartridge(core,log)
                cart.mem[0xFF023D]=cart.mem[0xFF0710]=1
                async with serve(cart.handle,"127.0.0.1",0,compression=None,close_timeout=1) as srv:
                    port=srv.sockets[0].getsockname()[1]
                    data=sample(title)
                    cart.mem[BASE:BASE+SIZE]=data
                    code,out=await probe(creator,port,"pull",archive,title,root)
                    require(code==0,out)
                    require(len(list(archive.glob("*/Practice/"+title+".svt.json")))==1,"missing metadata")
                    cart.mem[BASE:BASE+SIZE]=sample("other")
                    code,out=await probe(reader,port,"push",archive,title,root)
                    require(code==0,out)
                    require(cart.mem[BASE:BASE+SIZE]==data,"data mismatch")
                    audit([json.loads(line) for line in log.getvalue().splitlines()],"full")
            require(len(list(archive.glob("*/Practice")))==1,"game IDs differ")
    print("PASS: v0.5.1 <-> v0.5.2 bidirectional storage migration, base SNES and Super FX")
if __name__=="__main__":
    asyncio.run(check())
