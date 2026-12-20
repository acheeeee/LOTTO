/* rsearch.c -- RANDOM sampling search for x^3+y^3+z^3 = k, at any height.
 *
 * Sequential search has to start at the bottom and walk up, so it can never
 * reach 10^18 or 10^20.  This samples instead: it lands on random spots at
 * whatever height you ask for.
 *
 * The trick that makes random landing cheap: don't pick d and then factor it
 * (factoring a random 10^15 number costs far more than the check itself).
 * Instead CONSTRUCT d as a product of random primes drawn from a precomputed
 * pool of primes for which k is already a cubic residue.  Then
 *   - d's factorisation is known for free, so the cube roots of k mod d come
 *     straight out of CRT, no factoring and no sieve;
 *   - every d sampled is automatically a usable d (a sequential scan wastes
 *     most of its d on the cubic-residue test);
 *   - each prime = 1 mod 3 triples the number of residue classes, so one
 *     constructed d yields 3^r classes and the construction cost amortises.
 *
 * Arithmetic is 256-bit (u256.h), which is what lets it go past 10^15.
 *
 * usage: rsearch k D B r seconds seed
 *   k       target (must be 3 or 6 mod 9)
 *   D       rough magnitude of d = x+y to sample
 *   B       height: candidates have |x-y| <= 2B
 *   r       number of prime factors to build d from
 *   seconds wall-clock budget
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <time.h>
#include <signal.h>
#include "u256.h"

/* Set by SIGTERM/SIGINT/SIGHUP so the main loop can leave cleanly and still print
 * its tally.  Without this, stopping the campaign threw away every candidate the
 * current band had drawn -- 45 minutes of work vanished the first time it
 * happened.  SIGHUP matters too: a dropped SSH connection hangs up the whole
 * process group, and the default action is to die silently.  The handler only
 * sets a flag; the printing stays in main(), where it is safe. */
static volatile sig_atomic_t stop_flag = 0;
static void on_stop(int sig) { (void)sig; stop_flag = 1; }

static inline uint64_t mulmod(uint64_t a, uint64_t b, uint64_t m) { return (uint64_t)((u128)a * b % m); }
static uint64_t powmod(uint64_t a, uint64_t e, uint64_t m) {
    uint64_t r = 1 % m; a %= m;
    while (e) { if (e & 1) r = mulmod(r, a, m); a = mulmod(a, a, m); e >>= 1; }
    return r;
}
static uint64_t inv_mod(uint64_t a, uint64_t m) {
    int64_t t = 0, nt = 1, r = (int64_t)m, nr = (int64_t)(a % m), q, tmp;
    while (nr) { q = r / nr; tmp = t - q * nt; t = nt; nt = tmp; tmp = r - q * nr; r = nr; nr = tmp; }
    if (r > 1) return 0;
    if (t < 0) t += (int64_t)m;
    return (uint64_t)t;
}
static uint64_t ipow3(int e) { uint64_t r = 1; while (e-- > 0) r *= 3; return r; }

/* cube roots of a mod prime p (p != 3, p does not divide a): 0, 1 or 3 roots */
static int cuberoots_p(uint64_t p, uint64_t a, uint64_t *out) {
    a %= p;
    if (a == 0) { out[0] = 0; return 1; }
    if (p == 2) { out[0] = 1; return 1; }
    if (p % 3 == 2) { out[0] = powmod(a, (2 * p - 1) / 3, p); return 1; }
    uint64_t q = (p - 1) / 3;
    if (powmod(a, q, p) != 1) return 0;
    uint64_t n = 2; while (powmod(n, q, p) == 1) n++;
    uint64_t omega = powmod(n, q, p);
    int s = 0; uint64_t t = p - 1; while (t % 3 == 0) { t /= 3; s++; }
    uint64_t x;
    if (s == 1) x = powmod(a, inv_mod(3, t), p);
    else {
        uint64_t lam = (t % 3 == 1) ? 2 : 1, w = (1 + t * lam) / 3;
        uint64_t x0 = powmod(a, w, p), A = powmod(a, t, p);
        uint64_t b = powmod(n, t, p), b3 = powmod(b, 3, p);
        int m = s - 1; uint64_t c = powmod(b3, ipow3(m - 1), p);
        uint64_t j = 0, pw = 1, gpow = 1;
        for (int i = 0; i < m; i++) {
            uint64_t h = powmod(mulmod(A, inv_mod(gpow, p), p), ipow3(m - 1 - i), p);
            uint64_t ji = 0, cc = 1;
            while (ji < 3 && cc != h) { cc = mulmod(cc, c, p); ji++; }
            if (ji == 3) return -1;
            j += ji * pw; gpow = mulmod(gpow, powmod(b3, ji * pw, p), p); pw *= 3;
        }
        uint64_t ord = ipow3(s), ex = (ord - (j * lam) % ord) % ord;
        x = mulmod(x0, powmod(b, ex, p), p);
    }
    if (powmod(x, 3, p) != a) return -1;
    out[0] = x; out[1] = mulmod(x, omega, p); out[2] = mulmod(x, mulmod(omega, omega, p), p);
    return 3;
}

