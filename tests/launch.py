#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Exercise the application entry point with the real SDK's process protocol."""
import os
from pathlib import Path
import select
import socket
import struct
import subprocess
import tempfile
import time

app=Path("build/launch-test")
base={k:v for k,v in os.environ.items() if not k.startswith("NBT_")}

def wait_byte(fd,timeout=4):
    assert select.select([fd],[],[],timeout)[0], "no ready byte"
    assert os.read(fd,1)==b'R'

def launched(directory,extra,fd,mode):
    lease=os.open(Path(directory)/"lease",os.O_CREAT|os.O_RDWR,0o600)
    r,w=os.pipe()
    process=subprocess.Popen([str(app),"--ready-fd",str(w),"--lease-fd",str(lease)],
              pass_fds=(w,lease,*fd),stdout=subprocess.PIPE,bufsize=0,
              env=dict(base,NBT_DATA_DIR=directory,NBT_LAUNCH=mode,**extra))
    os.close(w)
    os.close(lease)
    return process,r

def finish(process,r):
    if process.poll() is None: process.terminate()
    try:
        assert process.wait(timeout=3)==0
    finally:
        if process.poll() is None:
            process.kill()
            process.wait()
        os.close(r)

def frame(p,prior=b''):
    limit=time.monotonic()+3
    while time.monotonic()<limit:
        if not select.select([p.stdout],[],[],.3)[0]:continue
        row=p.stdout.readline()
        assert row.startswith(b"FRAME "),row
        if row!=prior: return row
    raise AssertionError("no new frame")

def check():
    with tempfile.TemporaryDirectory() as d:
        p,r=launched(d,{},(),"check")
        try:
            wait_byte(r)
            wait_byte(r)
            assert p.poll() is None
            assert not select.select([p.stdout],[],[],0)[0]
            assert os.listdir(d)==["lease"]
        finally: finish(p,r)
        print("PASS   SDK startup handshake, periodic health heartbeat, no screen or data writes, clean SIGTERM")

def control():
    with tempfile.TemporaryDirectory() as d, tempfile.TemporaryDirectory() as cds:
        car,client=socket.socketpair(socket.AF_UNIX,socket.SOCK_DGRAM)
        Path(cds,"nbt-bridge1-cds-engine.info").write_text('1 {"info":{"numberOfCylinders":6,"displacement":2993}}'+"\n")
        env={"NBT_CONTROLLER_FD":str(client.fileno()),"NBT_BRIDGE_CAPS":"show,controller,car-data",
             "NBT_CDS_DIR":cds}
        seq=0
        def send(key=0,turn=0):
            nonlocal seq
            seq+=1
            car.send(struct.pack("<BBBBIIi",0x43,1,1,0,seq,key,turn))
        def tap(key,turn=0):
            send(key,turn)
            send(0,turn)
        def prefs():
            code,check=struct.unpack("<II",Path(d,"preferences.bin").read_bytes())
            assert check==0xffffffff^code
            return code
        p,r=launched(d,env,(client.fileno(),),"user")
        try:
            wait_byte(r)
            first=frame(p)
            assert prefs()&2
            send()
            send(turn=1)
            injectors=frame(p, first)
            tap(8,1) # OPTION
            settings=frame(p, injectors)
            tap(1,1) # PUSH: English
            english=frame(p, settings)
            assert prefs()&1 and prefs()&2
            tap(4,1) # return to injectors
            frame(p, english)
            tap(4,1)
            assert p.wait(timeout=3)==0
        finally: finish(p,r)
        p,r=launched(d,env,(client.fileno(),),"user")
        try:
            wait_byte(r)
            assert frame(p)!=first
            assert prefs()&1 and prefs()&2
            send()
            send(4)
            assert p.wait(timeout=4)==0
        finally:
            finish(p,r)
            car.close()
            client.close()
        print("PASS   SDK engine.info selected six, knob, OPTION, PUSH, language persistence, BACK tap and hold")

check()
control()
