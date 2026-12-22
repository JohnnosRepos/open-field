"""Base 86, the disk mode's folder of a tape with a long name (module/build_b86_tape_names.cpp):
tools/tests/host/tape_names_test.cpp built once for a 32-bit target and run, every case in that one program. Built with
emscripten and node where both are at hand, else with Visual Studio's compiler for x86 (found by vswhere, or
OP1F_VCVARSALL); skipped where neither is. Built once more with the firmware's own call at the place (OP1F_BEFORE), where
the checks of the mend must fail. Also the tree's side: the sources listed, nothing exported, the one place in both
profiles, and what the stub does with the registers it is handed.

  python -I -m unittest discover -s tools/tests -p "test_tape_names.py"
"""
import json
import os
import re
import shutil
import subprocess
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
HOST = os.path.join(ROOT, "tools", "tests", "host")
MODULE = os.path.join(ROOT, "module")
HARNESS = os.path.join(HOST, "tape_names_test.cpp")
VSWHERE = os.path.join(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"), "Microsoft Visual Studio", "Installer", "vswhere.exe")
# The harness's checks, by name. SAME: those that hold with the firmware's own call too.
CHECKS = [
    "a tape with a long name: its folder opens it, and no tape is made",
    "two tapes with the same first twelve letters, and one named by those twelve: each its own folder",
    "a name of twelve letters or fewer opens its own tape, as before",
    "a short name with capitals, as a pack may give: its own tape too",
    "thirty-six letters, fifteen and sixteen bytes, letters of two bytes: whole",
    "all eight places taken: the long name has its folder, and a folder of the computer's gets none",
    "a folder made on the computer: its name shortened as before, one tape made, and found again",
    "a long name's folder deleted on the computer: its own tape goes; the same name brought again is a new one's",
    "a long name's folder given a new name on the computer: its own tape gets it, shortened as before",
    "no name at all, and the words of an empty place: as before",
    "one line in the log for a long name, whole at its longest",
    "every block of a text given back once",
]
SAME = (2, 6, 9, 11)


def vcvarsall():
    given = os.environ.get("OP1F_VCVARSALL", "")
    if given and os.path.exists(given):
        return given
    if os.name != "nt" or not os.path.exists(VSWHERE):
        return None
    found = subprocess.run([VSWHERE, "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
                            "-property", "installationPath"], capture_output=True, text=True)
    path = os.path.join(found.stdout.strip(), "VC", "Auxiliary", "Build", "vcvarsall.bat") if found.stdout.strip() else ""
    return path if path and os.path.exists(path) else None


def build_and_run(out):
    """The harness built as it is and once with the firmware's own call, both run: their outputs, or None when no compiler is at hand."""
    if shutil.which("em++") and shutil.which("node"):
        done = []
        for name, more in (("now", []), ("before", ["-DOP1F_BEFORE"])):
            js = os.path.join(out, name + ".js")
            subprocess.run(["em++", "-std=c++17", "-DOP1F_HOST"] + more + ["-I", MODULE, HARNESS, "-o", js], check=True, capture_output=True)
            done.append(subprocess.run(["node", js], capture_output=True, text=True, encoding="utf-8", errors="replace"))
        return done
    found = vcvarsall()
    if found is None:
        return None
    script = os.path.join(out, "build.bat")
    line = 'cl /nologo /std:c++17 /EHsc /W3 /Od /RTCs /DOP1F_HOST %s /I "%s" /Fo:%s.obj /Fe:%s.exe "%s" || exit /b 1\n'
    with open(script, "w", encoding="ascii", newline="\r\n") as f:                   # /RTCs: a byte left unset shows on every build
        f.write('@echo off\ncall "%s" x64_x86 >nul 2>&1\n' % found + line % ("", MODULE, "now", "now", HARNESS)
                + line % ("/DOP1F_BEFORE", MODULE, "before", "before", HARNESS))
    built = subprocess.run(["cmd", "/d", "/c", script], cwd=out, capture_output=True, text=True, errors="replace")
    if built.returncode:
        raise AssertionError("the harness does not build: " + built.stdout[-4000:])
    return [subprocess.run([os.path.join(out, name + ".exe")], capture_output=True, text=True, encoding="utf-8", errors="replace") for name in ("now", "before")]


def load(*parts):
    with open(os.path.join(ROOT, *parts), encoding="utf-8") as f:
        return json.load(f) if parts[-1].endswith(".json") else f.read()


def checks_of(run):
    return {name: status for status, name in re.findall(r"^check (ok|FAIL): (.+?)\r?$", run.stdout, re.M)}


class TapeNames(unittest.TestCase):
    done = None

    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as out:
            cls.done = build_and_run(out)

    def test_every_named_check_holds(self):
        if self.done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        now = self.done[0]
        found = checks_of(now)
        self.assertEqual(list(found), CHECKS, "the harness's checks are the ones this test holds")
        self.assertEqual([name for name in CHECKS if found[name] != "ok"], [], now.stdout + now.stderr)
        self.assertEqual(now.returncode, 0)
        self.assertIn("tape names host test: ok", now.stdout)

    def test_the_checks_fail_with_the_firmwares_own_call(self):
        if self.done is None:
            self.skipTest("needs em++ and node, or Visual Studio's compiler")
        before = checks_of(self.done[1])
        self.assertEqual([i for i, name in enumerate(CHECKS) if before[name] == "ok"], list(SAME))

    def test_the_base_takes_it_in(self):
        recipe = load("packs", "base.json")
        for source in ("module/build_b86_tape_names.cpp", "module/build_b86_tape_names.s"):
            self.assertEqual(recipe["sources"].count(source), 1, source)
        for name in ("op1f_tape_folder_name", "op1f_tape_folder_stub"):
            self.assertNotIn(name, recipe["exports"], name)                     # the base's own, no pack's

    def test_the_place_in_both_profiles(self):
        """The one place, where a folder's tape is looked for. The call that shortens a folder's new name (0x8fcbbce2) is left alone."""
        for file in ("op1f-1.7.3.json", "op1f-1.7.3-n2.json"):
            profile = load("profiles", file)
            patches = [p for p in profile["patches"] if 0x8fcbbbae <= int(p["address"], 16) < 0x8fcbbf88]
            self.assertEqual([(p["address"], p["length"], p["group"]) for p in patches], [("0x8fcbbe16", 8, "base")], file)
            table = {e["address"]: e for t in profile["tables"] for e in t["entries"]}
            self.assertEqual((table["0x8fcbbe16"]["form"], table["0x8fcbbe16"]["target"]), ("call", "op1f_tape_folder_stub"), file)

    def test_the_stub_keeps_what_the_firmware_goes_on_with(self):
        """R0 from R7 before the call, the argument space around it, 16 in R5 behind it."""
        body = load("module", "build_b86_tape_names.s").split("op1f_tape_folder_stub:\n", 1)[1].split(".size", 1)[0]
        code = [line.split("/*")[0].strip() for line in body.splitlines()]
        self.assertEqual([line for line in code if line],
                         ["[--SP] = RETS;", "SP += -12;", "R0 = R7;", "CALL op1f_tape_folder_name;", "SP += 12;", "RETS = [SP++];", "R5 = 16 (X);", "RTS;"])


if __name__ == "__main__":
    unittest.main()