/* ---------------- squares-mod-M bitmap (same filter as the scan) --------- */
#define SQM 2882880ULL
static uint64_t *sqbits;
static void build_sq(void) {
    sqbits = calloc(SQM / 64 + 1, 8);
    for (uint64_t s = 0; s < SQM; s++) { uint64_t r = (s * s) % SQM; sqbits[r >> 6] |= 1ULL << (r & 63); }
}
static inline int maybe_square(uint64_t r) { return (sqbits[r >> 6] >> (r & 63)) & 1; }
static uint64_t isqrt128(u128 v) {
    if (!v) return 0;
    uint64_t r = (uint64_t)sqrtl((long double)v);
    while (r > 0 && (u128)r * r > v) r--;
    while ((u128)(r + 1) * (r + 1) <= v) r++;
    return r;
}

static long double ld256(u256 a) {
    long double s = 0, m = 1;
    for (int i = 0; i < 4; i++) { s += (long double)a.v[i] * m; m *= 18446744073709551616.0L; }
    return s;
}
/* Delta = (4k - d^3 - 4z^3)/(3d) for z = -w < 0, computed in 256 bits.
   returns 0 and sets *ok=0 if the numerator is negative (Delta < 0). */
static u128 delta256(long long k, uint64_t d, uint64_t w, int *ok) {
    u256 A  = mul_u128_u64((u128)w * w, 4 * w);     /* 4w^3  = -4z^3 */
    u256 D3 = cube_u64(d);
    u256 t  = u256_add_small(A, 4 * k);
    if (u256_lt(t, D3)) { *ok = 0; return 0; }
    u256 N = u256_sub(t, D3);
    uint64_t rem; int ov;
    u128 q = div_u256_u64(N, 3 * d, &rem, &ov);
    if (ov) { *ok = 0; return 0; }
    *ok = (rem == 0);
    return q;
}
/* smallest w with 4w^3 >= T ; T given as u256 */
static uint64_t cbrt_ceil4(u256 T) {
    long double x = ld256(T) / 4.0L;
    long double c = cbrtl(x < 0 ? 0 : x);
    uint64_t w = (uint64_t)(c > 0 ? c : 0);
    if (w > 3) w -= 3;
    for (int i = 0; i < 64; i++) { u256 c3 = mul_u128_u64((u128)w * w, 4 * w); if (!u256_lt(c3, T)) break; w++; }
    while (w > 0) { u256 c3 = mul_u128_u64((u128)(w - 1) * (w - 1), 4 * (w - 1)); if (u256_lt(c3, T)) break; w--; }
    return w;
}
/* largest w with 4w^3 <= T */
static uint64_t cbrt_floor4(u256 T) {
    long double x = ld256(T) / 4.0L;
    long double c = cbrtl(x < 0 ? 0 : x);
    uint64_t w = (uint64_t)(c > 0 ? c : 0);
    if (w > 3) w -= 3;
    for (int i = 0; i < 64; i++) { u256 c3 = mul_u128_u64((u128)(w + 1) * (w + 1), 4 * (w + 1)); if (u256_lt(T, c3)) break; w++; }
    while (w > 0) { u256 c3 = mul_u128_u64((u128)w * w, 4 * w); if (!u256_lt(T, c3)) break; w--; }
    return w;
}

