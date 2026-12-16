#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Check the real ARM ELF against the pinned SDK import stubs, not a car dump."""
import re
import subprocess
import sys
from pathlib import Path

tool, binary = map(Path, sys.argv[1:3])
objects = list(map(Path, sys.argv[3:]))
def elf(path, *args):
    return subprocess.check_output([str(tool/"bin/llvm-readelf"),"-W",*args,str(path)],text=True)
def symbols(path):
    defined=set()
    needed=set()
    for line in elf(path, "--dyn-syms").splitlines():
        bits=line.strip().split()
        if len(bits)<8 or not bits[0].rstrip(":").isdigit():
            continue
        name=bits[7].split("@")[0]
        if bits[6]!="UND":
            defined.add(name)
        elif bits[4]!="WEAK":
            needed.add(name)
    return defined,needed
details=elf(binary,"-h","-l","-d")
if not all(t in details for t in ["ELF32","ARM","/usr/lib/ldqnx.so.2"]):
    raise SystemExit("not a native ARM QNX executable")
exports,imports=symbols(binary)
if "kdMain" not in exports:
    raise SystemExit("kdMain is missing")
libs=set(re.findall(r"Shared library: \[([^\]]+)\]",details))
stubs={}
for stub in (tool/"armv7a-nbt/qnx/lib").glob("*.so"):
    name=re.search(r"Library soname: \[([^\]]+)\]",elf(stub,"-d"))
    if name:
        stubs[name[1]]=stub
if not libs or libs-stubs.keys():
    raise SystemExit("missing library stubs: "+str(libs-stubs.keys()))
provided=set.union(*(symbols(stubs[lib])[0] for lib in libs))
if imports-provided:
    raise SystemExit("unknown imports: "+str(imports-provided))
if not objects:
    raise SystemExit("need the app object files")
for obj in objects:
    if re.search(r"\.(?:init_array|ctors)\b",elf(obj,"-S")):
        raise SystemExit("static constructor: "+str(obj))
print(f"PASS   QNX armv7 kdMain, {len(imports)} imports from {len(libs)} SDK stub libraries, {len(objects)} application objects with no static constructors")
