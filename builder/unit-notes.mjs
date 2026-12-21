// open-field: a listed pack's notes file for the unit, from its listing entry to the file's bytes.
//
// The unit shows each pack's facts and manual on its own screen from a notes file the install page sends,
// `manuals/<name>.ofn` in the door's files for a pack's folder (user/pf/manuals/ on the unit), <name> the pack's name
// as its file's header gives it (a listed pack's is its entry's id). This module gathers what goes in: the facts from
// the entry, the manual made for the unit (catalog.mjs: unitManualPath, its `unit` file, else its manual), the
// manual's pictures and the pack's own picture as the cover, each brought to 16-bit pixels by the caller's
// `picturePixels`; unit-manual.mjs lays it out and writes the bytes.
//
// Nothing here throws for what a pack's maker controls: a picture that cannot be had is left out and the layout shows
// its words, a manual that cannot be had gives a file of facts and the cover. The same inputs give the same bytes.
// Imported in Node too: the browser's objects are touched only inside browserPicturePixels, when it is called.

import { unitManualPath, downloadUnitManual, downloadManualPicture, pictureOf, downloadPicture } from "./catalog.mjs";
import { notesFile, NOTES_PICTURES_MOST } from "./unit-manual.mjs";

export const SCREEN_PICTURE = { width: 240, height: 112, kind: "screen" };   // a manual's picture on the unit
export const COVER_PICTURE = { width: 160, height: 96, kind: "cover" };      // the pack's picture on its manual's first screen
export const NOTES_FOLDER = "manuals";

