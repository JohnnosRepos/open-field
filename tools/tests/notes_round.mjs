// A round of the install page's client with no browser: one listed pack sent to an emulated unit with its notes file
// for the unit (builder/packs-live.mjs rule 23), through the page's own door.mjs and packs-live.mjs.
//
//   node tools/tests/notes_round.mjs --server <port> --listing <joined packs.json> --pack <id>=<file.pack>
//        --tree <folder> --base <the unit's base.pack> [--as-base N]
//
// The unit is an emulated one reached through tools/page_emu.py's server on 127.0.0.1:<port> (its /__midi link, one
// whole MIDI message a frame; its /__accept presses T1 on the door's card, as the test loop's apply does). The listing
// is a joined one (tools/catalog_check.py --join); the pack named is made a pinned entry of the file given (a made-up
// commit, the file's own SHA-256, size and header version), so that the page sends that file. The page's downloads are
// answered by a stand-in `get`: the pack's own file for its link, else the file of the same path in --tree (the
// listing's repository paths: "<pack>/manual.md", "<pack>/picture.png", ...), else 404. The pictures' pixels come from
// a stand-in too (a flat grey box of the picture's size fitted into the unit's box): the browser's decoder is not here.
// The page's own base is the unit's base.pack (--base), so no base comes. --as-base N: the unit's hello taken as base N
// (a stand-in for a build that does not say its version yet), said in the output.
//
// What it prints: one line a step, and at the end a line of JSON { sent, notes, outcome }. Exit 0 when the change was
// applied (the unit restarts) and the notes file rode in it.
import { readFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { dirname, join, resolve, sep } from "node:path";
import { fileURLToPath } from "node:url";
import * as D from "../../builder/door.mjs";
import * as P from "../../builder/packs-live.mjs";
import { readListing, knownVersions, download } from "../../builder/catalog.mjs";
import { notesForEntry } from "../../builder/unit-notes.mjs";

const here = dirname(fileURLToPath(import.meta.url));
const args = {};
for (let i = 2; i < process.argv.length; i += 2) args[process.argv[i].replace(/^--/, "")] = process.argv[i + 1];
for (const need of ["server", "listing", "pack", "tree", "base"]) if (!args[need]) { console.log("missing --" + need); process.exit(2); }
const [packId, packFile] = [args.pack.slice(0, args.pack.indexOf("=")), args.pack.slice(args.pack.indexOf("=") + 1)];
const FW = "1.7.3";
const sha = (b) => createHash("sha256").update(b).digest("hex");
const say = (s) => console.log(s);

// ---- the listing, the pack made a pinned entry of the file given ----
const packBytes = new Uint8Array(readFileSync(packFile));
const headerVersion = new DataView(packBytes.buffer, packBytes.byteOffset).getUint32(72, true);
const data = JSON.parse(readFileSync(args.listing, "utf8"));
const listed = data.packs.find((p) => p.id === packId);
if (!listed) { say("no " + packId + " in the listing"); process.exit(2); }
delete listed.follow;
Object.assign(listed, { commit: "0123456789abcdef0123456789abcdef01234567", sha256: sha(packBytes), bytes: packBytes.length, version: headerVersion });
// a pinned entry's picture carries its size and SHA-256: those of the file of its path in --tree
if (listed.picture && listed.picture.path) {
  try { const pic = readFileSync(resolve(args.tree, ...listed.picture.path.split("/"))); Object.assign(listed.picture, { sha256: sha(pic), bytes: pic.length }); } catch { delete listed.picture; }
}
const listing = readListing(data, FW);
const known = knownVersions(data, FW);
const entry = listing.offered.get(packId);
say("listing: " + packId + " pinned to the file given: v" + headerVersion + ", " + packBytes.length + " bytes");

// ---- the stand-ins: downloads and pixels ----
const tree = resolve(args.tree);
async function get(url) {
  const m = /^https:\/\/raw\.githubusercontent\.com\/[^/]+\/[^/]+\/(?:refs\/heads\/[^/]+|[^/]+)\/(.+)$/.exec(url);
  const path = m ? decodeURIComponent(m[1]) : null;
  let bytes = null;
  if (path === entry.path) bytes = packBytes;
  else if (path) {
    const file = resolve(tree, ...path.split("/"));
    if (file.startsWith(tree + sep)) { try { bytes = new Uint8Array(readFileSync(file)); } catch { bytes = null; } }
  }
  say("  get " + (path ?? url) + ": " + (bytes ? bytes.length + " bytes" : "404"));
  return bytes ? new Response(bytes, { status: 200 }) : new Response("not here", { status: 404 });
}
async function picturePixels(bytes, { width, height }) {
  const v = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const pw = v.getUint32(16), ph = v.getUint32(20);
  const s = Math.min(1, width / pw, height / ph);
  const w = Math.max(1, Math.round(pw * s)), h = Math.max(1, Math.round(ph * s));
  return { w, h, pixels: new Uint16Array(w * h).fill(0x8410) };
}
const letters = JSON.parse(readFileSync(join(here, "..", "..", "builder", "unit-letters.json"), "utf8"));

// ---- the io: page_emu's /__midi, one MIDI message a frame ----
const clock = { now: () => performance.now(), setTimer: (fn, ms) => setTimeout(fn, ms), clearTimer: (h) => clearTimeout(h) };
const queue = new D.MessageQueue(clock);
let ws = null;
function openLink() {
  return new Promise((ok, no) => {
    ws = new WebSocket("ws://127.0.0.1:" + args.server + "/__midi");
    ws.binaryType = "arraybuffer";
    ws.onopen = () => ok();
    ws.onerror = (e) => no(new Error("the link to the emulated unit failed"));
    ws.onmessage = (e) => queue.push(new Uint8Array(e.data));
  });
}
const io = {
  send(bytes) { ws.send(Uint8Array.from(bytes)); },
  next: (ms) => queue.next(ms),
  now: () => performance.now(),
  sleep: (ms) => new Promise((r) => setTimeout(r, ms)),
  stopped: () => false,
  release: () => { queue.abort(); queue.clear(); if (ws) ws.close(); },
  letGo: (why) => say("the client lets go: " + why),
};
const client = new D.DoorClient(io, { onFault: (f) => say("door: " + f.text) });

await openLink();
const r = await client.connect();
if (r.kind !== "door") { say("no door: " + r.kind); process.exit(1); }
if (args["as-base"]) { say("hello says base " + client.hello.baseVersion + "; taken as base " + args["as-base"] + " (a stand-in)"); client.hello.baseVersion = Number(args["as-base"]); }
say("door: protocol " + client.hello.protocol + ", build " + client.hello.build + ", base " + client.hello.baseVersion + ", can place " + client.canPlace());

// ---- the page's readUnit ----
const headers = client.canHeader();
const list = await client.listPacks(0, false, headers);
const baseBytes = new Uint8Array(readFileSync(args.base));
const base = { sha256: sha(baseBytes), size: baseBytes.length, version: client.hello.baseVersion, release: client.hello.release };
const fp = P.fingerprintPlan({ list, listing, base, hello: client.hello, headers });
const hashes = [...fp.reused];
for (const e of fp.read) { try { hashes.push(await client.hashPack(e.name)); } catch (err) { hashes.push({ name: e.name, error: err.message }); } }
const files = P.unitFiles(list, hashes, fp.assumed);
const placed = [];
if (client.canPlace()) for (const to of P.pathsToRead(listing, files)) placed.push(await client.sizePlaced(to));
const unit = { hello: client.hello, files, placed };
const rows = P.readRows({ listing, base, unit, known });
const before = [];
if (P.notesShown(client.hello)) for (const n of P.notesOnUnit(rows)) before.push(await client.sizePlaced(n.path));
const words = P.notesUnitWords(rows, before);
say("unit: " + files.filter((f) => f.isPack).length + " pack files; base " + rows.base.state + (words ? "; the unit panel: " + words.line + " [" + words.button + "]" : "; no notes line"));

// ---- the owner's tick, the plan ----
const row = rows.listed.find((x) => x.entry.id === packId);
const choices = P.initialChoices(rows);
choices.ticked.add(row.key);
if (row.unit) choices.updates.add(row.key);
const res = P.resolve(rows, choices, listing, base);
if (res.problems.length) { say("problems: " + res.problems.join(" ")); process.exit(1); }
say("plan: send " + res.plan.send.map((s) => s.id + " " + s.kind).join(", ") + "; notes " + res.plan.notes.map((n) => n.path).join(", ") +
  (res.counts.notes ? "; the bar's line: " + P.NOTES_WORDS.summary : ""));

// ---- the page's sendChange ----
const sent = [];
for (const s of res.plan.send) {
  const got = await download(s.entry, get);
  sent.push({ name: s.name, data: got.bytes, sha256: D.hexBytes(got.sha256), id: s.id, version: s.version });
}
const built = await P.buildNotes(res.plan.notes, {
  make: async (item) => (await notesForEntry(item.entry, { name: item.name, get, picturePixels, letters })).bytes,
  digest: sha, onEach: (n, of) => say(P.notesReadingWords(n, of)),
});
for (const l of built.leftOut) say(P.notesLeftOutWords(l.id) + " (" + l.why + ")");
const placeFiles = built.files.map((f) => ({ path: f.path, data: f.data, sha256: D.hexBytes(f.sha256), id: f.id }));
for (const f of built.files) say("notes file " + f.path + ": " + f.data.length + " bytes, sha256 " + f.sha256);
const out = await client.changePacks({ files: sent, remove: res.plan.remove, place: placeFiles, later: [], next: null, go: 1 }, {
  firmware: FW,
  onStep: (stage, w) => say("  " + stage + ": " + w),
  onAsked: async (c) => {
    say("  the unit asks: " + JSON.stringify(c) + "; accept (T1)");
    const a = await fetch("http://127.0.0.1:" + args.server + "/__accept", { method: "POST" });
    say("  accept: " + a.status + " " + (await a.text()).trim());
  },
});
say("outcome: " + out.stage + ": " + out.words);
console.log(JSON.stringify({ sent: sent.map((s) => s.name), notes: built.files.map((f) => ({ path: f.path, bytes: f.data.length, sha256: f.sha256 })), outcome: out.stage,
  placed: out.placed.map((p) => ({ path: p.path, outcome: p.outcome })) }));
process.exit(out.stage === "applied" && built.files.length ? 0 : 1);