static uint64_t rng_s;
static inline uint64_t rnd(void) {
    rng_s += 0x9E3779B97F4A7C15ULL;
    uint64_t z = rng_s;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static long long K;
static void report(uint64_t d, uint64_t w, u128 Delta) {
    uint64_t s = isqrt128(Delta);
    i128 z = -(i128)w, x = ((i128)d + (i128)s) / 2, y = ((i128)d - (i128)s) / 2;
    char buf[3][64]; i128 v[3] = { x, y, z };
    for (int t = 0; t < 3; t++) {
        i128 u = v[t]; int neg = u < 0; u128 a = neg ? (u128)(-u) : (u128)u;
        char tmp[64]; int n = 0;
        if (!a) tmp[n++] = '0';
        while (a) { tmp[n++] = '0' + (int)(a % 10); a /= 10; }
        int m = 0; if (neg) buf[t][m++] = '-';
        while (n) buf[t][m++] = tmp[--n];
        buf[t][m] = 0;
    }
    printf("\n*** SOLUTION  k=%lld  x=%s  y=%s  z=%s  (d=%llu)\n",
           K, buf[0], buf[1], buf[2], (unsigned long long)d);
    fflush(stdout);
}

int main(int argc, char **argv) {
    if (argc < 8) {
        fprintf(stderr, "usage: %s k B Dlo Dhi Pmax seconds seed [p1,p2,...]\n"
                        "  d = x+y is built from distinct primes <= Pmax until Dlo <= d <= Dhi\n", argv[0]);
        return 1;
    }
    K = atoll(argv[1]);
    long double Bt = strtold(argv[2], 0);
    long double Dlo = strtold(argv[3], 0), Dhi = strtold(argv[4], 0);
    uint64_t Pmax = (uint64_t)strtold(argv[5], 0);
    double budget = atof(argv[6]); rng_s = strtoull(argv[7], 0, 10);
    const char *forced_str = (argc > 8) ? argv[8] : 0;   /* validation: use exactly this d */
    int forced = forced_str != 0;
    uint64_t Dlo_u = (uint64_t)Dlo, Dhi_u = (uint64_t)Dhi;

    int km9 = (int)(((K % 9) + 9) % 9);
    if (km9 != 3 && km9 != 6) { fprintf(stderr, "k must be 3 or 6 mod 9\n"); return 1; }
    uint64_t rc = (km9 == 3) ? 1 : 2, dmod3 = (2 * rc) % 3, zmod3 = rc;

    /* Delta <= 4B^2 must fit u128 and |x-y| <= 2B must fit u64 */
    if (Bt > 9.0e18L) {
        fprintf(stderr,
            "B = %.3Lg is past this build's ceiling (9e18): Delta ~ 4B^2 would exceed 128 bits\n"
            "and |x-y| ~ 2B would exceed 64 bits.  Going higher needs another arithmetic layer --\n"
            "and the measured hit rate says higher is STRICTLY WORSE anyway (prob. per draw ~ 1/B).\n", Bt);
        return 1;
    }
    build_sq();
    u256 B2_256 = mul_u128_u128((u128)Bt, (u128)Bt);

    /* ---- pool: every prime <= Pmax for which k is already a cubic residue ---- */
    uint64_t plo = 5, phi = Pmax;
    char *sieve = calloc(phi + 1, 1);
    for (uint64_t i = 2; (i * i) <= phi; i++) if (!sieve[i]) for (uint64_t j = i * i; j <= phi; j += i) sieve[j] = 1;
    uint64_t *pool = malloc(sizeof(uint64_t) * (phi + 16));
    uint64_t (*proot)[3] = malloc(sizeof(uint64_t) * 3 * (phi + 16));
    int *pnr = malloc(sizeof(int) * (phi + 16));
    int np = 0;
    for (uint64_t p = plo; p <= phi; p++) {
        if (sieve[p] || p == 3) continue;
        if (K % (long long)p == 0) continue;          /* keep it simple: skip p | k */
        uint64_t rr[3];
        int c = cuberoots_p(p, (uint64_t)(((K % (long long)p) + p) % p), rr);
        if (c <= 0) continue;                          /* k not a cubic residue mod p */
        pool[np] = p; pnr[np] = c;
        for (int i = 0; i < c; i++) proot[np][i] = rr[i];
        np++;
    }
    /* how much NEW ground can this configuration actually cover? */
    {
        double lnD = logl(Dlo), lnP = logl((long double)Pmax);
        double rr = lnD / (lnP * 0.6);                 /* typical #factors */
        double ways = 0, lg = 0;
        for (int i = 0; i < (int)(rr + 1.5); i++) lg += log10((double)(np - i) / (i + 1));
        ways = lg;                                     /* log10 of distinct d */
        double cpc = pow((double)Bt, 2.0/3.0) / pow(3.0 * Dlo, 2.0/3.0);
        fprintf(stderr,
          "k=%lld  B=%.3Lg  d in [%.3Lg, %.3Lg]  pool=%d good primes <= %llu\n"
          "  ~%.0f factors per d, ~1e%.1f distinct d constructible, ~%.3g candidates per class\n",
          K, Bt, Dlo, Dhi, np, (unsigned long long)Pmax, rr, ways, cpc);
    }
    if (forced) {                      /* validation mode: use exactly these primes as d */
        np = 0;
        char buf[256]; snprintf(buf, sizeof buf, "%s", forced_str);
        for (char *tok = strtok(buf, ","); tok; tok = strtok(0, ",")) {
            uint64_t p = strtoull(tok, 0, 10);
            uint64_t rr[3];
            int c = cuberoots_p(p, (uint64_t)(((K % (long long)p) + p) % p), rr);
            if (c <= 0) { fprintf(stderr, "k is not a cubic residue mod %llu\n", (unsigned long long)p); return 1; }
            pool[np] = p; pnr[np] = c;
            for (int i = 0; i < c; i++) proot[np][i] = rr[i];
            np++;
        }
        fprintf(stderr, "forced d from %d prime(s)\n", np);
    }
    if (np < 1) { fprintf(stderr, "pool is empty\n"); return 1; }

    enum { MAXR = 100000 };
    uint64_t *roots = malloc(sizeof(uint64_t) * MAXR), *tmpr = malloc(sizeof(uint64_t) * MAXR);
    uint64_t picks[32];
    unsigned long long draws = 0, cands = 0, classes = 0, hits = 0;
    struct timespec t0, tn; clock_gettime(CLOCK_MONOTONIC, &t0);
    signal(SIGTERM, on_stop);
    signal(SIGINT, on_stop);
    /* Only catch SIGHUP if it is not already being ignored: `nohup` sets it to
     * SIG_IGN precisely so a hangup cannot stop the job, and a child inherits
     * that.  Overriding it unconditionally would quietly break nohup. */
    if (signal(SIGHUP, SIG_IGN) != SIG_IGN) signal(SIGHUP, on_stop);

    for (;;) {
        if (stop_flag) break;          /* stopped on purpose: fall through and report */
        if ((draws & 0xff) == 0) {
            clock_gettime(CLOCK_MONOTONIC, &tn);
            double el = (tn.tv_sec - t0.tv_sec) + 1e-9 * (tn.tv_nsec - t0.tv_nsec);
            if (el > budget) break;
        }
        /* ---- build d from distinct pool primes until it lands in [Dlo,Dhi] ---- */
        uint64_t d = 1; int idx[32], ok = 1, r = 0;
        if (forced) {
            for (r = 0; r < np; r++) { idx[r] = r; picks[r] = pool[r]; d *= pool[r]; }
        } else {
            while (d < Dlo_u) {
                if (r >= 24) { ok = 0; break; }
                int t = (int)(rnd() % np), dup = 0;
                for (int j = 0; j < r; j++) if (idx[j] == t) dup = 1;
                if (dup) continue;
                if (d > Dhi_u / pool[t]) { ok = 0; break; }   /* would overshoot */
                idx[r] = t; picks[r] = pool[t]; d *= pool[t]; r++;
            }
            if (ok && (d < Dlo_u || d > Dhi_u)) ok = 0;
        }
        if (!ok) continue;
        draws++;
        if (d % 3 != dmod3) continue;                  /* mod-9 condition on x+y */

        /* ---- cube roots of k mod d, free from the known factorisation ---- */
        int nr = 1; roots[0] = 0; uint64_t mod = 1;
        for (int i = 0; i < r; i++) {
            uint64_t p = picks[i], iv = inv_mod(mod % p, p);
            int c = pnr[idx[i]], m2 = 0;
            for (int u = 0; u < nr; u++) for (int v = 0; v < c; v++) {
                if (m2 >= MAXR) { ok = 0; break; }
                uint64_t r0 = roots[u];
                tmpr[m2++] = r0 + mod * mulmod((proot[idx[i]][v] + p - r0 % p) % p, iv, p);
            }
            if (!ok) break;
            memcpy(roots, tmpr, sizeof(uint64_t) * m2); nr = m2; mod *= p;
        }
        if (!ok) continue;

        /* ---- w range:  4w^3 >= d^3-4k   and   4w^3 <= 12 d B^2 + d^3 - 4k ---- */
        u256 D3 = cube_u64(d);
        u256 lo256 = u256_add_small(D3, -4 * K);
        uint64_t wmin = cbrt_ceil4(lo256);
        u256 hi256 = u256_add(lo256, mul_u256_u64(B2_256, 12 * d));
        uint64_t wmax = cbrt_floor4(hi256);
        if (wmax < wmin) continue;
        if (wmax > 4000000000000000000ULL) continue;   /* keep 4w inside u64 */

        uint64_t h = 3 * d;
        i128 zlo = -(i128)wmax, zhi = -(i128)wmin;

        for (int u = 0; u < nr; u++) {
            uint64_t r0 = roots[u];
            uint64_t t3 = ((zmod3 + 3 - r0 % 3) % 3) * inv_mod(d % 3, 3) % 3;
            uint64_t R = r0 + d * t3;                   /* z = R mod h */
            int64_t zr = (int64_t)(zlo % (i128)h); if (zr < 0) zr += (int64_t)h;
            uint64_t off = ((uint64_t)R + h - (uint64_t)zr) % h;
            i128 z0 = zlo + (i128)off;
            if (z0 > zhi) continue;
            uint64_t count = (uint64_t)((zhi - z0) / (i128)h) + 1;
            classes++;

            int dok; u128 D0 = delta256(K, d, (uint64_t)(-z0), &dok);
            if (!dok) continue;

            /* Delta(i) = D0 + a1 i + a2 i^2 + a3 i^3 along z = z0 + i*h */
            i128 a1 = -12 * (i128)z0 * z0;
            i128 a2 = -12 * (i128)z0 * (i128)h;
            i128 a3 = -4 * (i128)h * (i128)h;
            i128 dd1 = a1 + a2 + a3, dd2 = 2 * a2 + 6 * a3, dd3 = 6 * a3;

            uint64_t Dm  = (uint64_t)(D0 % SQM);
            uint64_t D1m = (uint64_t)((((dd1 % (i128)SQM) + SQM) % SQM));
            uint64_t D2m = (uint64_t)((((dd2 % (i128)SQM) + SQM) % SQM));
            uint64_t D3m = (uint64_t)((((dd3 % (i128)SQM) + SQM) % SQM));

            for (uint64_t q = 0; q < count; q++) {
                if (maybe_square(Dm)) {
                    hits++;
                    i128 z = z0 + (i128)q * h;
                    int ok2; u128 Dv = delta256(K, d, (uint64_t)(-z), &ok2);
                    if (ok2) {
                        uint64_t s = isqrt128(Dv);
                        if ((u128)s * s == Dv) report(d, (uint64_t)(-z), Dv);
                    }
                }
                Dm += D1m; if (Dm >= SQM) Dm -= SQM;
                D1m += D2m; if (D1m >= SQM) D1m -= SQM;
                D2m += D3m; if (D2m >= SQM) D2m -= SQM;
            }
            cands += count;
        }
        if (forced) break;
    }
    clock_gettime(CLOCK_MONOTONIC, &tn);
    double el = (tn.tv_sec - t0.tv_sec) + 1e-9 * (tn.tv_nsec - t0.tv_nsec);
    printf("k=%lld B=%.3Lg d=[%.3Lg,%.3Lg] : %.1fs  d-draws=%llu  classes=%llu  candidates=%llu  (%.3g cand/s)  filter-survivors=%llu%s\n",
           K, Bt, Dlo, Dhi, el, draws, classes, cands, cands / el, hits,
           stop_flag ? "  STOPPED-EARLY" : "");
    fflush(stdout);
    return 0;
}
