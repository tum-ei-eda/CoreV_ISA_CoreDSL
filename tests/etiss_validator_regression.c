/* Exercise architectural boundaries affected by strict CoreDSL validation. */
#include <stdint.h>
#include <stdio.h>

static int failures;

static void check(const char *name, uint32_t actual, uint32_t expected) {
    if (actual != expected) {
        printf("FAIL %s: %08lx != %08lx\n", name,
               (unsigned long)actual, (unsigned long)expected);
        ++failures;
    }
}

int main(void) {
    uint32_t result, a = UINT32_MAX, b = 1;
    __asm__ volatile("add %0, %1, %2" : "=r"(result) : "r"(a), "r"(b));
    check("add wrap", result, 0);
    __asm__ volatile("sub %0, zero, %1" : "=r"(result) : "r"(b));
    check("sub wrap", result, UINT32_MAX);
    __asm__ volatile("slt %0, %1, %2" : "=r"(result) : "r"(a), "r"(b));
    check("signed compare", result, 1);
    __asm__ volatile("sltu %0, %1, %2" : "=r"(result) : "r"(a), "r"(b));
    check("unsigned compare", result, 0);
    __asm__ volatile("li %0, 0\ncv.beqimm %1, -1, 1f\nli %0, 1\n1:"
                     : "=&r"(result) : "r"(a));
    check("negative branch immediate equal", result, 0);
    __asm__ volatile("li %0, 0\ncv.bneimm %1, -1, 1f\nli %0, 1\n1:"
                     : "=&r"(result) : "r"(a));
    check("negative branch immediate unequal", result, 1);
    a = UINT32_C(0x80000000);
    __asm__ volatile("srai %0, %1, 4" : "=r"(result) : "r"(a));
    check("arithmetic shift", result, UINT32_C(0xf8000000));

    a = b = UINT32_MAX;
    __asm__ volatile("mul %0, %1, %2" : "=r"(result) : "r"(a), "r"(b));
    check("multiply low word", result, 1);
    __asm__ volatile("mulhu %0, %1, %2" : "=r"(result) : "r"(a), "r"(b));
    check("unsigned multiply high word", result, UINT32_C(0xfffffffe));
    a = UINT32_C(0x80000000);
    b = 2;
    __asm__ volatile("mulh %0, %1, %2" : "=r"(result) : "r"(a), "r"(b));
    check("signed multiply high word", result, UINT32_MAX);

    a = UINT32_C(0xfedcba98);
    __asm__ volatile("csrw mscratch, %1\ncsrr %0, mscratch"
                     : "=r"(result) : "r"(a) : "memory");
    check("CSR high bit", result, a);

    /* A full unsigned halfword product needs 32 bits before rounding. */
    a = b = UINT32_C(0xffff);
    __asm__ volatile("cv.mulurn %0, %1, %2, 0"
                     : "=r"(result) : "r"(a), "r"(b));
    check("unsigned product, shift zero", result, UINT32_C(0xfffe0001));
    __asm__ volatile("cv.mulurn %0, %1, %2, 1"
                     : "=r"(result) : "r"(a), "r"(b));
    check("unsigned product, rounding", result, UINT32_C(0x7fff0001));
    result = UINT32_MAX;
    __asm__ volatile("cv.macurn %0, %1, %2, 1"
                     : "+r"(result) : "r"(a), "r"(b));
    check("rounded product with accumulator carry", result, UINT32_C(0xffff0000));
    a = UINT32_C(0xfffe);
    b = 3;
    __asm__ volatile("cv.mulsrn %0, %1, %2, 0"
                     : "=r"(result) : "r"(a), "r"(b));
    check("signed product", result, UINT32_C(0xfffffffa));

    a = 3;
    b = 1;
    result = 0;
    __asm__ volatile("cv.macun %0, %1, %2, 1" : "+r"(result) : "r"(a), "r"(b));
    check("unsigned MAC encoding", result, 1);
    result = 0;
    __asm__ volatile("cv.macurn %0, %1, %2, 1" : "+r"(result) : "r"(a), "r"(b));
    check("unsigned rounded MAC encoding", result, 2);
    a = UINT32_C(0xfffe);
    b = 3;
    result = 1;
    __asm__ volatile("cv.macsn %0, %1, %2, 1" : "+r"(result) : "r"(a), "r"(b));
    check("signed MAC encoding", result, UINT32_C(0xfffffffd));
    result = 1;
    __asm__ volatile("cv.macsrn %0, %1, %2, 1" : "+r"(result) : "r"(a), "r"(b));
    check("signed rounded MAC encoding", result, UINT32_C(0xfffffffe));
    a = UINT32_C(0xfffe0000);
    b = UINT32_C(0x00030000);
    result = 1;
    __asm__ volatile("cv.machhsn %0, %1, %2, 1" : "+r"(result) : "r"(a), "r"(b));
    check("signed high-half MAC encoding", result, UINT32_C(0xfffffffd));
    result = 1;
    __asm__ volatile("cv.machhsrn %0, %1, %2, 1" : "+r"(result) : "r"(a), "r"(b));
    check("signed rounded high-half MAC encoding", result, UINT32_C(0xfffffffe));
    a = UINT32_C(0x00030000);
    b = UINT32_C(0x00010000);
    result = 0;
    __asm__ volatile("cv.machhun %0, %1, %2, 1" : "+r"(result) : "r"(a), "r"(b));
    check("unsigned high-half MAC encoding", result, 1);
    result = 0;
    __asm__ volatile("cv.machhurn %0, %1, %2, 1" : "+r"(result) : "r"(a), "r"(b));
    check("unsigned rounded high-half MAC encoding", result, 2);

    /* Encode SIMD directly; GCC's optimizer does not enable xcvsimd. */
    a = UINT32_C(0xfffe0003);
    b = UINT32_C(0x0001ffff);
    __asm__ volatile(".insn r 0x7b, 0, 0x10, %0, %1, %2"
                     : "=r"(result) : "r"(a), "r"(b));
    check("SIMD signed lane selection", result, UINT32_C(0xfffeffff));

    uint32_t memory[3] = {UINT32_C(0xaabbccdd), 0, UINT32_C(0x55667788)};
    uint32_t *address = &memory[1];
    a = UINT32_C(0x8001);
    __asm__ volatile(".insn s 0x2b, 1, %1, 0(%0)"
                     : "+r"(address) : "r"(a) : "memory");
    check("halfword store", memory[1], UINT32_C(0x8001));
    __asm__ volatile(".insn i 0x0b, 1, %0, %1, 0"
                     : "=&r"(result), "+r"(address) : : "memory");
    check("halfword sign extension", result, UINT32_C(0xffff8001));
    a = UINT32_C(0x89abcdef);
    __asm__ volatile(".insn s 0x2b, 2, %1, 4(%0)"
                     : "+r"(address) : "r"(a) : "memory");
    check("word store", memory[1], a);
    check("post-increment", (uintptr_t)address, (uintptr_t)&memory[2]);
    address = &memory[1];
    __asm__ volatile(".insn i 0x0b, 2, %0, %1, 0"
                     : "=&r"(result), "+r"(address) : : "memory");
    check("word load", result, a);
    check("memory before", memory[0], UINT32_C(0xaabbccdd));
    check("memory after", memory[2], UINT32_C(0x55667788));

    /* The CPU supports FD while the C ABI remains the soft-float ilp32 ABI. */
    uint64_t boxed = 0;
    a = UINT32_C(0x3f800000);
    b = UINT32_C(0x40000000);
    __asm__ volatile(".option push\n.option arch, +f,+d\n"
                     "fmv.w.x f0, %1\nfmv.w.x f1, %2\n"
                     "fadd.s f2, f0, f1\nfsd f2, 0(%0)\n.option pop"
                     : : "r"(&boxed), "r"(a), "r"(b) : "memory");
    check("single-precision result", (uint32_t)boxed, UINT32_C(0x40400000));
    check("NaN boxing", (uint32_t)(boxed >> 32), UINT32_MAX);

    printf("validator regression: %s\n", failures ? "FAIL" : "PASS");
    return failures != 0;
}
