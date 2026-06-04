// Recursion / call-stack sanity kernel for CVA6 (RV64IMAC, no FPU).
//
// Hammers the call/return path and the stack with deep recursion, then
// cross-checks against iterative references: recursive Fibonacci vs the
// iterative closed loop, recursive Ackermann(2,n) vs its 2n+3 identity, and
// a recursive 64-bit GCD vs known pairs. Everything is integer-only and
// self-checking; exit is PASS (0) / FAIL (#bad sections) via the finisher.
#include "bsp.h"

// opaque barrier: stop the compiler folding the recursion away at -Os
#define BARRIER_I(x) __asm__ volatile("" : "+r"(x))

static uint64_t fib_rec(uint64_t n)
{
    if (n < 2) return n;
    uint64_t r = fib_rec(n - 1) + fib_rec(n - 2);
    BARRIER_I(r);
    return r;
}

static uint64_t fib_iter(uint64_t n)
{
    uint64_t a = 0, b = 1;
    for (uint64_t i = 0; i < n; i++) {
        uint64_t t = a + b;
        a = b;
        b = t;
        BARRIER_I(a);
    }
    return a;
}

// Ackermann(2, n) == 2n + 3, but evaluated the painful (deeply recursive) way.
static uint64_t ack(uint64_t m, uint64_t n)
{
    if (m == 0) return n + 1;
    if (n == 0) return ack(m - 1, 1);
    uint64_t r = ack(m - 1, ack(m, n - 1));
    BARRIER_I(r);
    return r;
}

static uint64_t gcd_rec(uint64_t a, uint64_t b)
{
    return b ? gcd_rec(b, a % b) : a;  // exercises remainder (M extension) too
}

int main(int hartid, void *dtb)
{
    (void)hartid; (void)dtb;
    int bad = 0;

    printf("fib: recursion/stack sanity (RV64IMAC)\n");

    uint64_t n = 24;
    BARRIER_I(n);
    uint64_t r = fib_rec(n), i = fib_iter(n);
    printf("  fib(%u)   rec=%u iter=%u  %s\n",
           (unsigned)n, (unsigned)r, (unsigned)i, r == i ? "PASS" : "FAIL");
    bad += (r != i);

    uint64_t an = 10;
    BARRIER_I(an);
    uint64_t a = ack(2, an);
    printf("  ack(2,%u) = %u (expect %u)  %s\n",
           (unsigned)an, (unsigned)a, (unsigned)(2 * an + 3),
           a == 2 * an + 3 ? "PASS" : "FAIL");
    bad += (a != 2 * an + 3);

    uint64_t x = 0xfedcba9876543210ULL, y = 0x0f0f0f0f0f0f0f0fULL;
    BARRIER_I(x);
    uint64_t g = gcd_rec(x, y);
    // gcd cross-check: g divides both and gcd(x/g, y/g) == 1
    int ok = g && x % g == 0 && y % g == 0 && gcd_rec(x / g, y / g) == 1;
    printf("  gcd = %x%x  %s\n", (unsigned)(g >> 32), (unsigned)g,
           ok ? "PASS" : "FAIL");
    bad += !ok;

    printf("RESULT %s\n", bad ? "FAIL" : "PASS");
    return bad;
}
