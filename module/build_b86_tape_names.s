/* Base 86: the place 0x8fcbbe16, where the disk mode asks for the tape of a folder's name (form "call",
 * profiles/op1f-1.7.3.json, group base). The logic is in module/build_b86_tape_names.cpp.
 *
 * The eight bytes there are three whole instructions: the first argument, the text object to make, from R7; the call that
 * makes the shortened name in it; and 16 into R5, which the code behind compares a text's room with. The second argument, the
 * whole name, is in R1 already. No jump lands inside them. So the stub makes the first argument, calls ours with twelve
 * bytes of argument space, and leaves 16 in R5. R7 and what else the code behind reads are kept by the compiled callee.
 */
.text
.align 2

.global op1f_tape_folder_stub
.type op1f_tape_folder_stub, STT_FUNC
op1f_tape_folder_stub:
    [--SP] = RETS;
    SP += -12;                          /* the argument space of the call */
    R0 = R7;                            /* the text object to make */
    CALL op1f_tape_folder_name;
    SP += 12;
    RETS = [SP++];
    R5 = 16 (X);                        /* the displaced load: the room from which a text stands in a block */
    RTS;
.size op1f_tape_folder_stub, .-op1f_tape_folder_stub
