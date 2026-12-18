"""Exercise the TX POWER and TX POWER+ editors against mock storage."""
import os
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
out = root / "build" / "host"
out.mkdir(parents=True, exist_ok=True)
for app in ("txpower", "txplus"):
    exe = out / (app + "_host" + (".exe" if os.name == "nt" else ""))
    subprocess.run(["gcc", "-std=c11", "-Isrc", f"tests/{app}_host.c", "-o", str(exe)],
                   cwd=root, check=True)
    subprocess.run([str(exe)], check=True)
