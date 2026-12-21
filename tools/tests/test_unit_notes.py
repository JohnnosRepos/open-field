"""A listed pack's notes file, from its listing entry to the file's bytes (builder/unit-notes.mjs), held to
tools/unit_notes.py, the computer's model of the base's reader.

Everything here is made up: the entries, the repository they name, the manuals and the PNG files (a PNG's signature and
header alone, enough for the page's checks). Node runs the page's module once for the whole class with a stand-in
download and a stand-in for the browser's picture decoding; the tests read what it wrote. Skipped when node is not at
hand.
"""

import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
BUILDER = os.path.join(ROOT, "builder")
sys.path.insert(0, os.path.join(ROOT, "tools"))
import unit_notes  # noqa: E402

PAGE_MANUAL = "# made-up pack\n\nThe page's manual.\n\n## On the page\n\nLong words for the page.\n"
UNIT_MANUAL = """# made-up pack

A made-up manual for the unit.

## Play

| Key | What it does |
| --- | --- |
| turn | Changes the value. |

![A picture given](shots/one.png)

## Pictures that fail

![Nobody serves this one](shots/gone.png)

![This one cannot be decoded](shots/bad.png)
"""

SCRIPT = r"""
import { readFileSync, writeFileSync } from "node:fs";
import { pathToFileURL } from "node:url";
import { join } from "node:path";
const job = JSON.parse(process.argv[process.argv.length - 1]);
const N = await import(pathToFileURL(join(job.builder, "unit-notes.mjs")).href);
const letters = JSON.parse(readFileSync(join(job.builder, "unit-letters.json"), "utf8"));

// a made-up PNG: its signature and its header, width and height big-endian
const png = (w, h) => { const b = new Uint8Array(33); b.set([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0, 0, 0, 13, 0x49, 0x48, 0x44, 0x52]);
  const v = new DataView(b.buffer); v.setUint32(16, w); v.setUint32(20, h); return b; };
const RAW = "https://raw.githubusercontent.com/someone/made-up/refs/heads/main/";
const asked = [];
const serve = (files) => async (url) => { asked.push(url); const f = files[url.slice(RAW.length)];
  if (f === undefined) return { ok: false, status: 404, arrayBuffer: async () => new ArrayBuffer(0) };
  const b = typeof f === "string" ? new TextEncoder().encode(f) : f;
  return { ok: true, status: 200, arrayBuffer: async () => b.buffer.slice(b.byteOffset, b.byteOffset + b.byteLength) }; };
const files = { "docs/manual.md": job.pageManual, "docs/unit.md": job.unitManual, "docs/shots/one.png": png(480, 224),
  "docs/shots/bad.png": png(777, 10), "picture.png": png(200, 160) };

// the browser's decoding, stood in for: fitted into the box, proportions kept, never enlarged; 777 wide fails
const said = [];
const picturePixels = async (bytes, box) => { said.push(box);
  const v = new DataView(bytes.buffer, bytes.byteOffset), w0 = v.getUint32(16), h0 = v.getUint32(20);
  if (w0 === 777) throw new Error("made-up: not decodable");
  const s = Math.min(1, box.width / w0, box.height / h0), w = Math.round(w0 * s), h = Math.round(h0 * s);
  return { w, h, pixels: Array.from({ length: w * h }, (_, i) => (box.kind === "cover" ? 0xf800 : 0x07e0) ^ (i & 0x1f)) }; };

const entry = (more = {}) => ({ id: "made-up", author: "someone", status: "listed", categories: ["effects", "tools"],
  description: "A made-up pack for a test.", repository: "https://github.com/someone/made-up", follow: "main",
  path: "made-up.pack", version: 4, firmware: "1.7.3", needs: ["base"], folders: [], picture: { path: "picture.png" },
  manual: { path: "docs/manual.md", unit: "docs/unit.md" }, ...more });
const out = {};
const put = async (key, e, served = files, name) => {
  asked.length = 0; said.length = 0;
  const r = await N.notesForEntry(e, { name, get: serve(served), picturePixels, letters });
  writeFileSync(join(job.out, key + ".ofn"), r.bytes);
  out[key] = { path: r.path, manual: r.manual, pictures: r.pictures, cover: r.cover, asked: asked.slice(), boxes: said.slice() };
};
await put("unit", entry());
await put("again", entry());
await put("path", entry({ manual: { path: "docs/manual.md" } }), files, "Made Up");
await put("none", entry({ manual: undefined }));
const lost = { ...files }; delete lost["docs/unit.md"];
await put("lost", entry(), lost);
await put("bare", entry({ manual: undefined, picture: undefined }));
let refused = "";
try { await N.notesForEntry(entry(), { name: "a/b", get: serve(files), picturePixels, letters }); } catch (e) { refused = e.message; }
out.refused = refused;
out.node = typeof N.browserPicturePixels;
writeFileSync(join(job.out, "said.json"), JSON.stringify(out));
"""


