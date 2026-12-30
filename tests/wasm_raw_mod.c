// WASM raw full-frame guest call + extended hook call-frame probe (compiled to mod.wasm by the Makefile test target).
// Uses rm_guest_call_raw / rm_call_point_raw against synthetic game.item.effect (0x4FAFC4) plus BEFORE/AROUND/AFTER
// hooks that exercise extended stack args, VFP words and r1-r3 results through the rm_call_* imports.
#include "rmod_wasm.h"

#define S(x) (x), (int)(sizeof(x) - 1)

static int hook_calls;
static int before_ok, around_ok, after_ok;

RM_EXPORT("on_raw_before") void on_raw_before(int call) {
    int ok = 1;
    hook_calls++;
    if (rm_call_arg(call, 10) != 0x07) ok = 0;             // stack word 6
    if (rm_call_arg(call, 14) != 0x0B) ok = 0;             // stack word 10
    if (rm_call_arg(call, 5000) != -1) ok = 0;             // out of range
    if (rm_call_arg_vfp(call, 0) != 0x3FC00000) ok = 0;    // s0 = 1.5f
    if (rm_call_arg_vfp(call, 64) != -1) ok = 0;           // out of range
    if (rm_call_result_vfp(call, 0) != -1) ok = 0;         // result read before terminal rejected
    if (rm_call_set_arg(call, 8, 0x3005) != 0) ok = 0;     // stack[4] -> r12 low half
    if (rm_call_set_arg(call, 14, 0x0C) != 0) ok = 0;      // stack[10] -> r3 xor
    if (rm_call_set_arg_vfp(call, 2, 0x40800000) != 0) ok = 0;  // s2 = 4.0f
    if (rm_call_arg(call, 8) != 0x3005) ok = 0;
    if (rm_call_arg_vfp(call, 2) != 0x40800000) ok = 0;
    before_ok = ok;
}

RM_EXPORT("on_raw_around") void on_raw_around(int call) {
    int ok = 1;
    if (rm_call_arg_vfp(call, 0) != 0x3FC00000) ok = 0;
    if (rm_call_next(call) != 0) { around_ok = 0; return; }
    if (rm_call_result(call) != 0x11) ok = 0;
    if (rm_call_result_r(call, 0) != 0x11) ok = 0;
    if (rm_call_result_r(call, 1) != 0x22) ok = 0;
    if (rm_call_result_r(call, 2) != 0x0C) ok = 0;
    if (rm_call_result_r(call, 3) != 0x7C) ok = 0;
    if (rm_call_result_r(call, 4) != -1) ok = 0;
    if (rm_call_arg_vfp(call, 0) != -1) ok = 0;            // argument no longer live after next
    if (rm_call_result_vfp(call, 0) != 0x41000000) ok = 0; // s0 = 8.0f (1.5 + 2.5 + 4.0)
    if (rm_call_result_vfp(call, 3) != 0x40D00000) ok = 0; // s3 = 6.5f
    if (rm_call_set_result_r(call, 1, 0x122) != 0) ok = 0;
    if (rm_call_set_result_r(call, 2, 0x130C) != 0) ok = 0;
    if (rm_call_set_result_r(call, 3, 0x1007C) != 0) ok = 0;
    if (rm_call_set_result_vfp(call, 0, 0x40900000) != 0) ok = 0;  // s0 = 4.5f
    if (rm_call_set_result_vfp(call, 63, 0xCAFEBABE) != 0) ok = 0;
    around_ok = ok;
}

RM_EXPORT("on_raw_after") void on_raw_after(int call) {
    int ok = 1;
    if (rm_call_result(call) != 0x11) ok = 0;
    if (rm_call_result_r(call, 0) != 0x11) ok = 0;
    if (rm_call_result_r(call, 1) != 0x122) ok = 0;
    if (rm_call_result_r(call, 2) != 0x130C) ok = 0;
    if (rm_call_result_r(call, 3) != 0x1007C) ok = 0;
    if (rm_call_result_vfp(call, 0) != 0x40900000) ok = 0;
    if (rm_call_result_vfp(call, 63) != 0xCAFEBABE) ok = 0;
    if (rm_call_arg_vfp(call, 0) != -1) ok = 0;
    if (rm_call_set_result_r(call, 0, 0x1111) != 0) ok = 0;
    if (rm_call_set_result_vfp(call, 63, 0xDEADBEEF) != 0) ok = 0;
    after_ok = ok;
}

static unsigned r_in[4], st_in[12], v_in[64], out_buf[70], pt_buf[70];
static int done;

#define FAIL(tag) do { rm_notify(S("wasm-raw"), S("fail " tag)); return; } while (0)

