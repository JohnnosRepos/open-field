/* After base 82: tapes asked for by a pack. The stub for the place 0x8c0d865c (profiles/op1f-1.7.3.json, group base, form
 * "call"); the logic is in module/build_b83_tape_asks.cpp. The other place of this part, 0x8c0d7246, is a whole call of the
 * firmware's, so the compiled function op1f_tape_row stands there with no stub.
 *
 * The place is in the tape list's delete (0x8c0d863c): the load of the list's tape type from its object (P5 + 0x7c) into
 * R1, and the call of the list's pick of the tape to load next (0x8c0d8560) with the place deleted in R0. The loader puts a
 * call of op1f_tape_next_stub over the eight bytes. The stub makes the load as it was and goes on into the compiled
 * function with a jump, so that the function returns behind the eight bytes with the delete's own stack, which gives it
 * the argument space it gave the firmware's call. The delete reads no answer and loads R0 and R1 afresh; P2 is a
 * register any called function may change.
 */
.section .text
.align 2

.global op1f_tape_next_stub
.type op1f_tape_next_stub, STT_FUNC
op1f_tape_next_stub:
    R1 = [P5 + 0x7c];                       /* the list's tape type, as the firmware loads it */
    P2.H = op1f_tape_next;
    P2.L = op1f_tape_next;
    JUMP (P2);                              /* (place, type): it returns to the delete */
.size op1f_tape_next_stub, .-op1f_tape_next_stub
