#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Loopback integration tests for the Plus31 0.5.1 direct mode, Python >=3.10.

Run python -B direct04.py PATH_TO_CLI [case ...]. Requires websockets 16.
The only endpoint is a private loopback WebSocket. The memory, card, controller,
gameplay samples and firmware timings are synthetic. No device, game, real save
files or human input are used. The CPU subset model executes the exact client
images sent by the application. The PadSelect modes here are a behavioral
model only, not the actual patch. See cpu04.py for CPU model limitations.
"""
import asyncio
from dataclasses import dataclass, field
import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import time

from websockets.asyncio.server import serve
from websockets.exceptions import ConnectionClosed

HERE=Path(__file__).resolve().parent
for folder in (HERE, HERE/'cpu', HERE.parent/'cpu', HERE.parent/'plus31'/'cpu', HERE.parent/'plus31'):
    if (folder/'cpu04.py').is_file():
        sys.path.insert(0,str(folder))
        break
import cpu04 as cpu

NB, CFG, G, CS = 0xff41c0, 0xff0100, 0xff0710, 0xfe1000
CLOCK, SEL, AREA, SPAN = 0xf90440, 0xdf0040, 0xdf0100, 352
BASE, SIZE = 0xf00000, 0x50000
PATCH, COUNT, PAD = 0x2ad8, 0x2bff, 0x2bf0
DIAG, SRC = 0xff0c00, 0xff07e2
AJR, TAG = 0xf90700, CFG+0xb8
SLOT_SIG, SLOT_INIT = 0xc1f516, 0xc0b22a
SAVE, LOAD = 0x1010, 0x1020
SLOT = {1:0x2800,2:0x2100,3:0x2400,4:0x2200}
SLOT_TABLE = b'P2SLOT01'+struct.pack('<4H',*SLOT.values())
SLOT_CALL = bytes.fromhex('22 26 f5 c1')
INITIAL = bytes((13+i*11)&255 for i in range(SPAN))
DISPATCH = bytes.fromhex('af1242001012af4000dff00cc901d0045c0001df5c8008df6b')
DEVICE = 'SD2SNES COM6'


def u16(buf,addr,value):
    struct.pack_into('<H',buf,addr,value&65535)


def image(name):
    return hashlib.shake_256(('synthetic-practice-point:'+name).encode('utf-8')).digest(SIZE)


@dataclass
class Session:
    writes: list = field(default_factory=list)
    operations: list = field(default_factory=list)
    state_reads: int = 0
    readbacks: int = 0
    complete_reads: int = 0
    written: int = 0
    readback_ok: bool = True
    pending: tuple | None = None
    loading: bool = False
    before: int = 0
    first_put: bool = False
    slot_reads: set = field(default_factory=set)
    after_install: set = field(default_factory=set)


class DirectDevice:
    """Connection-independent device memory, with one transfer ledger per job."""
    def __init__(self,case='ok',slot=4,mask=15,flag=0x55,resident=None,ajr=1):
        self.mem,self.cmd=bytearray(1<<24),bytearray(1<<16)
        m,c=self.mem,self.cmd
        self.live=image('first scene')
        self.sd={k:image('card slot '+str(k)) for k in SLOT if mask&(1<<(k-1))}
        if resident is None: resident=slot if slot in self.sd else 0
        m[BASE:BASE+SIZE]=self.sd[resident] if resident else image('stale')
        self.seq=0
        self.path='/MW.smc'
        self.version='3.1'
        self.devices=[DEVICE]
        h=0x7fc0
        m[h:h+21]=b'PRACTICE'.ljust(21)
        m[h+21:h+28]=bytes([0x20,0,10,0,0,1,0])
        u16(m,h+60,0x8000)
        checksum=(sum(m[:0x100000])+510)&0xffff
        struct.pack_into('<HH',m,h+28,checksum^0xffff,checksum)
        m[NB:NB+32]=bytes.fromhex('4e 42 02 02 00 02 02 08 00 00 00 00 00 00 00 00 a0 00 c0 00 60 00 c0 01 7f bf 00 01 ff 00 00 00')
        self.string(160,self.version,32)
        self.string(192,self.path,256)
        self.event(1,1)
        self.event(2,2,2)
        if flag!=0x55 and 4 in self.sd: self.record_save()
        for off in (17,18,0xa3,0xa5,0x13d,0x1d3,0x264): m[CFG+off]=1
        for off in (CFG+0x147,0xff0704): u16(m,off,0x4230)
        for off in (CS+2,CFG+0xa6): struct.pack_into('<HH',m,off,SAVE,LOAD)
        for off in (CS+16,CFG+0xaa): u16(m,off,0x2000)
        m[CFG+0xa4]=m[CS+14]=10
        m[CS+15],m[CS+18],m[CS+19]=slot,1,flag
        m[G],m[G+1],m[G+5],m[G+6],m[G+11]=1,0xa5,1,mask,resident
        if flag!=0x55: u16(m,DIAG+2,LOAD if flag==1 else SAVE)
        m[0xc0ff02:0xc0ff09]=bytes.fromhex('53 32 02 09 34 12 c1')
        m[0xc80000:0xc80005]=b'IGMN\x05'
        m[0xdf0000:0xdf0000+len(DISPATCH)]=DISPATCH
        m[SEL+1]=0x5a
        m[AREA:AREA+SPAN]=INITIAL
        c[0x2bc0:0x2bc8]=bytes.fromhex('53 ac 03 01 01 00 00 00')
        c[0x2a18:0x2a1c]=bytes.fromhex('22 34 12 c1')
        c[PATCH:PATCH+7]=bytes.fromhex('22 00 00 df ea ea 60')
        c[COUNT],c[0x2bfc]=1,1
        m[AJR]=ajr
        self.idle_pad=1 if ajr&1 else 0
        u16(c,PAD,self.idle_pad)
        u16(m,CS+8,self.idle_pad)
        self.set_case(case)
        self.trace,self.errors,self.sessions=[],[],[]
        self.pulses,self.writes,self.uploads,self.loaded=[],[],[],[]
        self.sources=[]
        self.images,self.operations,self.published=[],[],[]
        self.action=None
        self.armed=self.verified=False
        self.pulse=None
        self.file_reads=self.connections=0
        self.start=time.monotonic()
        self.frame=0

    def set_case(self,case):
        self.case=case
        m,c=self.mem,self.cmd
        if case=='lag': u16(m,CS+8,0) # a delayed gate, no pre-existing marker
        # PadSelect 0.1.0 game mirrors, not physical inputs.
        if case in ('mode1','bad-tag-mode1'): m[CFG+0xa3]=m[CS+18]=3
        if case in ('mode2','bad-tag-mode1'):
            m[TAG]=0xa5
            m[SLOT_SIG:SLOT_SIG+16]=bytes(16)
            m[SLOT_INIT:SLOT_INIT+4]=bytes(4)
        # Proposed PadSelect P2SLOT01 ABI. This fixture models the interface,
        # not a patched ROM. Both the descriptor and call site must agree.
        if case.startswith('mode2-slots'):
            m[TAG]=0xa5
            m[SLOT_SIG:SLOT_SIG+16]=SLOT_TABLE
            m[SLOT_INIT:SLOT_INIT+4]=SLOT_CALL
            if case=='mode2-slots-stale': m[SLOT_INIT:SLOT_INIT+4]=bytes(4)
            if case=='mode2-slots-call-only': m[SLOT_SIG:SLOT_SIG+16]=bytes(16)
            if case.startswith('mode2-slots-flip-'):
                offset=int(case.split('-')[-1])
                m[SLOT_SIG+offset if offset<16 else SLOT_INIT+offset-16]^=1
            if case=='mode2-slots-wrong-tag': m[TAG]=0x42
            if case=='mode2-slots-wrong-cfg': m[CFG+0xa3]=3
            if case=='mode2-slots-wrong-ctrl': m[CS+18]=3
            if case=='mode2-slots-disabled': m[CFG+0x1d3]=0
            if case=='mode2-slots-remap': u16(m,CS+16,0x4000)
        if case=='bad-tag': m[TAG]=0x42
        if case=='cfg3-only': m[CFG+0xa3]=3
        if case=='ctrl3-only': m[CS+18]=3
        if case=='uninitialized5': m[CFG+0xa3]=m[CS+18]=5
        if case=='cfg-mode2': m[CFG+0xa3]=2
        if case=='ctrl-mode2': m[CS+18]=2
        if case=='both-mode3': m[CFG+0xa3]=m[CS+18]=3
        if case=='p2-call-missing': c[0x2a18]=0xea
        if case=='pad2-off': m[CFG+0x1d3]=0
        if case=='pad-held': u16(c,PAD,0x41)
        if case=='pad2-held': u16(m,SRC+2,0x8000)
        if case=='ra-off': m[NB+6]|=16; m[0xff0364]=0
        if case=='hardcore': m[NB+6]|=8; m[0xff0365]=1
        if case=='super-fx': m[G+4]=1; m[NB+6]|=4
        if case=='host': m[NB+448:NB+450]=b'HS'
        if case=='wrong-count': c[COUNT]=2
        if case=='bad-entry': c[PATCH]=0x60
        if case=='selector': m[SEL]=1
        if case=='watchdog': m[DIAG+1]=1
        if case=='flag54': m[CS+19]=0x54
        if case=='flag55-combo': u16(m,DIAG+2,SAVE)
        if case=='remap': u16(m,CS+2,0x50)
        if case=='slot-busy': m[CS+15]|=0x80
        if case=='busy': m[CS+12]=1
        if case=='cold':
            u16(m,CS,0x0101)
            m[CS+13]=0x55
            m[DIAG:DIAG+4]=b'\x55'*4
        if case=='menu-off': m[CFG+0x13d]=m[G]=0
        if case=='menu': m[NB+3]=1
        if case=='no-device': self.devices=[]
        if case=='two-devices': self.devices.append('SD2SNES COM7')
        if case=='wrong-fw': self.version='3.0'

    def string(self,off,value,size):
        self.mem[NB+off:NB+off+size]=value.encode()[:size-1].ljust(size,b'\0')

    def event(self,kind,mode,arg=0):
        at=NB+32+8*(self.seq%8)
        self.seq=(self.seq+1)&0xffffffff
        struct.pack_into('<BBHI',self.mem,at,kind,mode,self.seq&0xffff,arg)
        struct.pack_into('<I',self.mem,NB+8,self.seq)

    def record_save(self):
        self.event(4,2,0x402)
        self.string(96,'MW04.state',64)

    def check(self,ok,why):
        if not ok: raise ValueError(why)

    def tick(self):
        now=int(60*(time.monotonic()-self.start))
        while self.armed and self.frame<now:
            self.frame+=1
            u16(self.mem,CLOCK,self.frame+0xffe0)
            self.step(self.frame-self.fired)
        self.frame=now
        if self.case!='no-clock': u16(self.mem,CLOCK,self.frame+0xffe0)

    def step(self,age):
        m,c,client=self.mem,self.cmd,self.action
        op=client.removeprefix('p1_')
        port=1 if client.startswith('p1_') else 2
        if not m[SEL]:
            if self.pulse is not None:
                dt=age-self.pulse
                if op.startswith('switch'):
                    if dt<6 or self.case=='stuck-switch': return
                    slot=int(op[-1])
                    m[CS+15]=slot
                    if slot in self.sd:
                        m[BASE:BASE+SIZE]=self.sd[slot]
                        m[G+11]=0 if self.case=='lost-residency' else slot
                    # Firmware leaves prior residency and bytes on empty slots.
                    if self.case=='mode2-slots-loss-selected': m[SLOT_SIG]=0
                    self.pulse=None
                else:
                    m[CS+12]=1 if dt<=12 else dt-11 if dt<27 else 0
                    if dt<=12: return
                    if op=='save4' and not self.event_done and dt>=(42 if self.case=='late-event' else 13):
                        self.event_done=True
                        self.sd[4]=self.live
                        m[BASE:BASE+SIZE]=self.live
                        m[G+6]|=8
                        m[G+11]=4
                        if self.case=='wrong-event': self.event(4,2,0x302)
                        elif self.case!='missing-event': self.record_save()
                        if self.case=='extra-event': self.record_save()
            u16(c,PAD,self.idle_pad)
            u16(m,CS+8,self.idle_pad)
            u16(m,SRC,0)
            u16(m,SRC+2,0)
            return
        if self.case=='no-callback': return
        self.check(age<=10,'unbounded callback')
        self.check(m[AREA:AREA+320]==cpu.ROMS[client],'modified CPU image')
        u16(c,PAD,self.idle_pad)
        u16(m,SRC,0)
        if age==3:
            if self.case=='physical': u16(c,PAD,0x41)
            if self.case=='physical2': u16(m,SRC+2,0x8000)
            if self.case=='change-slot': m[CS+15]=2
            if self.case=='change-ctrl': m[CS+19]^=1
            if self.case=='change-resident': m[G+11]=0
        cells={SEL:m[SEL],SEL+1:m[SEL+1]}
        for addr in cpu.READ_WORDS:
            source=c if addr==PAD else m
            cells[addr],cells[addr+1]=source[addr],source[addr+1]
        writes=cpu.execute(cells,0xfd,client)
        for addr,val in writes:
            cpu.store(c if addr==PAD else m,addr,val,cpu.ALLOWED[addr])
        if not any(addr==PAD for addr,_ in writes): return
        pad=cpu.word(c,PAD)
        self.check(pad in (0,1,cpu.PULSES[client]) and cpu.word(m,SRC)==port-1,
                   'invalid P%d publication'%port)
        self.check(cpu.word(m,SRC+2)==0,'physical port altered')
        self.published[-1].append(pad)
        pulse=pad==cpu.PULSES[client]
        if pulse:
            self.check(self.pulse is None and not m[SEL] and self.accepted[-2:]==[1,0],'gesture without handshake')
            self.pulses.append(pad)
            self.sources.append(cpu.word(m,SRC)+1)
            if m[CS+18]==3:
                self.check(port==1 and m[TAG]==0,'PadSelect 1P mismatch')
            if m[TAG]==0xa5:
                slots=(m[SLOT_SIG:SLOT_SIG+16]==SLOT_TABLE and m[SLOT_INIT:SLOT_INIT+4]==SLOT_CALL)
                self.check(port==2 and m[AJR]&1 and m[CFG+0xa3]==m[CS+18]==1 and
                           (pad in (SAVE,LOAD) or (slots and pad in SLOT.values())),
                           'unsupported PadSelect 2P action')
        if self.case=='closed': return
        if self.case=='no-neutral' and not pad: return
        if pulse and (self.case=='miss-pulse' or self.case=='miss-'+op): return
        # On auto-joypad games a marker can coincide with the real pad.
        # The final confirmation may then reread 4218 and discard the pulse.
        if port==1 and pulse and self.case=='p1-recheck':
            u16(m,DIAG+2,pad)
            u16(m,CS+8,self.idle_pad)
            m[DIAG]+=1
            return
        if self.gate:
            self.accepted.append(pad)
            u16(m,CS+8,pad)
            if pulse:
                self.pulse=age
                u16(m,DIAG+2,pad)
                u16(m,CS+6,~pad)
                if op.startswith('switch'):
                    m[CS+15]=int(op[-1])|0x80
                else:
                    if self.case!='stuck55': m[CS+19]=int(op=='load4')
                    m[CS+12]=1
                    if op=='load4':
                        self.live=bytes(m[BASE:BASE+SIZE])
                        self.loaded.append(self.live)
        if pad==1 and age>=(7 if self.case in ('lag','stale-idle') else 1): self.gate=True

    def install(self,s,b):
        m=self.mem
        client=next((key for key,code in cpu.ROMS.items() if b[:320]==code),None)
        self.check(client is not None,'unknown CPU image')
        op=client.removeprefix('p1_')
        self.check(not m[SEL] and m[AREA:AREA+SPAN]==INITIAL,'unowned installation')
        self.check(b[320:326]==bytes(6) and b[328:330]==bytes(2),'stale markers')
        mask,resident,ctrl,prior=struct.unpack_from('<HHHH',b,330)
        self.check(prior==m[CS+15] and b[338:342]==b'P204','wrong slot snapshot or client tag')
        self.check((mask,resident,ctrl)==(m[G+6],m[G+11],cpu.word(m,CS+18)),'wrong save-state snapshot')
        self.check(ctrl&0xff in (1,3) and ctrl>>8 in (0,1,0x55),'invalid control pair')
        if op.startswith('switch'):
            self.check(prior==m[CS+15] and prior!=int(op[-1]),'invalid switch snapshot')
        else:
            self.check(m[CS+15]==4,'save or load outside 4')
        if op=='load4':
            self.check(m[G+11]==4 and m[G+6]&8,'load with stale slot 4')
            self.check(s.written==s.readbacks==s.complete_reads==SIZE and s.readback_ok,
                       'load before verified upload')
            s.loading=True
        self.check(op not in [name.removeprefix('p1_') for name in s.operations],'operation retried')
        s.operations.append(client)
        self.images.append(b)
        self.operations.append(client)
        self.published.append([])
        self.action,self.verified=client,False
        self.armed=self.gate=self.event_done=False
        self.pulse,self.accepted=None,[]
        s.after_install.clear()
        if self.case=='mode2-slots-loss-install': m[SLOT_INIT]=0
        if self.case=='mode2-slots-loss-return' and op=='switch2': m[SLOT_SIG]=0
        return 'install'

    def restore(self,b):
        self.check(b==INITIAL and not self.mem[SEL] and self.mem[AREA:AREA+320]==self.images[-1][:320],
                   'unowned restore')
        self.check(not self.mem[CS+12] and not (self.mem[CS+15]&128),'restore while busy')
        self.armed=False
        self.action=None
        return 'restore'

    async def state_put(self,ws,s,addr,data):
        m=self.mem
        self.check(self.action is None and not s.loading and not m[CS+12] and m[CS+15]==m[G+11]==4
                   and m[G+6]&8,'unsafe state transfer')
        self.check(addr==BASE+s.written and s.pending is None and s.readback_ok,'repeat or unchecked block')
        m[addr:addr+len(data)]=data
        s.pending=(addr,len(data))
        s.written+=len(data)
        if s.written==SIZE: self.uploads.append(bytes(m[BASE:BASE+SIZE]))
        if not s.first_put:
            s.first_put=True
            if self.case=='overlay-after-put': m[G+11]=0
            if self.case=='mode2-slots-loss-upload': m[SLOT_INIT]=0
            if self.case=='switch-after-put': m[CS+15]=2
            if self.case=='event-after-put': self.event(4,2,0x101)
            if self.case=='game-after-put':
                self.path='/Other.smc'
                self.string(192,self.path,256)
                self.event(2,2,2)
            if self.case=='menu-after-put': m[NB+3]=1
        return 'state'

    async def put(self,ws,s,bank,addr,n):
        self.check(bank=='SNES','write to CMD')
        state=BASE<=addr<addr+n<=BASE+SIZE
        self.check((addr,n) in ((AREA,SPAN),(SEL,1)) or state,'write outside allowed areas')
        data=bytearray()
        while len(data)<n:
            d=await asyncio.wait_for(ws.recv(),5)
            self.check(isinstance(d,bytes) and 0<len(d)<=n-len(data),'unexpected binary payload')
            data+=d
            if state and self.case=='cut-write':
                self.mem[addr:addr+1]=d[:1]
                s.written=1
                ws.transport.abort()
                return
        self.tick()
        b=bytes(data)
        if state: label=await self.state_put(ws,s,addr,b)
        elif addr==AREA: label=self.install(s,b) if self.action is None else self.restore(b)
        elif b==b'\x01':
            self.check(self.action and self.verified and not self.armed and not self.mem[SEL],'invalid arm')
            if self.case.startswith('mode2-slots') and s.before!=4:
                self.check(s.after_install=={SLOT_SIG,SLOT_INIT},'no fresh slot ABI check before arm')
            self.armed=True
            self.fired=self.frame
            label='arm'
        else:
            self.check(b==b'\x00' and self.armed and self.mem[SEL]==1,'invalid disarm')
            label='disarm'
        self.mem[addr:addr+n]=b
        self.writes.append(label)
        s.writes.append(label)

    async def get(self,ws,s,bank,addr,n):
        self.tick()
        buf=self.cmd if bank=='CMD' else self.mem
        if addr==AJR: self.check(bank=='SNES' and n==1,'wrong $4200 shadow read')
        if addr in (SLOT_SIG,SLOT_INIT):
            self.check(bank=='SNES' and n==(16 if addr==SLOT_SIG else 4),'wrong slot ABI read')
            s.slot_reads.add(addr)
            if self.action is not None and not self.armed: s.after_install.add(addr)
        self.check(0<=addr<addr+n<=len(buf) and n<=SIZE,'read outside device')
        if self.case=='cable' and self.armed:
            ws.transport.abort()
            return
        data=bytes(buf[addr:addr+n])
        if bank=='SNES' and addr==AREA and self.action:
            if self.case=='bad-readback': data=bytes([data[0]^1])+data[1:]
            if data==self.images[-1]: self.verified=True
        if bank=='SNES' and BASE<=addr<addr+n<=BASE+SIZE:
            if s.pending:
                self.check(s.pending==(addr,n),'missing immediate block verification')
                s.pending=None
                s.readbacks+=n
                if self.case=='corrupt': s.readback_ok=False
            elif s.written==SIZE:
                self.check(addr==BASE+s.complete_reads,'noncontiguous final readback')
                s.complete_reads+=n
                if self.case=='corrupt-final': s.readback_ok=False
            elif not s.written:
                s.state_reads+=n
                if self.case=='drift' and s.state_reads>SIZE:
                    data=bytes([data[0]^1])+data[1:]
                if self.case=='uniform': data=b'\xff'*n
            if not s.readback_ok: data=bytes([data[0]^1])+data[1:]
            if self.case=='cut-read':
                await ws.send(data[:min(512,n//2)])
                ws.transport.abort()
                return
        for i in range(0,n,1024): await ws.send(data[i:i+1024])

    async def handle(self,ws):
        self.connections+=1
        s=Session(before=self.mem[CS+15])
        self.sessions.append(s)
        attached=False
        try:
            self.check(not ws.request.headers.get_all('Origin'),'unexpected browser request')
            async for text in ws:
                self.check(isinstance(text,str),'unexpected binary message')
                req=json.loads(text)
                self.trace.append(req)
                op,args,bank=req['Opcode'],req.get('Operands',[]),req.get('Space','SNES')
                if op=='DeviceList': res=self.devices
                elif op=='Attach':
                    self.check(len(args)==1 and args[0] in self.devices,'wrong device')
                    attached=True
                    continue
                elif op=='Name': continue
                elif op=='AppVersion': res=['QUsb2Snes-0.7.42']
                elif op=='Close': return
                elif not attached: raise ValueError('not attached')
                elif op=='Info': res=[self.version,'SD2SNES',self.path,'FEAT_213F','HAS_EXTENDED_LIST']
                elif op=='GetFile':
                    self.check(args==['/sd2snes/states/MW/MW04.state'] and 4 in self.sd,'wrong card path')
                    self.file_reads+=1
                    await ws.send(json.dumps({'Results':['50000']}))
                    for i in range(0,SIZE,977): await ws.send(self.sd[4][i:i+977])
                    continue
                elif op in ('GetAddress','PutAddress'):
                    self.check(len(args)==2 and not req.get('Flags') and bank in ('CMD','SNES'),'invalid address command')
                    addr,n=(int(v,16) for v in args)
                    method=self.get if op=='GetAddress' else self.put
                    await method(ws,s,bank,addr,n)
                    if ws.transport.is_closing(): return
                    continue
                else: raise ValueError('unexpected opcode '+op)
                await ws.send(json.dumps({'Results':res}))
        except ConnectionClosed:
            pass
        except Exception as err:
            self.errors.append((self.action,repr(err),self.trace[-1:]))
            await ws.close(1008,'unexpected mock request')


# CLI tests are independent of the archive, GUI, and controller-based modes.
# Per-case values: save/load and slot ports, initial slot, action, emulation, AJR.
# Keep the original 88 cases without an explicit pair to exercise the defaults.
PORT_OK={
    **{f'ports-{ports}-{action}-{slot}':(ports,slot,action,'ok',0)
       for ports in ('11','12','21','22') for slot in (1,2,3)
       for action in ('make','push')},
    'p1-capture':('21',2,'pull','ok',0),
    'p2-capture':('12',3,'pull','ok',1),
    'mode1-make':('11',1,'make','mode1',0),
    'mode1-load':('11',2,'push','mode1',0),
    'mode1-selected4':('12',4,'make','mode1',0),
    'mode1-pull':('21',3,'pull','mode1',0),
    'mode2-make':('22',4,'make','mode2',0x81),
    'mode2-load':('22',4,'push','mode2',1),
    **{f'slots-{action}-{n}':('22',n,action,'mode2-slots',0x81)
       for n in SLOT for action in ('make','push','pull')},
    'slots-scan':('22',1,'scan','mode2-slots',1),
    'slots-pull-unused-pad':('12',1,'pull','mode2-slots',1),
    'slots-make-unused-slotpad':('21',4,'make','mode2-slots',1),
    'slots-make-empty4':('22',1,'make','mode2-slots',1),
    'slots-make-all-empty':('22',2,'make','mode2-slots',1),
    'slots-push-empty-return':('22',3,'push','mode2-slots',1),
    'slots-pull-empty-return':('22',2,'pull','mode2-slots',1),
}
PORT_BLOCK={
    **{f'mode2-noslot-{action}-{n}':('22',n,action,'mode2',1)
       for n in (1,2,3) for action in ('make','push','pull')},
    'mode2-wrongpad':('12',4,'make','mode2',1),
    'mode2-wrongpad-load':('11',4,'push','mode2',1),
    'mode2-wrongslot':('21',1,'make','mode2',1),
    'mode2-ajr-off':('22',4,'push','mode2',0x80),
    'mode1-wrongpad':('21',4,'push','mode1',0),
    'mode1-wrongslot':('12',1,'make','mode1',0),
    'mode1-wrongslot-pull':('12',3,'pull','mode1',0),
    'tag-mode1':('11',2,'make','bad-tag-mode1',0),
    'tag-unknown':('22',4,'push','bad-tag',1),
    'ctl-only':('11',2,'make','ctrl3-only',0),
    'cfg-only':('11',4,'push','cfg3-only',0),
    'mode2-before-init':('22',4,'push','uninitialized5',1),
    'p1-disabled':('11',1,'make','pad2-off',0),
    **{f'slots-wrongpad-{action}-{n}':('12',n,action,'mode2-slots',1)
       for n in (1,4) for action in ('make','push')},
    **{f'slots-wrongslot-{action}':('21',2,action,'mode2-slots',1)
       for action in ('make','push','pull')},
    **{f'slots-ajr-off-{action}':('22',3,action,'mode2-slots',0x80)
       for action in ('make','push','pull')},
    **{f'slots-{fault}':('22',1,'make','mode2-slots-'+fault,1)
       for fault in ('stale','call-only','wrong-tag','wrong-cfg','wrong-ctrl','disabled','remap')},
    # Flip one bit at every byte position, including all four directions,
    # the complete version, and the opcode, address and bank of the call.
    **{f'slots-flip-{i}':('22',2,'push','mode2-slots-flip-'+str(i),1)
       for i in range(20)},
    'slots-push-empty4':('22',2,'push','mode2-slots',1),
    'slots-pull-empty4':('22',1,'pull','mode2-slots',1),
}
PORT_MISS={
    'p1-recheck-make':('12',4,'make','p1-recheck',1),
    'p1-recheck-load':('12',4,'push','p1-recheck',1),
    'p1-recheck-slot':('21',2,'push','p1-recheck',1),
    'p1-no-marker':('12',4,'make','closed',0),
    'p1-no-neutral':('12',4,'make','no-neutral',0),
}
PORT_LOSS={
    'slots-loss-install':('22',1,'make','mode2-slots-loss-install',1),
    'slots-loss-selected':('22',3,'push','mode2-slots-loss-selected',1),
    'slots-loss-upload':('22',2,'push','mode2-slots-loss-upload',1),
    'slots-loss-return':('22',2,'make','mode2-slots-loss-return',1),
}
PORT_TESTS={**PORT_OK,**PORT_BLOCK,**PORT_MISS,**PORT_LOSS}
PREFLIGHT=('cfg-mode2','ctrl-mode2','both-mode3','p2-call-missing',
           'pad2-off','pad-held','pad2-held','ra-off','hardcore','super-fx',
           'host','wrong-count','bad-entry','selector','watchdog','flag54',
           'flag55-combo','remap','slot-busy','busy','cold','menu-off','menu',
           'no-device','two-devices','wrong-fw','no-clock')
INTERRUPT=('stale-idle','physical','physical2','change-slot','change-ctrl','change-resident',
           'closed','no-neutral','miss-pulse','no-callback','bad-readback','cable',
           'wrong-event','extra-event','missing-event','stuck55')
BLOCKED_PUSH=('corrupt','corrupt-final','overlay-after-put','switch-after-put',
              'event-after-put','game-after-put','menu-after-put','cut-write','miss-load4','miss-sticky-load')
REJECT=('missing4-push','missing4-push1','missing4-pull','nonresident-push',
        'nonresident-pull','lost-residency','stuck-switch','miss-switch4',
        'drift','uniform','cut-read')
GOOD=('scan','make1','make2','make3','make4','make-empty4','make-all-empty',
      'push1','push2','push3','push4','push-old1','push-old0','push-return-empty',
      'pull1','pull2','pull3','pull4','late-event','lag','cycle')
PARTIAL=('partial-make','partial-push','partial-pull')
CASES=GOOD+PARTIAL+PREFLIGHT+INTERRUPT+BLOCKED_PUSH+REJECT+('slots-cycle',)+tuple(PORT_TESTS)


def setup(case):
    slot=4
    action='make'
    options={}
    fault='ok'
    if case=='scan': action='scan'
    if case in PREFLIGHT+INTERRUPT or case in ('lag','late-event'): fault=case
    if case in BLOCKED_PUSH: fault,action=case,'push'
    if case=='miss-sticky-load':
        options['flag']=1
        fault='miss-load4'
    if case in PARTIAL: fault,slot,action='miss-switch2',2,case[8:]
    if case in ('drift','uniform','cut-read'): fault,action=case,'pull'
    if case in ('lost-residency','stuck-switch','miss-switch4'):
        fault,slot,action=case,1,'push'
    if case in ('missing4-push','missing4-push1','missing4-pull','make-empty4'):
        options['mask']=7
        if case=='missing4-push1': slot=1
        if case!='make-empty4': action='pull' if case.endswith('pull') else 'push'
    if case=='make-all-empty': options['mask']=0; slot=3
    if case=='push-return-empty': options['mask']=8; slot=1
    if case in ('push-old1','push-old0'): options['flag']=int(case[-1])
    if case.startswith('push-'): action='push'
    if case.startswith('nonresident-'):
        action=case.split('-')[1]
        options['resident']=0
    if case in tuple(a+str(k) for a in ('make','push','pull') for k in SLOT):
        slot,action=int(case[-1]),case[:-1]
    if case in PORT_TESTS:
        _,slot,action,fault,options['ajr']=PORT_TESTS[case]
    if case=='slots-cycle': fault,slot='mode2-slots',2
    if case in ('slots-make-empty4','slots-push-empty4','slots-pull-empty4'): options['mask']=7
    if case=='slots-make-all-empty': options['mask']=0
    if case in ('slots-push-empty-return','slots-pull-empty-return'): options['mask']=8
    if action=='pull': options['flag']=0
    return DirectDevice(fault,slot=slot,**options),action


async def cli(exe,port,action,path,d,expect=True,ports=''):
    import os
    before=len(d.sessions)
    count=len(d.pulses)
    folder=path.parent
    env=dict(os.environ,TMPDIR=str(folder),TMP=str(folder),TEMP=str(folder))
    arguments=[ports] if ports else []
    p=await asyncio.create_subprocess_exec(str(exe),str(port),action,str(path),*arguments,
             cwd=folder,env=env,stdout=asyncio.subprocess.PIPE,stderr=asyncio.subprocess.PIPE)
    try:
        out,err=await asyncio.wait_for(p.communicate(),45)
    finally:
        if p.returncode is None:
            p.kill()
            await p.wait()
    log=(out+err).decode('utf-8','replace')
    try:
        assert not d.errors,d.errors
        partial=expect in ('partial','blocked-return')
        expected_rc=3 if partial else 0 if expect else 1
        assert p.returncode==expected_rc,('unexpected result',action,p.returncode,'expected',expected_rc)
        runs=d.sessions[before:]
        assert 1<=len(runs)<=2,len(runs)
        assert not runs[0].writes,'scan must be read-only'
        if expect: assert len(runs)==(1 if action=='scan' else 2)
        if expect and d.mem[TAG]==0xa5:
            assert all(job.slot_reads=={SLOT_SIG,SLOT_INIT} for job in runs),'missing slot ABI probe'
            status='UNAVAILABLE' if d.case=='mode2' else 'P2SLOT01'
            assert 'PADSELECT_SLOT='+status in log,'missing slot ABI diagnostic'
        if action=='scan': return
        s=runs[-1]
        emitted=d.pulses[count:]
        routing=ports or '22'
        assert d.sources[count:]==[int(routing[pad in SLOT.values()]) for pad in emitted], \
            (routing,emitted,d.sources[count:])
        for client in s.operations:
            assert (1 if client.startswith('p1_') else 2)==int(routing['switch' in client]), \
                ('unrequested port',routing,client)
        assert len(set(emitted))==len(emitted),'gesture retried'
        if not expect:
            assert not (action in ('make','pull') and path.exists()),'failed action published a state'
            assert LOAD not in emitted or d.case in ('miss-load4','p1-recheck'),'unsafe load'
            return
        slot=s.before
        expected={'make':[SAVE],'pull':[],'push':[LOAD]}[action]
        if slot!=4:
            expected=[SLOT[4]]+expected
            if expect!='blocked-return': expected.append(SLOT[slot])
        assert emitted==expected,(emitted,expected)
        if partial:
            assert 'DIRECT_RESULT=PARTIAL' in log and 'RESTORE_RESULT=STOP' in log
        else:
            assert 'DIRECT_RESULT=PASS' in log and 'RESTORE_RESULT=PASS' in log
        assert d.mem[CS+15]==(4 if partial else slot) and not d.mem[CS+12] and not d.mem[SEL]
        if expect=='blocked-return':
            assert s.operations==['switch4','save4','switch2'] and s.writes.count('install')==3
        else:
            assert d.mem[AREA:AREA+SPAN]==INITIAL and d.action is None
            assert s.writes.count('install')==s.writes.count('restore')==len(expected)
        assert s.writes.count('arm')==len(expected)
        if action=='push':
            assert s.readback_ok and s.readbacks==s.written==s.complete_reads==SIZE
            assert d.uploads[-1]==path.read_bytes()==d.live==d.loaded[-1]
        else:
            assert not s.written and s.state_reads>=2*SIZE,('incomplete capture',s.state_reads)
            assert path.is_file() and path.stat().st_size==SIZE
        if slot!=4 and not partial:
            if slot in d.sd:
                assert d.mem[G+11]==slot and d.mem[BASE:BASE+SIZE]==d.sd[slot],'original not resident'
            else:
                assert d.mem[G+11]==4,'empty return slot changed residency'
    except AssertionError:
        print('Failure:',d.case,action,'after',d.operations,'pulses',d.pulses,
              '\n',log[-1600:],'\nlast requests',d.trace[-4:],flush=True)
        raise


async def cycle(exe,port,d,folder):
    # Six independent captures, then repeated loads in a non-chronological
    # order, including two consecutive loads of the very same practice point.
    seq=d.seq
    slot=d.mem[CS+15]
    others={k:v for k,v in d.sd.items() if k!=4}
    points=[]
    for i in range(6):
        d.live=image('practice point '+str(i))
        path=folder/('point-'+str(i)+'.state')
        await cli(exe,port,'make',path,d)
        assert d.live==path.read_bytes()==d.sd[4]
        assert d.seq==seq+i+1
        points.append(path)
    states=[p.read_bytes() for p in points]
    assert len(set(states))==6
    order=[3,1,1,5,2,4,0]
    for i in order:
        d.live=image('outside the checkpoint')
        await cli(exe,port,'push',points[i],d)
        assert d.live==states[i] and d.sd[4]==states[-1] and d.seq==seq+6
    assert d.loaded==[states[i] for i in order] and d.uploads==d.loaded
    pull=folder/'resident.state'
    await cli(exe,port,'pull',pull,d)
    # F7 at 4 captures the last uploaded state. From another slot, selecting
    # 4 first reloads its SD file, which must still be the last F9 capture.
    assert pull.read_bytes()==states[0 if slot==4 else -1] and d.sd[4]==states[-1]
    assert {k:v for k,v in d.sd.items() if k!=4}==others
    if slot==4: assert d.pulses==[SAVE]*6+[LOAD]*7
    else:
        start,end=SLOT[4],SLOT[slot]
        assert d.pulses==[start,SAVE,end]*6+[start,LOAD,end]*7+[start,end]
        assert d.sources==[2]*len(d.pulses)


async def test(exe,case):
    d,action=setup(case)
    async with serve(d.handle,'127.0.0.1',0,compression=None,close_timeout=1) as srv:
        port=srv.sockets[0].getsockname()[1]
        with tempfile.TemporaryDirectory() as temp:
            folder=Path(temp).resolve()
            if case in ('cycle','slots-cycle'):
                await cycle(exe,port,d,folder)
            else:
                path=folder/'point.state'
                old=dict(d.sd)
                seq=d.seq
                if action=='push': path.write_bytes(image('imported point'))
                ports=PORT_TESTS[case][0] if case in PORT_TESTS else ''
                expected='partial' if case in PARTIAL else (case in GOOD or case in PORT_OK)
                if case=='slots-loss-return': expected='blocked-return'
                await cli(exe,port,action,path,d,expected,ports)
                if expected:
                    if action=='make':
                        assert d.sd[4]==d.live==path.read_bytes() and d.seq==seq+1
                        assert all(d.sd[k]==data for k,data in old.items() if k!=4)
                    else:
                        assert d.sd==old and d.seq==seq
                    if action=='pull': assert path.read_bytes()==old[4]
                if case in PORT_LOSS:
                    assert not d.loaded and not d.mem[SEL]
                    if case=='slots-loss-install':
                        assert d.operations==['switch4'] and not d.pulses and 'arm' not in d.writes
                    if case in ('slots-loss-selected','slots-loss-upload'):
                        assert d.operations==['switch4'] and d.pulses==[SLOT[4]] and d.mem[CS+15]==4
                        # The identifier disappears after block one. No
                        # further writes, load request or automatic retry.
                        amount=0x8000 if case=='slots-loss-upload' else 0
                        assert d.sessions[-1].written==d.sessions[-1].readbacks==amount
                        assert not d.uploads
                    if case!='slots-loss-return': assert d.sd==old and d.seq==seq
                if case in PREFLIGHT or case in PORT_BLOCK or case.startswith(('nonresident-','missing4-')):
                    assert not d.writes and not d.pulses and not d.uploads
                if case in ('mode2-make','mode2-load','mode2-ajr-off','p1-recheck-make',
                            'p1-recheck-load','p1-recheck-slot','mode1-pull'):
                    assert any(r['Opcode']=='GetAddress' and r.get('Space')=='SNES' and
                               tuple(int(arg,16) for arg in r['Operands'])==(AJR,1) for r in d.trace)
                if case in PORT_MISS:
                    assert d.sd==old and not d.loaded and len(d.operations)==1
                    if case=='p1-recheck-slot': assert d.pulses==[SLOT[4]] and not d.uploads
                    elif case=='p1-recheck-load': assert d.pulses==[LOAD] and len(d.uploads)==1
                    elif case=='p1-recheck-make': assert d.pulses==[SAVE]
                    else: assert not d.pulses
                if case in BLOCKED_PUSH:
                    assert d.sessions[-1].written>0 and not d.loaded
                    assert not d.pulses or case in ('miss-load4','miss-sticky-load')
                    assert d.sd==old
                if case in ('physical','physical2','change-slot','change-ctrl','change-resident',
                            'closed','no-neutral','no-callback','cable','bad-readback','stale-idle'):
                    assert d.operations==['save4'] and not d.pulses
                if case in ('lost-residency','stuck-switch','miss-switch4'):
                    assert d.pulses==[SLOT[4]] and not d.sessions[-1].written
                if case in ('wrong-event','extra-event','missing-event','miss-pulse','stuck55'):
                    assert d.pulses==[SAVE] and not d.sessions[-1].state_reads
                if case in ('drift','uniform','cut-read'):
                    assert d.sessions[-1].state_reads>0 and not d.writes
    assert not d.errors,d.errors
    print(case,'PASS',len(d.sessions),'sessions',len(d.trace),'requests',
          ' '.join(f'P{src}/{p:04X}' for src,p in zip(d.sources,d.pulses)) or '(no pulse)',flush=True)


async def main():
    if len(sys.argv)<2 or not __debug__: raise SystemExit(__doc__)
    exe=Path(sys.argv[1]).resolve(strict=True)
    cases=tuple(sys.argv[2:]) or CASES
    assert set(cases)<=set(CASES),'unknown test'
    sem=asyncio.Semaphore(4)
    async def run(name):
        async with sem: await test(exe,name)
    results=await asyncio.gather(*(run(case) for case in cases),return_exceptions=True)
    errors=[(case,repr(r)) for case,r in zip(cases,results) if r is not None]
    assert not errors,errors
    print(f'{len(cases)}/{len(cases)} direct integration tests passed')


if __name__=='__main__': asyncio.run(main())
