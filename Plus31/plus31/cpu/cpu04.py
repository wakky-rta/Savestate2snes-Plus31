#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""CPU checks for the twelve fixed offline Plus31 v0.5.0 practice clients.

Run python -B cpu04.py [save4|load4|switch1|switch2|switch3|switch4 ...].
Prefix any operation with p1_ for its 1P variant. No arguments tests all twelve.
Only reads sibling .inc files. No USB, SD card, game or console access.
Models native 65816, M=1 on entry. The emulator checks a single callback's
opcodes and register behaviour, not firmware timing or the game's response.
For integration: execute(mem, p0, operation) returns ordered writes, mutating
the passed test memory. Seed SEL+1 with the sentinel 0x5a. Caller supplies
READ_WORDS from the mocked RAM and CMD banks (P1 is in CMD). Run serially.
"""
import hashlib
from pathlib import Path
import random
import re
import sys

HERE = Path(__file__).resolve().parent
PULSES = {'save4':0x1010, 'load4':0x1020, 'switch1':0x2800, 'switch2':0x2100,
          'switch3':0x2400, 'switch4':0x2200}
PULSES.update({'p1_'+name:value for name,value in PULSES.items()})
if not __debug__:
    raise SystemExit("Run without -O to enable CPU checks.")


def read_image(name):
    lines = (HERE / (name+'.inc')).read_text(encoding="ascii").splitlines()
    assert len(lines)==20 and all(re.fullmatch(r'"[0-9a-fA-F]{32}"', line) for line in lines)
    data = bytes.fromhex("".join(line[1:-1] for line in lines))
    assert len(data) == 320
    return data


ROMS = {name:read_image(name) for name in PULSES}
assert len(set(ROMS.values())) == 12
# The save callback is byte-identical to the version tested on hardware.
assert hashlib.sha256(ROMS['save4']).hexdigest() == '3cf8956a3b0c97cd5bff153e2a7eff5d23bf886853adbe0cadb16f9b9691a0d3'
ACTIVE_OP = 'save4'  # used by local test helpers, not by external callers
CNT, RESULT, WARM, TICK0, PHASE = 0xdf0240, 0xdf0242, 0xdf0244, 0xdf0246, 0xdf0248
OLDMASK, OLDRESIDENT, OLDCTRL, OLDSLOT = 0xdf024a, 0xdf024c, 0xdf024e, 0xdf0250
PRIOR_FLAGS = (0, 1, 0x55)
STAGED, FILES = 0xff071b, 0xff0716
SEL, P1, SRC, P2, NMI = 0xdf0040, 0x2bf0, 0xff07e2, 0xff07e4, 0xf90440
REQ, SAVE, LOAD, CUR, STATE, SLOT, MOD, CTRL = (
    0xfe1000, 0xfe1002, 0xfe1004, 0xfe1008, 0xfe100c, 0xfe100f, 0xfe1010, 0xfe1012)
N, V, M, X, D, Z, C = 128, 64, 32, 16, 8, 2, 1
READ_WORDS = {CNT, RESULT, WARM, PHASE, TICK0, OLDMASK, OLDRESIDENT, OLDCTRL, OLDSLOT, STAGED, FILES, NMI, P1, SRC, P2,
              REQ, SAVE, LOAD, CUR, STATE, SLOT, MOD, CTRL}
ALLOWED = {CNT: 2, RESULT: 2, WARM: 2, PHASE: 2, SEL: 1, SRC: 2, P1: 2}
PADS = (0, 1, 0x11, 0x21)
rng = random.Random(4218)
seen, allwrites, allreads, branches = set(), set(), set(), {}
calls = 0


def word(mem, addr):
    return mem[addr] | mem[addr+1] << 8


def store(mem, addr, value, size=2):
    for i in range(size):
        mem[addr+i] = (value >> (8*i)) & 0xff


def fixture(pad=1, tick=100, mask=8, resident=4, prior_load=0, slot=None, operation=None):
    op = ACTIVE_OP if operation is None else operation
    assert op in PULSES
    if slot is None:
        slot = 1 if op.removeprefix('p1_')=='switch4' else 4
    assert 1 <= slot <= 4
    assert 0 <= mask <= 15 and 0 <= resident <= 4 and prior_load in PRIOR_FLAGS
    mem = {SEL: 1, SEL+1: 0x5a, SLOT: slot, SLOT-1: 0xa5}
    for addr, value in [(CNT,0),(RESULT,0),(WARM,0),(PHASE,0),(TICK0,tick),
                        (STAGED,0xa500|resident),(OLDMASK,mask),(OLDRESIDENT,resident),
                        (FILES,0x4200|mask),(NMI,tick),(P1,pad),(SRC,0),
                        (P2,0),(REQ,0),(SAVE,0x1010),(LOAD,0x1020),
                        (CUR,pad),(STATE,0),(MOD,0x2000),(CTRL,1 | prior_load<<8),
                        (OLDCTRL,1 | prior_load<<8),(OLDSLOT,slot)]:
        store(mem,addr,value)
    return mem


def execute(mem, p0, operation):
    global calls
    ROM = ROMS[operation]
    calls += 1
    assert p0 & M
    p = p0
    a = a0 = rng.randrange(65536)
    # X, Y, DBR and DP cannot be written by any of the admitted opcodes.
    # A 16->8 index-width transition could truncate X/Y, so check every step.
    stack = [0xaf, 0x52, 0xef]  # sentinel JSL return token below PHP/PHA
    pc = 0
    writes = []

    def fetch(n=1):
        nonlocal pc
        assert 0 <= pc <= len(ROM)-n, pc
        x = int.from_bytes(ROM[pc:pc+n], "little")
        pc += n
        return x

    def read_long():
        address = fetch(3)
        assert width == 2 and address in READ_WORDS, hex(address)
        allreads.add(address)
        return word(mem, address)

    def nz(value):
        nonlocal p
        p = (p & ~(N|Z)) | (N if value & sign else 0) | (0 if value & mask else Z)

    def acc(value):
        nonlocal a
        a = (a & ~mask) | (value & mask)
        nz(a & mask)

    path = set()
    for _ in range(100):
        assert pc not in path, "backward loop"
        path.add(pc)
        seen.add(pc)
        op = fetch()
        width = 1 if p & M else 2
        mask = (1 << (8*width))-1
        sign = (mask+1) // 2
        if op == 0x08: stack.append(p)
        elif op == 0x28: p = stack.pop()
        elif op == 0xc2: p &= ~fetch()
        elif op == 0xe2: p |= fetch()
        elif op == 0x48:
            if width == 2: stack.append(a >> 8)
            stack.append(a & 0xff)
        elif op == 0x68:
            lo = stack.pop()
            acc(lo + ((stack.pop() << 8) if width == 2 else 0))
        elif op == 0xd8: p &= ~D
        elif op == 0xaf: acc(read_long())
        elif op == 0xa9: acc(fetch(width))
        elif op == 0x29: acc(a & fetch(width))
        elif op == 0x1a: acc(a+1)
        elif op == 0x3a: acc(a-1)
        elif op == 0x0f: acc(a | read_long())
        elif op == 0x89:  # BIT immediate changes Z only
            p = (p & ~Z) | (0 if (a & fetch(width)) else Z)
        elif op == 0x4a:
            p = (p & ~C) | (a & 1)
            acc((a & mask) >> 1)
        elif op == 0x38: p |= C
        elif op == 0xef:
            assert not p & D, "SBC in decimal mode"
            v = read_long()
            delta = (a & mask) - v - (not p & C)
            p = (p & ~(C | V)) | (C if delta >= 0 else 0) | (
                V if ((a ^ v) & (a ^ delta) & sign) else 0)
            acc(delta)
        elif op in (0xc9,0xcf):
            v = fetch(width) if op == 0xc9 else read_long()
            delta = (a & mask)-v
            p = (p & ~C) | (C if delta >= 0 else 0)
            nz(delta & mask)
        elif op in (0x90,0xb0,0xd0,0xf0,0x80):
            off = fetch()
            take = {0x90:not (p&C), 0xb0:bool(p&C), 0xd0:not (p&Z),
                0xf0:bool(p&Z), 0x80:True}[op]
            if op != 0x80: branches.setdefault(pc-2,set()).add(take)
            if take:
                pc += off-256 if off >= 128 else off
        elif op == 0x8f:
            address = fetch(3)
            assert ALLOWED.get(address)==width, (hex(address), width)
            writes.append((address, a & mask))
            allwrites.add(address)
            store(mem,address,a,width)
        elif op == 0x6b:
            assert stack == [0xaf,0x52,0xef] and a==a0 and p==p0
            assert mem[SEL+1]==0x5a
            return writes
        else: raise AssertionError((pc-1, hex(op)))
        assert (p & X)==(p0 & X), "index width changed"
    raise AssertionError("callback did not terminate")


def step(mem, expected, p=0xff):
    before = mem.copy()
    writes = execute(mem,p,ACTIVE_OP)
    assert writes==expected, (writes,expected)
    for addr,value in writes: store(before,addr,value,ALLOWED[addr])
    assert mem==before, "undeclared memory change"
    for addr,value in writes:
        if addr!=P1: continue
        assert value in (0,1,PULSES[ACTIVE_OP])
        assert value not in (0x3030,0x2070,0x10b0,0x9030,0x5030,0x1070)
        assert value & 0x4230 != 0x4230


def idle(mem, pad=0):
    # Model hx_pad publishing the next real, idle sample.
    store(mem,P1,pad)
    store(mem,SRC,0)
    store(mem,P2,0)


def published(value):
    # A 1P client never writes the source register. It only proceeds if
    # the firmware already published an idle 1P sample and no physical P2.
    src=[] if ACTIVE_OP.startswith('p1_') else [(SRC,1)]
    return src+[(P1,value)]


def marker(mem, p=0xff):
    num=word(mem,WARM)
    assert num<8 and not word(mem,PHASE)
    step(mem,[(WARM,num+1)]+published(1),p)
    assert mem[SEL] and not word(mem,RESULT) and not word(mem,CNT)


def neutral(mem, p=0xff):
    assert 2<=word(mem,WARM)<=8 and word(mem,CUR)==1 and not word(mem,PHASE)
    step(mem,[(PHASE,1)]+published(0),p)
    assert mem[SEL] and not word(mem,RESULT) and not word(mem,CNT)


def present(mem, p=0xff):
    assert word(mem,PHASE)==1 and word(mem,CUR)==0
    step(mem,[(PHASE,2),(CNT,1)]+published(PULSES[ACTIVE_OP])+[(RESULT,1),(SEL,0)],p)
    assert not mem[SEL] and word(mem,CNT)==1


def stop(mem, reason, p=0xff, latched=False):
    step(mem,([] if latched else [(RESULT,reason)])+[(SEL,0)],p)
    assert word(mem,RESULT)==reason


def relatch(mem, reason, p=0xff):
    mem[SEL]=1
    idle(mem)
    store(mem,CUR,0)
    stop(mem,reason,p,latched=True)


def schedule(mem, pad, p, accepted, start=0):
    """Model whether each handler entry actually consumed the published word.

    A closed gate leaves CUR stale. An open gate copies 0001 or 0000 into CUR.
    Acceptance is scheduled independently of the code and its mutable counters.
    The handler is not emulated. Only its prospective pad sample is checked.
    """
    entry=word(mem,TICK0)
    clear_at=None
    since=0
    for i in range(10):
        idle(mem,pad)
        store(mem,NMI,entry+start+i)
        old=word(mem,CUR)
        if start+i>=30:
            stop(mem,6,p)
            return 6
        if clear_at is not None:
            assert i==clear_at+1
            if old!=0:
                stop(mem,7,p)
                return 7
            assert accepted[clear_at] and since==1, "neutral sample not actually observed"
            present(mem,p)
            return 1
        if i>=2 and old==1:
            neutral(mem,p)
            clear_at=i
        elif i<8:
            marker(mem,p)
        else:
            stop(mem,7,p)
            return 7
        if accepted[i]:
            store(mem,CUR,word(mem,P1))
            if old==1 and word(mem,CUR)==0: since+=1
    raise AssertionError("handshake exceeded 8 marks, neutral, pulse")


def readiness(stage, prior_load=0):
    # Independently exercise late guard failures without replaying a full trace.
    mem=fixture(0,prior_load=prior_load)
    if stage>=1:
        store(mem,WARM,2)
        store(mem,CUR,1)
    if stage==2:
        store(mem,PHASE,1)
        store(mem,CUR,0)
    return mem


def test_image(name):
    global calls, ACTIVE_OP
    ACTIVE_OP = name
    calls = 0
    for tracker in (seen, allwrites, allreads, branches):
        tracker.clear()
    p1 = name.startswith('p1_')
    action = name.removeprefix('p1_')
    switching = action.startswith('switch')
    pulse = PULSES[name]
    # Exercise full register preservation at every native status with M=1,
    # including decimal mode, both index widths, and all four idle words.
    for p in range(256):
        if not p & M: continue
        for pad in PADS:
            for tick in (0x1024,0xfffe):
                for first in (0,7,None):
                    mem=fixture(pad,tick)
                    accepted=[first is not None and i>=first for i in range(10)]
                    why=schedule(mem,pad,p,accepted)
                    # A stale 1 with the gate still shut tries neutral early,
                    # then stops when nothing reflected the change.
                    assert why==(7 if first is None or (pad==1 and first==7) else 1)
                    assert word(mem,CNT)==int(why==1)
                    stop(mem,why,p,latched=True)
                    relatch(mem,why,p)
                    if why==1:
                        store(mem,RESULT,0)
                        mem[SEL]=1
                        stop(mem,3,p)
        for addr,x,why in ((FILES,7,2),(CNT,1,3),(SRC,1,4),(CTRL,0x201,5),
                           (NMI,130,6),(PHASE,3,7)):
            mem=fixture()
            store(mem,addr,x)
            stop(mem,why,p)
            relatch(mem,why,p)
    # All possible accept/drop histories up to the final neutral entry.
    # A stale CUR=1 is not enough for a pulse without actual 1 -> 0 feedback.
    for old in (0,1,0x11):
        for bits in range(512):
            mem=fixture(0,0xfffc)
            store(mem,CUR,old)
            opens=[bool(bits & (1<<i)) for i in range(9)]
            why=schedule(mem,0,0xff,opens)
            first=next((i for i,x in enumerate(opens[:8]) if x),None)
            clear=2 if old==1 else None if first is None else max(2,first+1)
            ok=clear is not None and opens[clear]
            assert why==(1 if ok else 7)
            assert word(mem,CNT)==int(ok)
            assert 2<=word(mem,WARM)<=8
            assert not mem[SEL]
    # Finish at age 29 or expire at age 30 on a mark, neutral, or pulse.
    for base in (0,1,0xfff0,0xffff):
        for start in (0,26,27,28,29,30,31,255,256,32767,32768,65535):
            mem=fixture(0,base)
            why=schedule(mem,0,0xff,[True]*10,start=start)
            assert why==(1 if start<=26 else 6)
    for stage in range(3):
        for addr,values,why in (
            (REQ,[1,0x100,0x101,0xffff],5),
            (STATE,[1,2,3,15,16,0x5500,0xffff],5),
            (CTRL,[0,2,0x100,0x201,0xa501,0xffff],5),
            (SAVE,[0,0x2200,0x1020,0x1011,0xffff],5),
            (LOAD,[0,0x2200,0x1010,0x1021,0xffff],5),
            (MOD,[0,0x2200,0x1000,0x2100,0x4000],5),
            (MOD,[0x1010,0x20,0xffff],2),  # low byte is also SLOT's neighbour
            (P1,[0x31,0x41,0x81,0x100,2,3,0x2200,0x1010,0x1020,0xffff],4),
            (P2,[1,0x10,0x1010,0x1020,0x2200,0xffff],4),
            (SRC,[1,0x100,0x101,0xffff],4),
            (CUR,[pulse,pulse|1,pulse|0x20,pulse|0x8000,0xffff],4),
            (CNT,[1,2,6,7,256,0xffff],3),
            (PHASE,[2,3,0x100,0xffff],7)):
            for x in values:
                mem=readiness(stage)
                store(mem,addr,x)
                stop(mem,why)
        proceed=(marker,neutral,present)[stage]
        for byte in range(256):
            for addr in (SLOT,STAGED):
                mem=readiness(stage)
                expected=mem[addr]
                mem[addr]=byte
                if byte==expected: proceed(mem)
                else: stop(mem,2)
            mem=readiness(stage)
            mem[FILES]=byte
            if byte==8: proceed(mem)
            else: stop(mem,2)
        fields=(SAVE,LOAD,MOD,CTRL,REQ,STATE,SRC,P1,P2,CNT,RESULT,OLDMASK,OLDRESIDENT,OLDCTRL)
        if switching: fields += (OLDSLOT,)
        for bit in range(16):
            for addr in fields:
                mem=readiness(stage)
                value=word(mem,addr)^(1<<bit)
                store(mem,addr,value)
                if addr==RESULT: stop(mem,value,latched=True)
                elif addr==CNT: stop(mem,3)
                elif addr in (OLDMASK, OLDRESIDENT, OLDSLOT): stop(mem,2)
                elif addr==P1 and value in PADS: proceed(mem)
                elif addr in (SRC,P1,P2): stop(mem,4)
                elif addr==MOD and bit<8: stop(mem,2)
                else: stop(mem,5)
    # The PC checks both ranges before arming. Each invocation compares the
    # live fields with the original zero-extended authorization, including when
    # slot 4 was empty or another number was resident in the cartridge RAM.
    for mask in range(16):
        for resident in range(5):
            for prior_load in PRIOR_FLAGS:
                mem=fixture(0,0xfffe,mask,resident,prior_load)
                if action=='load4' and (resident!=4 or not mask&8):
                    stop(mem,2)
                    relatch(mem,2)
                    continue
                assert schedule(mem,0,0xff,[True]*10)==1
                assert word(mem,CNT)==1 and word(mem,PHASE)==2
                assert word(mem,OLDMASK)==mask and word(mem,OLDRESIDENT)==resident
                assert word(mem,OLDCTRL)==word(mem,CTRL)==(1 | prior_load<<8)
                relatch(mem,1)
                for changed in (FILES,STAGED):
                    mem=fixture(0,0xfffe,mask,resident,prior_load)
                    marker(mem)
                    idle(mem)
                    marker(mem)
                    idle(mem)
                    store(mem,CUR,1)
                    neutral(mem)
                    idle(mem)
                    store(mem,CUR,0)
                    mem[changed] ^= (8 if changed==FILES else 1)
                    stop(mem,2)
                    assert word(mem,CNT)==0
                    relatch(mem,2)
    # A switch must leave the authorized number exactly once. For save/load,
    # the selected number is hardcoded to 4 (also checked by the host).
    for initial in range(1,5):
        for live in range(256):
            mem=fixture(0,slot=initial)
            mem[SLOT]=live
            if switching:
                valid=live==initial and live!=int(name[-1])
            else:
                valid=live==4
            if valid:
                marker(mem)
            else:
                stop(mem,2)
        for prior in PRIOR_FLAGS:
            mem=fixture(1,0xfffe,8,4,prior,slot=initial)
            if (switching and initial==int(name[-1])) or (not switching and initial!=4):
                stop(mem,2)
                continue
            assert schedule(mem,1,0xff,[True]*10)==1
            relatch(mem,1)
            # Simulate re-entering from an already-completed operation.
            idle(mem)
            mem[SEL]=1
            store(mem,RESULT,0)
            stop(mem,3)
    # Check all live flags against each authorized pair, before first marker,
    # at the neutral step and immediately before the final pulse.
    # Even a switch between two independently valid values must abort.
    for stage,proceed in enumerate((marker,neutral,present)):
        for prior in PRIOR_FLAGS:
            for flag in range(256):
                mem=readiness(stage,prior)
                mem[CTRL+1]=flag
                if flag==prior:
                    proceed(mem)
                else:
                    stop(mem,5)
                    assert not word(mem,CNT)
                    mem[CTRL+1]=prior
                    relatch(mem,5)
                assert word(mem,OLDCTRL)==(1 | prior<<8)
    # Actual marker-neutral history followed by a last-instant flag change.
    for prior in PRIOR_FLAGS:
        for flag in PRIOR_FLAGS:
            if prior==flag: continue
            mem=fixture(1,0xfffe,8,4,prior)
            marker(mem)
            idle(mem,1)
            marker(mem)
            idle(mem,1)
            neutral(mem)
            idle(mem,1)
            store(mem,CUR,0)
            mem[CTRL+1]=flag
            stop(mem,5)
            assert word(mem,CNT)==0
            relatch(mem,5)
    expected_reads = READ_WORDS if switching else READ_WORDS-{OLDSLOT}
    if p1:
        # Test every low control byte, including a compromised host snapshot.
        # Only stock ON and PadSelect's 1P mode are acceptable. Changes
        # between these two valid values must still abort the current action.
        for stage,proceed in enumerate((marker,neutral,present)):
            for prior in PRIOR_FLAGS:
                for mode in range(256):
                    mem=readiness(stage,prior)
                    mem[CTRL]=mem[OLDCTRL]=mode
                    if mode in (1,3):
                        proceed(mem)
                        assert not word(mem,SRC) and not word(mem,P2)
                    else:
                        stop(mem,5)
                        assert not word(mem,CNT)
                for mode in (1,3):
                    mem=readiness(stage,prior)
                    mem[OLDCTRL]=mode
                    mem[CTRL]=4-mode
                    stop(mem,5)
                    assert not word(mem,CNT)
        for prior in PRIOR_FLAGS:
            mem=fixture(prior_load=prior)
            mem[CTRL]=mem[OLDCTRL]=3
            assert schedule(mem,1,0xff,[True]*10)==1 and not word(mem,SRC)
            assert word(mem,P1)==pulse and word(mem,CNT)==1
    expected_writes = set(ALLOWED)-({SRC} if p1 else set())
    assert allwrites==expected_writes and allreads==expected_reads
    assert branches and all(v=={False,True} for v in branches.values()), branches
    print(name,"PASS:",calls,"calls,",len(seen),"instruction offsets,",
          len(branches),"branches tested both ways.",hashlib.sha256(ROMS[name]).hexdigest(),flush=True)
    return calls


def main():
    names = sys.argv[1:] or list(PULSES)
    if set(names)-set(PULSES):
        raise SystemExit(__doc__)
    total = sum(test_image(name) for name in names)
    print("Total:",total,"callbacks across",len(names),"images.")
    print("Per image: 1536 feedback schedules, 240 catalog/flag combinations,")
    print("4 starting slots x 256 live values, 3 stages x 3 snapshots x 256 flags.")
    if any(n.startswith("p1_") for n in names):
        print("P1: SRC remains zero. 256 control modes x 3 phases x 3 prior flags checked.")
    print("A/P/stack preserved. No retries or unlisted RAM accesses.")


if __name__=="__main__": main()
