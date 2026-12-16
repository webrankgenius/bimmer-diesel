#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Independent offline verifier for this project's signed NBTMGR2 releases."""
from hashlib import sha256
from pathlib import Path
import io
import struct
import subprocess
import sys
import tarfile
import tempfile

def require(test, message):
    if not test:
        raise ValueError(message)

def run(command, data):
    return subprocess.run(command, input=data, capture_output=True, check=True).stdout

def verify(path, public, executable=None):
    raw=Path(path).read_bytes()
    require(len(raw)>=24,"missing header")
    magic,n,siglen,storedlen=struct.unpack(">8sIIQ",raw[:24])
    require(magic==b"NBTMGR2\n" and 0<n<=2048 and siglen==384,"unexpected package header")
    end=24+n
    require(len(raw)==end+siglen+storedlen and storedlen<=64*1024*1024, "length mismatch")
    with tempfile.TemporaryDirectory() as td:
        sig=Path(td)/"signature"
        sig.write_bytes(raw[end:end+siglen])
        run(["openssl","dgst","-sha256","-verify",str(public),"-signature",str(sig)],raw[:end])
    fields={}
    for line in raw[24:end].decode("ascii").splitlines():
        key,value=line.split("=",1)
        if key in ("text","property"):
            continue
        require(key not in fields,"duplicate "+key)
        fields[key]=value
    for key,expected in {"app":"bimmer-diesel","platform":"qnx6.5-armv7le","compat":"nbt_6.5_armv7",
            "bridge":"1.12","bridge-uses":"show,controller","bridge-cds":"engine.info,engine.RPMSpeed,driving.gear",
            "bridge-optional":"status,car-data,diag,touch","bridge-diag":"12:read,18:read"}.items():
        require(fields.get(key)==expected,"unexpected "+key)
    stored=raw[end+siglen:]
    require(sha256(stored).hexdigest()==fields["stored_sha256"] and len(stored)==int(fields["stored_size"]),"stored hash mismatch")
    offset=int(fields["executable_stored"])
    unzip=["zstd","-q","-d","-c","--single-thread"]
    elf=run(unzip,stored[:offset])
    assets=run(unzip,stored[offset:])
    require(len(elf)==int(fields["size"]) and sha256(elf).hexdigest()==fields["sha256"],"ELF hash mismatch")
    require(len(assets)==int(fields["assets_size"]) and sha256(assets).hexdigest()==fields["assets_sha256"],"asset hash mismatch")
    require(elf.startswith(b"\x7fELF\x01\x01") and elf[18:20]==b"\x28\x00","not ARM ELF32")
    if executable:
        require(elf==Path(executable).read_bytes(),"binary differs from the signed payload")
    with tarfile.open(fileobj=io.BytesIO(assets),mode="r:") as tar:
        require(sorted(tar.getnames())==["nbt/icon.png","nbt/name.txt"],"unexpected asset")
        require(tar.extractfile("nbt/icon.png").read()==Path("release/icon.png").read_bytes(),"wrong icon")
        require(tar.extractfile("nbt/name.txt").read().strip()==b"Bimmer Diesel by CRVGARAGE","wrong app name")
    pub=run(["openssl","pkey","-pubin","-outform","DER"],Path(public).read_bytes())
    fp=sha256(pub).hexdigest()
    print("PASS   signed "+fields["app"]+" "+fields["version"]+", sequence "+fields["sequence"]+
          ", ELF, assets and read-only policy")
    print("Public key   "+' '.join(fp[i:i+4] for i in range(0,16,4)))
    print("SHA256       "+sha256(raw).hexdigest())

if __name__=="__main__":
    verify(*sys.argv[1:])
