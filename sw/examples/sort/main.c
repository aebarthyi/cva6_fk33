// Data-movement / branch sanity kernel for CVA6 (RV64IMAC, no FPU).
//
// Fills a 4096-element u64 array from a PRNG, heapsorts it (heavy on loads,
// stores and data-dependent branches), and self-checks three invariants:
//   1. the result is non-decreasing;
//   2. XOR of all elements is unchanged (no element corrupted);
//   3. sum of all elements is unchanged (mod 2^64) — together with the XOR
//      this makes a silently-dropped/duplicated element very unlikely to pass.
// Exit is PASS (0) / FAIL (#bad checks) via the finisher.
#include "bsp.h"

#define N 4096

static uint64_t data[N];                 /* .bss — cleared by crt0 */

static uint64_t rng_state = 0xdeadbeefcafef00dULL;
static uint64_t rng(void)                /* xorshift64* */
{
    uint64_t x = rng_state;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    rng_state = x;
    return x * 0x2545f4914f6cdd1dULL;
}

static void sift_down(uint64_t *a, uint64_t start, uint64_t end)
{
    uint64_t root = start;
    for (;;) {
        uint64_t child = 2 * root + 1;
        if (child > end) return;
        if (child + 1 <= end && a[child] < a[child + 1]) child++;
        if (a[root] >= a[child]) return;
        uint64_t t = a[root]; a[root] = a[child]; a[child] = t;
        root = child;
    }
}

static void heapsort(uint64_t *a, uint64_t n)
{
    if (n < 2) return;
    for (uint64_t start = n / 2; start-- > 0; )
        sift_down(a, start, n - 1);
    for (uint64_t end = n - 1; end > 0; end--) {
        uint64_t t = a[0]; a[0] = a[end]; a[end] = t;
        sift_down(a, 0, end - 1);
    }
}

int main(int hartid, void *dtb)
{
    (void)hartid; (void)dtb;
    int bad = 0;

    printf("sort: heapsort of %u u64 (RV64IMAC)\n", (unsigned)N);

    uint64_t xor0 = 0, sum0 = 0;
    for (int i = 0; i < N; i++) {
        data[i] = rng();
        xor0 ^= data[i];
        sum0 += data[i];
    }

    heapsort(data, N);

    uint64_t xor1 = 0, sum1 = 0, inversions = 0;
    for (int i = 0; i < N; i++) {
        xor1 ^= data[i];
        sum1 += data[i];
        if (i && data[i - 1] > data[i]) inversions++;
    }

    printf("  ordered:  %u inversions  %s\n", (unsigned)inversions,
           inversions ? "FAIL" : "PASS");
    bad += (inversions != 0);
    printf("  xor:      %x%x vs %x%x  %s\n",
           (unsigned)(xor0 >> 32), (unsigned)xor0,
           (unsigned)(xor1 >> 32), (unsigned)xor1,
           xor0 == xor1 ? "PASS" : "FAIL");
    bad += (xor0 != xor1);
    printf("  sum:      %x%x vs %x%x  %s\n",
           (unsigned)(sum0 >> 32), (unsigned)sum0,
           (unsigned)(sum1 >> 32), (unsigned)sum1,
           sum0 == sum1 ? "PASS" : "FAIL");
    bad += (sum0 != sum1);

    printf("RESULT %s\n", bad ? "FAIL" : "PASS");
    return bad;
}
