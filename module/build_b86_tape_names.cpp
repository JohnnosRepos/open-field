// Base 86: the disk mode's folder of a tape with a long name opens that tape. Nothing in it is made for one pack.
//
// When the disk mode opens, the firmware makes a folder for each tape, named as the tape is, and asks for the tape of each
// folder by its name (the place 0x8fcbbe16). It asks for the name's first 12 letters, in lower case. A name typed on the
// unit may be longer, and one a pack gave (op1f_tape_ask) may hold capitals: no tape has the shortened name, so the firmware
// made a new, empty tape of that name in the first free place, and the folder of the owner's tape showed that one. With no
// place free the tape had no folder at all.
//
// Here (op1f_tape_folder_name, from the stub in module/build_b86_tape_names.s) a name that a tape on the unit has as it
// stands is handed on whole: what follows finds that tape, and makes nothing. So two tapes whose first 12 letters are the
// same, and a tape whose whole name is another's shortened one, each have their own folder. Any other name, a folder made
// on the computer, is shortened by the firmware as before. What the computer does with the folder afterwards (its files
// read or written, the tape renamed or deleted) finds the tape by the same whole name, as it does for a short one: so a
// deleted folder is its own tape deleted, not the empty one.
//   A new name given to a folder on the computer is shortened at another place of the firmware's, which stays as it is:
//   taken whole there, a name that another tape has would make two tapes of one name.
//   Who calls: the disk mode's thread, as it builds its folders and when the computer makes one.
//
// Both texts are the firmware's text objects. The one handed out is made with the firmware's own call and given back by
// the firmware's code behind the place, which looks at its room: more than fifteen bytes stand in a block of the heap.
// An empty tape made that way under an older base is a tape like any other, and stays until the owner deletes it.
#include "build_r6e_card.h"

typedef unsigned int u32;

typedef int (*LabelKnownFn)(const void* name);
typedef void (*TextMakeFn)(void* out, const char* text);
typedef void (*NameShortFn)(void* out, const void* name);

#ifndef OP1F_HOST                                           // the harness has its own: STOCK_LABEL_KNOWN, STOCK_TEXT_MAKE, STOCK_NAME_SHORT
#define STOCK_LABEL_KNOWN ((LabelKnownFn)0x8d4fcd5cu)      // (text object): not 0 when a place of the unit's tapes has that very label
#define STOCK_TEXT_MAKE ((TextMakeFn)0x8c03e434u)          // a text object from a C text
#define STOCK_NAME_SHORT ((NameShortFn)0x8fcbbbaeu)        // (text object to make, text object): its first 12 letters, in lower case
#endif

// The firmware's text object, 28 bytes: the characters inside it while its room is under 16, else a pointer to them.
struct FwText {
    u32 head;
    union { char inside[16]; const char* block; } chars;
    u32 length, room;
};
static_assert(sizeof(FwText) == 28 || sizeof(void*) != 4, "the firmware's text object");

static const char TAPES_LOG[] = "../src/main/op1f_tapes.cpp";
enum { INSIDE = 16, SHORT = 12 };

extern "C" void op1f_tape_folder_name(void* out, const void* name) OP1F_NAMED("op1f_tape_folder_name");
extern "C" void op1f_tape_folder_name(void* out, const void* name) {
    if (!STOCK_LABEL_KNOWN(name)) {
        STOCK_NAME_SHORT(out, name);
        return;
    }
    const FwText* text = (const FwText*)name;
    const char* chars = text->room < (u32)INSIDE ? text->chars.inside : text->chars.block;
    STOCK_TEXT_MAKE(out, chars);
    if (text->length > (u32)SHORT) op1f_log(3, TAPES_LOG, 4, "tapes: the disk mode's folder '%.150s' opens the tape of that name", chars);
}
