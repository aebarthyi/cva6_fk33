// DRAM/HBM sanity kernel for CVA6 (RV64IMAC, no FPU).
//
// Exercises the memory path well beyond the program image (the linker script
// places code+stack in the first ~1 MiB of RAM at 0x80000000; this tests a
// window at +8 MiB, safely inside QEMU virt's 128 MiB and the card's HBM).
// Three passes over the window, each fully written then verified:
//   1. address-in-address  (catches addressing/decode faults)
//   2. inverted address    (every bit toggles vs pass 1)
//   3. PRNG data           (catches stuck/coupled data bits)
// Exit is PASS (0) / FAIL (#bad passes) via the finisher.
#include "bsp.h"

#define TEST_BASE  0x80800000UL          /* DRAM base + 8 MiB */
#define TEST_BYTES (1UL << 20)           /* 1 MiB window      */
#define WORDS      (TEST_BYTES / 8)

static uint64_t rng_state;
static uint64_t rng(void)                /* xorshift64* */
{
    uint64_t x = rng_state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng_state = x;
    return x * 0x2545f4914f6cdd1dULL;
}

// One write-all-then-verify-all pass; pattern chosen by mode.
static uint64_t pass(int mode, uint64_t seed)
{
    volatile uint64_t *w = (volatile uint64_t *)TEST_BASE;
    uint64_t errors = 0;

    rng_state = seed;
    for (uint64_t i = 0; i < WORDS; i++) {
        uint64_t addr = TEST_BASE + i * 8;
        w[i] = mode == 0 ? addr
             : mode == 1 ? ~addr
             :             rng();
    }
    rng_state = seed;
    for (uint64_t i = 0; i < WORDS; i++) {
        uint64_t addr   = TEST_BASE + i * 8;
        uint64_t expect = mode == 0 ? addr
                        : mode == 1 ? ~addr
                        :             rng();
        if (w[i] != expect) {
            if (errors < 4)              /* don't flood the UART */
                printf("    MISMATCH @%x%x got=%x%x want=%x%x\n",
                       (unsigned)(addr >> 32), (unsigned)addr,
                       (unsigned)(w[i] >> 32), (unsigned)w[i],
                       (unsigned)(expect >> 32), (unsigned)expect);
            errors++;
        }
    }
    return errors;
}

int main(int hartid, void *dtb)
{
    (void)hartid; (void)dtb;
    static const char *name[3] = { "addr-in-addr", "inverted-addr", "prng-data" };
    int bad = 0;

    printf("memtest: %u KiB @ %x%x (RV64IMAC)\n",
           (unsigned)(TEST_BYTES >> 10),
           (unsigned)(TEST_BASE >> 32), (unsigned)TEST_BASE);

    for (int m = 0; m < 3; m++) {
        uint64_t errors = pass(m, 0x123456789abcdef0ULL + (uint64_t)m);
        printf("  %s: %u errors  %s\n", name[m], (unsigned)errors,
               errors ? "FAIL" : "PASS");
        bad += (errors != 0);
    }

    printf("RESULT %s\n", bad ? "FAIL" : "PASS");
    return bad;
}
