#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
from pathlib import Path
import base64

html = Path("preview/index.in.html").read_text()
assert html.count("__WASM__") == 1
module = base64.b64encode(Path("build/preview.wasm").read_bytes()).decode()
Path("preview/Bimmer-Diesel.html").write_text(html.replace("__WASM__",module))
