// Base 85: the PACKS page (module/build_b85_packs.cpp), what its units share. Names between the base's own units, no
// pack's: the list of the pack files on the unit, the four presses the page hands on (the manual, a pin, a mark, the
// removal), and the firmware's file calls the page and the units behind it read with.
//
// The list: every *.pack of user/pk but base.pack, sorted by the name its header gives (a file whose header is not
// read: by its file's name), at most OP1F_PACKS_MOST. An index below is a place in that sorted list, from 0. The list is
// read again each time the page opens, a pack a frame, on the display thread; an index stays the same pack until then.
//
// The notes file of a pack (the contract of piece 83, section 3): user/pf/manuals/<name>.ofn, <name> the header's name.

#ifndef OP1F_BUILD_B85_PACKS_H
#define OP1F_BUILD_B85_PACKS_H

enum { OP1F_PACKS_MOST = 128, OP1F_PACKS_PATH = 64 };

// The packs listed so far (the count is whole once the folder is listed, the facts come a pack a frame), and -1 while
// the folder was never listed: a listing is then asked for, done at the page's next frame work. Any thread.
extern "C" int op1f_packs_count() OP1F_NAMED("op1f_packs_count");
// A pack's name as its header gives it (or its file's name less .pack), 0 past the list. Any thread.
extern "C" const char* op1f_packs_name(unsigned index) OP1F_NAMED("op1f_packs_name");
// 1 when the pack's notes file is there, in form, and holds a manual (chapters and ops); 0 otherwise or not read yet.
extern "C" int op1f_packs_has_manual(unsigned index) OP1F_NAMED("op1f_packs_has_manual");
// The notes file's path into `out` (user/pf/manuals/<name>.ofn): its length, or 0 when the name cannot make one or
// `room` is too small.
extern "C" int op1f_packs_notes_path(unsigned index, char* out, unsigned room) OP1F_NAMED("op1f_packs_notes_path");
// The chosen row of the page.
extern "C" unsigned op1f_packs_chosen() OP1F_NAMED("op1f_packs_chosen");

// The options unit's (module/build_r8_options.cpp): the page asked open from the settings' row ALL PACKS (the key
// thread's count; the page opens at its next frame work).
extern "C" void op1f_packs_ask_open(unsigned from_settings) OP1F_NAMED("op1f_packs_ask_open");

// The presses the page hands on, from its frame work on the display thread (never from the key thread): blue press,
// grey press, red press on the chosen pack, and T4. packs_open_manual is the manual reader's (build_b85_reader.cpp);
// packs_mark (a mark for removal put on or taken off) and packs_remove_marked (the marked files handed to the door,
// op1f_door_ask_remove of module/build_r4c_door.h) are build_b85_packs.cpp's; packs_pin is empty there until the pins.
extern "C" void packs_open_manual(unsigned index) OP1F_NAMED("packs_open_manual");
extern "C" void packs_pin(unsigned index) OP1F_NAMED("packs_pin");
extern "C" void packs_mark(unsigned index) OP1F_NAMED("packs_mark");
extern "C" void packs_remove_marked() OP1F_NAMED("packs_remove_marked");

// PACKS asked open again as it was last opened (from the settings or not), the same pack chosen: the reader's ochre
// press. Whether PACKS is up. The display thread.
extern "C" void op1f_packs_back() OP1F_NAMED("op1f_packs_back");
extern "C" int op1f_packs_is_open() OP1F_NAMED("op1f_packs_is_open");

// The manual reader (module/build_b85_reader.cpp), for the units that come next (the shortcut, the pins, the state
// file). Display thread, from frame work.
//   op1f_reader_open   reads the notes file of the pack `name` (user/pf/manuals/<name>.ofn) and shows its manual at
//                      `place` px down its layout (held inside it), or its first screen for -1; over PACKS or any
//                      screen. A file that is refused opens nothing (op1f_reader_note says why for PACKS).
//   op1f_reader_is_open  1 while a manual is shown.
//   op1f_reader_name   the pack whose manual is shown, 0 when none.
//   op1f_reader_place  the place shown, px down the layout, -1 for the first screen (or when none is shown).
//   op1f_reader_close  closes the manual at the next frame; the screen under it comes back.
//   op1f_reader_note   the line PACKS shows for the pack `name` in place of its manual's (a manual that is being read,
//                      or did not open), 0 for none.
//   op1f_reader_frame  the reader's frame work, from op1f_packs_frame.
extern "C" void op1f_reader_open(const char* name, int place) OP1F_NAMED("op1f_reader_open");
extern "C" int op1f_reader_is_open() OP1F_NAMED("op1f_reader_is_open");
extern "C" const char* op1f_reader_name() OP1F_NAMED("op1f_reader_name");
extern "C" int op1f_reader_place() OP1F_NAMED("op1f_reader_place");
extern "C" void op1f_reader_close() OP1F_NAMED("op1f_reader_close");
extern "C" const char* op1f_reader_note(const char* name) OP1F_NAMED("op1f_reader_note");
extern "C" void op1f_reader_frame(unsigned short* fb) OP1F_NAMED("op1f_reader_frame");

#ifndef OP1F_HOST
// The firmware's file calls, the same the door uses (module/build_r4c_door.cpp says how each was read). Display thread.
typedef int (*Op1fB85FileOpenFn)(const char* path, const char* mode);                  // a descriptor, negative on a failure
typedef int (*Op1fB85FileReadFn)(void* buffer, int size, int count, int descriptor);   // the count read
typedef int (*Op1fB85FileCloseFn)(int descriptor);
typedef int (*Op1fB85FileSeekFn)(int descriptor, unsigned low, unsigned high, int from);   // the new place's low word
typedef int (*Op1fB85FileSizeFn)(const char* path);                                    // -1 when there is no file
typedef void* (*Op1fB85DirOpenFn)(const char* path);                                   // 0 when it cannot be opened
typedef void* (*Op1fB85DirNextFn)(void* handle);                                       // an entry, its name at +11; 0 at the end
typedef int (*Op1fB85DirCloseFn)(void* handle);
#define B85_FILE_OPEN ((Op1fB85FileOpenFn)0x8fc8a9d8u)
#define B85_FILE_READ ((Op1fB85FileReadFn)0x8fc8a9a8u)
#define B85_FILE_CLOSE ((Op1fB85FileCloseFn)0x8fc8a994u)
#define B85_FILE_SEEK ((Op1fB85FileSeekFn)0x8c0a3630u)
#define B85_READ_MODE ((const char*)0x848daec0u)          // the text "rb", which the open compares its mode with
#define B85_FILE_SIZE ((Op1fB85FileSizeFn)0x8c051f9cu)
#define B85_DIR_OPEN ((Op1fB85DirOpenFn)0x8c051e28u)
#define B85_DIR_NEXT ((Op1fB85DirNextFn)0x8c0a4bd0u)
#define B85_DIR_CLOSE ((Op1fB85DirCloseFn)0x8c0a57d4u)
#define B85_DIR_NAME_AT 11
#define B85_DISK_OPEN (*(volatile unsigned*)0x84d25bccu)   // not 0 while the disk mode is open: no file work then
#endif

#endif
