"""Rebuild the standalone web player without editing the hardware sources."""
from pathlib import Path
import base64, os, shutil, subprocess, sys, tempfile

here = Path(__file__).resolve().parent
source = here.parent / "source"
base = Path(os.environ["FM1_BASE"])
output = here.parent / "docs" / "index.html"

def encode(path):
    return base64.b64encode(path.read_bytes()).decode("ascii")

with tempfile.TemporaryDirectory() as scratch:
    app = Path(scratch) / "app"
    shutil.copytree(source / "app", app, ignore=shutil.ignore_patterns("build", "web", "__pycache__", ".DS_Store"))
    subprocess.run([sys.executable, str(base / "tools/build.py"), str(app), "--web"], check=True)
    wasm = encode(app / "build/emu/app.wasm")

notices = [(source/"licenses"/name).read_text() for name in ("LICENSE", "NOTICE", "Barlow-OFL.txt")]
notices.append((here/"Emscripten-LICENSE.txt").read_text())
assets = {
    "__CSS__": (here/"style.css").read_text(),
    "__APP__": (here/"engine.js").read_text() + "\n" + (here/"panel.js").read_text(),
    "__PANEL__": (base/"web/fm1panel.js").read_text(),
    "__FONT__": encode(base/"assets/fonts/BarlowSemiCondensed-SemiBold.ttf"),
    "__WASM__": wasm,
    "__NOTICES__": "\n".join(notices).replace("--", "- -"),
}
html = (here/"index.html").read_text()
for marker, value in assets.items():
    if html.count(marker) != 1:
        raise ValueError(marker)
    html = html.replace(marker, value)
output.parent.mkdir(exist_ok=True)
(output.parent/".nojekyll").touch()
output.write_text(html)
print(output.name, output.stat().st_size, "bytes")
