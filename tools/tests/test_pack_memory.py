"""Run the pack API against the real allocator with simulated spare RAM."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
MODULE = ROOT / "module"
HOST = ROOT / "tools" / "tests" / "host" / "pack_memory"


class PackMemory(unittest.TestCase):
    @unittest.skipUnless(shutil.which("em++") and shutil.which("node"), "needs em++ and node")
    def test_on_demand_memory(self):
        with tempfile.TemporaryDirectory() as out:
            js = Path(out) / "pack_memory.js"
            subprocess.run([
                "em++", "-std=c++17", "-DOP1F_HOST", "-DOP1F_SPARE_R19_HOST",
                "-I", str(MODULE), "-I", str(HOST), "-sINITIAL_MEMORY=100663296",
                str(MODULE / "build_r5_memory.cpp"), str(MODULE / "build_pack_memory.cpp"),
                str(HOST / "test.cpp"), "-o", str(js),
            ], check=True)
            result = subprocess.run(["node", str(js)], check=True, capture_output=True, text=True)
            self.assertIn("pack memory tests passed", result.stdout)