RM_EXPORT("on_frame") void on_frame(int kind) {
    if (kind != 1 || done) return;
    done = 1;
    r_in[0] = 1; r_in[1] = 2; r_in[2] = 0; r_in[3] = 4;
    st_in[0] = 0x10; st_in[1] = 0x20; st_in[2] = 0x30; st_in[3] = 0x40;
    st_in[4] = 0x1005; st_in[5] = 0x06; st_in[6] = 0x07; st_in[7] = 0x08;
    st_in[8] = 0x09; st_in[9] = 0x0A; st_in[10] = 0x0B; st_in[11] = 0x0C;
    for (int i = 0; i < 64; i++) v_in[i] = 0;
    v_in[0] = 0x3FC00000;   // s0 = 1.5f
    v_in[1] = 0x40200000;   // s1 = 2.5f
    v_in[2] = 0x40400000;   // s2 = 3.0f
    v_in[4] = 0;            // d2 low word
    v_in[5] = 0x40208000;   // d2 = 8.25
    v_in[32] = 0x12345678;
    // Hooked raw call: BEFORE/AFTER hooks around the synthetic original (BEFORE does not change r0 => 0x11).
    if (rm_guest_call_raw(0x4FAFC4, r_in, st_in, 12, v_in, 0, out_buf) != 0) FAIL("call");
    if (!before_ok) FAIL("before");
    if (!around_ok) FAIL("around");
    if (!after_ok) FAIL("after");
    if (hook_calls != 1) FAIL("count");
    if (out_buf[0] != 0x1111 || out_buf[1] != 0x122 || out_buf[2] != 0x130C || out_buf[3] != 0x1007C) FAIL("regs");
    if (out_buf[4] != 0x12123005 || out_buf[5] != 0x03000006) FAIL("meta");
    if (out_buf[6] != 0x40900000 || out_buf[9] != 0x40D00000 || out_buf[11] != 0x40308000 ||
        out_buf[38] != 0xEDCBA987 || out_buf[69] != 0xDEADBEEF) FAIL("vfp");
    // Raw call_point with original flag: bypasses all three hooks (hook_calls stays 1), base frame results.
    if (rm_call_point_raw(S("game.item.effect"), r_in, st_in, 12, v_in, RM_GUEST_RAW_ORIGINAL, pt_buf) != 0) FAIL("point");
    if (hook_calls != 1) FAIL("bypass");
    if (pt_buf[0] != 0x11 || pt_buf[1] != 0x22 || pt_buf[2] != 0x0C || pt_buf[3] != 0x7B) FAIL("p-regs");
    if (pt_buf[4] != 0x12121005 || pt_buf[5] != 0x03000006) FAIL("p-meta");
    if (pt_buf[6] != 0x40E00000 || pt_buf[9] != 0x40B00000 || pt_buf[11] != 0x40308000 ||
        pt_buf[38] != 0xEDCBA987 || pt_buf[69] != 0xC0DE0007) FAIL("p-vfp");
    // NULL r/v mean all zeros; stack words still delivered.
    if (rm_guest_call_raw(0x4FAFC4, 0, st_in, 12, 0, RM_GUEST_RAW_ORIGINAL, out_buf) != 0) FAIL("nullrv");
    if (out_buf[0] != 0x10 || out_buf[1] != 0x20 || out_buf[2] != 0x0C || out_buf[3] != 0x7B) FAIL("nullrv-out");
    // Error paths: bad address, stack_words over bound, NULL stack with words, bad flags, no output, bad pointers.
    if (rm_guest_call_raw(0xDEADBEEF, r_in, st_in, 12, v_in, 0, out_buf) != -1) FAIL("e-addr");
    if (rm_guest_call_raw(0x4FAFC4, r_in, st_in, 1048577, v_in, 0, out_buf) != -1) FAIL("e-big");
    if (rm_guest_call_raw(0x4FAFC4, r_in, 0, 1, v_in, 0, out_buf) != -1) FAIL("e-stack");
    if (rm_guest_call_raw(0x4FAFC4, r_in, st_in, 12, v_in, 2, out_buf) != -1) FAIL("e-flags");
    if (rm_guest_call_raw(0x4FAFC4, 0, st_in, 12, v_in, 0, 0) != -1) FAIL("e-out");
    if (rm_guest_call_raw(0x4FAFC4, (const unsigned *)0xfffffff0u, st_in, 12, v_in, 0, out_buf) != -1) FAIL("e-rptr");
    if (rm_call_point_raw("no.such.point", 13, r_in, st_in, 12, v_in, 1, out_buf) != -1) FAIL("e-point");
    rm_notify(S("wasm-raw"), S("ok"));
}

RM_EXPORT("rmod_init") int rmod_init(void) {
    if (rm_hook_add_addr(0x4FAFC4, RM_BEFORE, 10, S("on_raw_before"), 0) < 1) return 2;
    if (rm_hook_add_addr(0x4FAFC4, RM_AROUND, 10, S("on_raw_around"), 0) < 1) return 3;
    if (rm_hook_add_addr(0x4FAFC4, RM_AFTER, 10, S("on_raw_after"), 0) < 1) return 4;
    if (rm_event_add(S("host.frame"), 0, S("on_frame")) < 1) return 5;
    return 0;
}
