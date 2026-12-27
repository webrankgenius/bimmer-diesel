#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
from pathlib import Path
import subprocess
from PIL import Image

out=Path("build/gallery")
out.mkdir(parents=True,exist_ok=True)
with subprocess.Popen(["build/frames"],stdout=subprocess.PIPE) as p:
    def get(w,h):
        return Image.frombytes("RGBA",(w,h),p.stdout.read(w*h*4),"raw","BGRA")
    get(256,256).save("release/icon.png", optimize=True)
    for lang in ["ro","en"]:
        for engine in ["b47","b57"]:
            for name in ["dpf","injectors","engine","turbo","gearbox","battery","fuel","settings"]:
                get(1280,480).save(out/f"{lang}-{engine}-{name}.png")
    if p.wait():
        raise SystemExit(1)

with subprocess.Popen(["build/frames","examples"],stdout=subprocess.PIPE) as p:
    for lang in ["ro","en"]:
        for name in ["park","info","injector-deviation","boost-deviation","battery-alt","sources","trigger-only","unknown","active","fuel-details","fuel-idle","fuel-mark","fuel-price","fuel-partial","fuel-offline"]:
            get(1280,480).save(out/f"{lang}-b57-{name}.png")
    if p.wait():
        raise SystemExit(1)