// A name the notes file may be named after: the pack's, 1 to 15 printable ASCII characters a file may carry.
function nameOk(name) {
  return typeof name === "string" && /^[\x20-\x7e]{1,15}$/.test(name) && !/[\\/:*?"<>|]/.test(name) && !/^[ .]|[ .]$/.test(name);
}

const message = (e) => String((e && e.message) || e);

// What picturePixels answered, held to the box: {w, h, pixels} with w * h 16-bit pixels, or an error.
function heldPixels(got, box) {
  const { w, h, pixels } = got || {};
  if (!Number.isInteger(w) || !Number.isInteger(h) || w < 1 || h < 1 || w > box.width || h > box.height) throw new Error("its pixels are not 1 x 1 to " + box.width + " x " + box.height);
  if (!pixels || typeof pixels.length !== "number" || pixels.length !== w * h) throw new Error("it has not " + w * h + " pixels");
  return { w, h, pixels: Uint16Array.from(pixels, (p) => p & 0xffff) };
}

async function pixelsOf(load, picturePixels, box) {
  try { return { picture: heldPixels(await picturePixels(await load(), { ...box }), box), error: null }; }
  catch (e) { return { picture: null, error: message(e) }; }
}

// A listed entry's notes file: {path, bytes, manual, pictures, cover}. `name` the pack's name on the unit (its entry's
// id when not given); `get` the page's fetch (catalog.mjs's when not given); `picturePixels(bytes, {width, height,
// kind})` a PNG's bytes to {w, h, pixels} fitted into that box (browserPicturePixels in the page, a stand-in in a
// test); `letters` builder/unit-letters.json. What went in, for the page to tell the owner:
//   manual    null when the entry names none, else {path, forTheUnit (its own `unit` file), chapters, error (null, or
//             why it could not be had: the file then holds the facts alone)};
//   pictures  one for each picture the manual names, in order: {path, shown, error};
//   cover     null when the entry names no picture, else {shown, error}.
// Throws only for a name out of form or no letters.
export async function notesForEntry(entry, { name = entry && entry.id, get, picturePixels, letters } = {}) {
  if (!nameOk(name)) throw new Error("a notes file needs the pack's name: 1 to 15 plain characters, not " + JSON.stringify(name));
  if (!letters) throw new Error("a notes file needs the letters' table");
  if (typeof picturePixels !== "function") picturePixels = async () => { throw new Error("no way to read a picture's pixels"); };
  const fetchArg = get ? [get] : [];
  const facts = {
    name,
    version: Number.isInteger(entry.version) ? entry.version : 0,
    author: typeof entry.author === "string" ? entry.author : "",
    kind: Array.isArray(entry.categories) && typeof entry.categories[0] === "string" ? entry.categories[0] : "",
    description: typeof entry.description === "string" ? entry.description : "",
  };

  // the cover first: with it, the manual has one picture less of room
  let cover = null, coverPicture = null;
  if (pictureOf(entry)) {
    const got = await pixelsOf(() => downloadPicture(entry, ...fetchArg), picturePixels, COVER_PICTURE);
    coverPicture = got.picture;
    cover = { shown: !!got.picture, error: got.error };
  }

  let manual = null, manualFile = null, pictures = [];
  const given = {};
  const unitPath = unitManualPath(entry);
  if (unitPath) {
    const forTheUnit = unitPath !== (entry.manual && entry.manual.path);
    try {
      manualFile = await downloadUnitManual(entry, ...fetchArg);
      manual = { path: unitPath, forTheUnit, chapters: 0, error: null };
    } catch (e) {
      manual = { path: unitPath, forTheUnit, chapters: 0, error: message(e) };
    }
  }
  if (manualFile) {
    const room = NOTES_PICTURES_MOST - (coverPicture ? 1 : 0);
    const paths = manualFile.tree.pictures;
    const got = await Promise.all(paths.map((path, n) => n < room
      ? pixelsOf(() => downloadManualPicture(entry, path, ...fetchArg), picturePixels, SCREEN_PICTURE)
      : Promise.resolve({ picture: null, error: "no room left on the unit for more pictures" })));
    paths.forEach((path, n) => {
      if (got[n].picture) given[path] = got[n].picture;
      pictures.push({ path, shown: !!got[n].picture, error: got[n].error });
    });
  }

  // the file; past the unit's most, the manual's pictures go, then the manual (never the facts)
  const make = (withManual, withPictures) => notesFile({ ...facts, manual: withManual ? manualFile.bytes : null, manualPath: withManual ? manualFile.path : "",
    pictures: withPictures ? given : null, cover: coverPicture }, letters);
  let bytes = null;
  const tries = manualFile ? [[true, true], [true, false], [false, false]] : [[false, false]];
  let last = null;
  for (const [withManual, withPictures] of tries) {
    try { bytes = make(withManual, withPictures); } catch (e) { last = e; continue; }
    if (!last) break;                                     // all went in
    if (manual && !withManual) manual.error = message(last);
    if (!withPictures) for (const p of pictures) if (p.shown) Object.assign(p, { shown: false, error: message(last) });
    break;
  }
  if (!bytes) throw last;
  if (manual && !manual.error) manual.chapters = bytes[18];
  return { path: NOTES_FOLDER + "/" + name + ".ofn", bytes, manual, pictures, cover };
}

// ---- the pictures in a browser ----------------------------------------------------------------------------------------

const to565 = (r, g, b) => ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
const CLEAR = 24;              // alpha at most this: a clear pixel
const COLOURED = 64;           // a pixel whose channels differ by more than this is clearly coloured

// A PNG's bytes as 16-bit pixels fitted into {width, height}: decoded by the browser (createImageBitmap), drawn into an
// OffscreenCanvas scaled down to fit the box with its proportions kept (a smaller picture keeps its size, so its line
// stays sharp), and read. What is see-through is laid over the unit's black. For the kind "cover", the pack's picture,
// line art on a clear ground made for a light page, is turned for the unit's black: a clear pixel is black, a grey or
// dark one a light grey of the same weight (its lightness turned round), a clearly coloured one keeps its colour.
// {w, h, pixels}; throws when the browser cannot decode it.
export async function browserPicturePixels(bytes, { width, height, kind } = {}) {
  const bitmap = await createImageBitmap(new Blob([bytes], { type: "image/png" }));
  try {
    const scale = Math.min(1, width / bitmap.width, height / bitmap.height);
    const w = Math.max(1, Math.min(width, Math.round(bitmap.width * scale))), h = Math.max(1, Math.min(height, Math.round(bitmap.height * scale)));
    const canvas = new OffscreenCanvas(w, h), context = canvas.getContext("2d");
    context.imageSmoothingEnabled = true;
    context.imageSmoothingQuality = "high";
    context.drawImage(bitmap, 0, 0, w, h);
    const data = context.getImageData(0, 0, w, h).data, pixels = new Uint16Array(w * h);
    for (let i = 0; i < w * h; i++) {
      let r = data[4 * i], g = data[4 * i + 1], b = data[4 * i + 2];
      const a = data[4 * i + 3];
      if (kind === "cover") {
        if (a <= CLEAR) { pixels[i] = 0; continue; }
        const most = Math.max(r, g, b), least = Math.min(r, g, b);
        if (most - least <= COLOURED) r = g = b = 255 - ((most + least) >> 1);
      }
      pixels[i] = to565((r * a + 127) / 255 | 0, (g * a + 127) / 255 | 0, (b * a + 127) / 255 | 0);
    }
    return { w, h, pixels };
  } finally {
    bitmap.close();
  }
}