class ANotesFileFromAnEntry(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        node = shutil.which("node")
        if not node:
            raise unittest.SkipTest("node is needed")
        cls.folder = tempfile.mkdtemp(prefix="open-field-unit-notes-")
        job = json.dumps({"builder": BUILDER, "out": cls.folder, "pageManual": PAGE_MANUAL, "unitManual": UNIT_MANUAL})
        done = subprocess.run([node, "--input-type=module", "-e", SCRIPT, job], capture_output=True, text=True,
                              timeout=120)
        if done.returncode:
            raise AssertionError("node: " + done.stdout + done.stderr)
        with open(os.path.join(cls.folder, "said.json"), encoding="utf-8") as f:
            cls.said = json.load(f)

    @classmethod
    def tearDownClass(cls):
        shutil.rmtree(cls.folder, ignore_errors=True)

    def notes(self, key):
        return unit_notes.read(os.path.join(self.folder, key + ".ofn"))     # raises on whatever the unit refuses

    def raw(self, key):
        with open(os.path.join(self.folder, key + ".ofn"), "rb") as f:
            return f.read()

    def words(self, notes):
        return [unit_notes.letters.decode(op[5]) for op in notes["ops"] if op[0] == "text"]

    def test_the_file_is_read_with_the_entry_s_facts_under_the_pack_s_name(self):
        notes = self.notes("unit")
        self.assertEqual(self.said["unit"]["path"], "manuals/made-up.ofn")
        self.assertEqual(self.said["path"]["path"], "manuals/Made Up.ofn")
        self.assertEqual((notes["author"], notes["kind"], notes["pack_version"]), ("someone", "effects", 4))
        self.assertEqual(notes["description"], "A made-up pack for a test.")
        self.assertIn("a/b", self.said["refused"])
        self.assertEqual(self.said["node"], "function")                      # importing it in node needs no browser

    def test_the_unit_s_manual_is_taken_before_the_page_s(self):
        notes = self.notes("unit")
        self.assertEqual([t for _, t in notes["chapters"]], ["about", "Play", "Pictures that fail"])
        self.assertEqual(notes["tag"], zlib.crc32(b"1", zlib.crc32(UNIT_MANUAL.encode("utf-8"))))
        asked = self.said["unit"]["asked"]
        self.assertTrue(any(url.endswith("/docs/unit.md") for url in asked))
        self.assertFalse(any(url.endswith("/docs/manual.md") for url in asked))
        self.assertEqual(self.said["unit"]["manual"], {"path": "docs/unit.md", "forTheUnit": True, "chapters": 3, "error": None})
        path = self.notes("path")                                              # with no `unit`, the manual's own
        self.assertEqual([t for _, t in path["chapters"]], ["about", "On the page"])
        self.assertEqual(self.said["path"]["manual"]["forTheUnit"], False)

    def test_a_picture_that_fails_is_drawn_as_its_words_and_the_file_still_reads(self):
        notes = self.notes("unit")
        self.assertEqual(len([op for op in notes["ops"] if op[0] == "picture"]), 1)
        self.assertEqual((notes["pictures"][0]["w"], notes["pictures"][0]["h"]), (240, 112))
        small = [w for op in notes["ops"] if op[0] == "text" and op[3] == 2 for w in [unit_notes.letters.decode(op[5])]]
        self.assertIn("Nobody serves this one", " ".join(small))
        self.assertIn("This one cannot be decoded", " ".join(small))
        shown = [(p["path"], p["shown"]) for p in self.said["unit"]["pictures"]]
        self.assertEqual(shown, [("docs/shots/one.png", True), ("docs/shots/gone.png", False), ("docs/shots/bad.png", False)])
        errors = [p["error"] for p in self.said["unit"]["pictures"]]
        self.assertIsNone(errors[0])
        self.assertIn("404", errors[1])
        self.assertIn("not decodable", errors[2])
        boxes = self.said["unit"]["boxes"]
        self.assertIn({"width": 160, "height": 96, "kind": "cover"}, boxes)
        self.assertIn({"width": 240, "height": 112, "kind": "screen"}, boxes)

    def test_the_cover_s_index_is_the_header_s(self):
        notes = self.notes("unit")
        self.assertEqual(len(notes["pictures"]), 2)
        self.assertEqual(notes["cover"], 1)
        self.assertEqual((notes["pictures"][1]["w"], notes["pictures"][1]["h"]), (120, 96))
        self.assertEqual(self.said["unit"]["cover"], {"shown": True, "error": None})
        bare = self.notes("bare")
        self.assertEqual((bare["cover"], bare["pictures"]), (0xFF, []))
        self.assertIsNone(self.said["bare"]["cover"])

    def test_no_manual_gives_the_facts_and_no_chapters(self):
        for key in ("none", "lost"):
            with self.subTest(key=key):
                notes = self.notes(key)
                self.assertEqual((notes["chapters"], notes["ops"], notes["height"], notes["tag"]), ([], [], 0, 0))
                self.assertEqual(notes["description"], "A made-up pack for a test.")
                self.assertEqual(notes["cover"], 0)                            # the cover alone
        self.assertIsNone(self.said["none"]["manual"])
        self.assertEqual(self.said["none"]["pictures"], [])
        lost = self.said["lost"]["manual"]
        self.assertEqual((lost["path"], lost["chapters"]), ("docs/unit.md", 0))
        self.assertIn("404", lost["error"])

    def test_the_same_inputs_give_the_same_bytes(self):
        self.assertEqual(self.raw("unit"), self.raw("again"))
        self.assertEqual(struct.unpack_from("<I", self.raw("unit"), 8)[0], len(self.raw("unit")))


if __name__ == "__main__":
    unittest.main()
