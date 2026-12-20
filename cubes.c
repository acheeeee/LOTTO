/* cubes.c -- search for integer solutions of x^3 + y^3 + z^3 = k
 *
 * Method: the "d = x+y" parametrisation.
 *   Let d = x + y.  Then  x^3+y^3 = d^3 - 3*d*xy, so
 *        d^3 - 3*d*m + z^3 = k,   m = xy
 *        m = (d^3 + z^3 - k) / (3d)
 *   x,y are the roots of  t^2 - d t + m = 0, so we need
 *        Delta = d^2 - 4m = (4k - d^3 - 4z^3) / (3d)
 *   to be a non-negative perfect square.  Integrality of m forces
 *        z^3 = k  (mod d).
 *
 * Mod-9 pruning (the key cheap win):
 *   cubes mod 9 are {0,1,8} for n = 0,1,2 mod 3.
 *   If k = 3 (mod 9) the ONLY way to write k as a sum of three cubes mod 9
 *   is 1+1+1, so x,y,z = 1 (mod 3).
 *   If k = 6 (mod 9) the only way is 8+8+8, so x,y,z = 2 (mod 3).
 *   Either way 3 does not divide d = x+y, the 3-part of the divisibility
 *   condition is automatic, and we only ever look at 1/3 of the d values
 *   and 1/3 of the z residues.  (k = 114 = 6 mod 9, k = -114 = 3 mod 9.)
 *
 * Inner loop: along z = z0 + i*(3d), Delta(i) is a cubic polynomial in i
 * with integer values, so it is advanced by 3 additions (forward
 * differences).  We only track it modulo M = 2^6*3^2*5*7*11*13 and use a
 * precomputed bitmap of squares mod M; ~0.8% of values survive and get an
 * exact 128-bit square test.
 *
 * usage: cubes k Dlo Dhi B [nproc id]
 *   covers all solutions with  Dlo <= x+y < Dhi  and  |x-y| <= 2B.
 *   (run with k and -k to get both signs of x+y)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <time.h>

typedef __int128 i128;
typedef unsigned __int128 u128;

static inline uint64_t mulmod(uint64_t a, uint64_t b, uint64_t m) {
    return (uint64_t)((u128)a * b % m);
}
static uint64_t powmod(uint64_t a, uint64_t e, uint64_t m) {
    uint64_t r = 1 % m; a %= m;
    while (e) { if (e & 1) r = mulmod(r, a, m); a = mulmod(a, a, m); e >>= 1; }
    return r;
}
static uint64_t inv_mod(uint64_t a, uint64_t m) {
    int64_t t = 0, nt = 1, r = (int64_t)m, nr = (int64_t)(a % m), q, tmp;
    while (nr) { q = r / nr; tmp = t - q * nt; t = nt; nt = tmp;
                 tmp = r - q * nr; r = nr; nr = tmp; }
    if (r > 1) return 0;
    if (t < 0) t += (int64_t)m;
    return (uint64_t)t;
}
static uint64_t ipow(uint64_t b, int e) { uint64_t r = 1; while (e-- > 0) r *= b; return r; }

/* ---------- cube roots mod p (p prime, p != 3, p does not divide a) ------- */
/* returns number of roots (0, 1 or 3), -1 on internal error */
static int cuberoots_p(uint64_t p, uint64_t a, uint64_t *out) {
    a %= p;
    if (a == 0) { out[0] = 0; return 1; }
    if (p == 2) { out[0] = 1; return 1; }
    if (p % 3 == 2) { out[0] = powmod(a, (2 * p - 1) / 3, p); return 1; }

    uint64_t q = (p - 1) / 3;
    if (powmod(a, q, p) != 1) return 0;          /* not a cubic residue */

    uint64_t n = 2;
    while (powmod(n, q, p) == 1) n++;            /* cubic non-residue */
    uint64_t omega = powmod(n, q, p);            /* primitive cube root of 1 */

    int s = 0; uint64_t t = p - 1;
    while (t % 3 == 0) { t /= 3; s++; }

    uint64_t x;
    if (s == 1) {
        x = powmod(a, inv_mod(3, t), p);
    } else {
        /* Adleman-Manders-Miller style: a = x0^3 * A^(-lam), A in the
           3-Sylow subgroup; solve a discrete log there (order 3^(s-1)). */
        uint64_t lam = (t % 3 == 1) ? 2 : 1;     /* 3 | 1 + t*lam */
        uint64_t w   = (1 + t * lam) / 3;
        uint64_t x0  = powmod(a, w, p);
        uint64_t A   = powmod(a, t, p);
        uint64_t b   = powmod(n, t, p);          /* order 3^s */
        uint64_t b3  = powmod(b, 3, p);          /* order 3^(s-1) */
        int m = s - 1;
        uint64_t c = powmod(b3, ipow(3, m - 1), p);  /* order 3 */
        uint64_t j = 0, pw = 1, gpow = 1;
        for (int i = 0; i < m; i++) {
            uint64_t h = mulmod(A, inv_mod(gpow, p), p);
            h = powmod(h, ipow(3, m - 1 - i), p);
            uint64_t ji = 0, cc = 1;
            while (ji < 3 && cc != h) { cc = mulmod(cc, c, p); ji++; }
            if (ji == 3) return -1;
            j += ji * pw;
            gpow = mulmod(gpow, powmod(b3, ji * pw, p), p);
            pw *= 3;
        }
        uint64_t ord = ipow(3, s);
        uint64_t ex  = (ord - (j * lam) % ord) % ord;
        x = mulmod(x0, powmod(b, ex, p), p);
    }
    if (powmod(x, 3, p) != a) return -1;
    out[0] = x;
    out[1] = mulmod(x, omega, p);
    out[2] = mulmod(x, mulmod(omega, omega, p), p);
    return 3;
}

/* cube roots of K mod p^e.  Assumes v_p(K) <= 1 for p | K (true for k
   squarefree away from 3, e.g. 114 = 2*3*19, 30 = 2*3*5, 33 = 3*11). */
static int cuberoots_pe(uint64_t p, int e, i128 K, uint64_t *out) {
    uint64_t kp = (uint64_t)(((K % (i128)p) + p) % p);
    if (kp == 0) {                 /* p | K, v_p(K) = 1 */
        if (e == 1) { out[0] = 0; return 1; }
        return 0;                  /* z^3 = K mod p^2 impossible */
    }
    uint64_t r[3];
    int cnt = cuberoots_p(p, kp, r);
    if (cnt <= 0) return cnt;
    for (int i = 0; i < cnt; i++) {
        uint64_t cur = r[i], mod = p;
        for (int j = 1; j < e; j++) {            /* Hensel lift */
            uint64_t nmod = mod * p;
            uint64_t aa = (uint64_t)(((K % (i128)nmod) + nmod) % nmod);
            uint64_t c3 = mulmod(mulmod(cur, cur, nmod), cur, nmod);
            uint64_t diff = (aa + nmod - c3) % nmod;
            uint64_t sd = (diff / mod) % p;
            uint64_t den = mulmod(3 % p, mulmod(cur % p, cur % p, p), p);
            cur = cur + mod * mulmod(sd, inv_mod(den, p), p);
            mod = nmod;
        }
        out[i] = cur;
    }
    return cnt;
}

/* ---------------------- squares-mod-M bitmap filter ---------------------- */
#define SQM 2882880ULL              /* 2^6 * 3^2 * 5 * 7 * 11 * 13 */
static uint64_t *sqbits;
static void build_sq(void) {
    sqbits = calloc(SQM / 64 + 1, 8);
    for (uint64_t s = 0; s < SQM; s++) {
        uint64_t r = (s * s) % SQM;
        sqbits[r >> 6] |= 1ULL << (r & 63);
    }
}
static inline int maybe_square(uint64_t r) { return (sqbits[r >> 6] >> (r & 63)) & 1; }

static uint64_t isqrt128(u128 v) {
    if (v == 0) return 0;
    uint64_t r = (uint64_t)sqrtl((long double)v);
    while (r > 0 && (u128)r * r > v) r--;
    while ((u128)(r + 1) * (r + 1) <= v) r++;
    return r;
}

/* --------------------------- small primes sieve -------------------------- */
static uint32_t *sp; static int nsp;
static void build_small_primes(uint64_t lim) {
    char *c = calloc(lim + 1, 1);
    sp = malloc(sizeof(uint32_t) * (lim / 2 + 16)); nsp = 0;
    for (uint64_t i = 2; i <= lim; i++) {
        if (!c[i]) { sp[nsp++] = (uint32_t)i; for (uint64_t j = i * i; j <= lim; j += i) c[j] = 1; }
    }
    free(c);
}

/* -------------------------------- search --------------------------------- */
static i128 KG;                      /* k */
static long long found = 0;

static inline i128 delta_of(uint64_t d, i128 z) {
    i128 d3 = (i128)d * d * d;
    return (4 * KG - d3 - 4 * z * z * z) / (3 * (i128)d);
}

static void report(uint64_t d, i128 z, i128 s) {
    i128 x = ((i128)d + s) / 2, y = ((i128)d - s) / 2;
    if (x * x * x + y * y * y + z * z * z != KG) return;
    char bx[64], by[64], bz[64];
    i128 v[3] = { x, y, z }; char *b[3] = { bx, by, bz };
    for (int t = 0; t < 3; t++) {
        i128 u = v[t]; int neg = u < 0; u128 a = neg ? (u128)(-u) : (u128)u;
        char tmp[64]; int n = 0;
        if (a == 0) tmp[n++] = '0';
        while (a) { tmp[n++] = '0' + (int)(a % 10); a /= 10; }
        int m = 0; if (neg) b[t][m++] = '-';
        while (n) b[t][m++] = tmp[--n];
        b[t][m] = 0;
    }
    printf("SOLUTION  x=%s  y=%s  z=%s   (d=x+y=%llu)\n", bx, by, bz, (unsigned long long)d);
    fflush(stdout);
    found++;
}

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "usage: %s k Dlo Dhi B [nproc id]\n", argv[0]); return 1; }
    long long kin = atoll(argv[1]);
    uint64_t Dlo = strtoull(argv[2], 0, 10), Dhi = strtoull(argv[3], 0, 10);
    long double Bld = strtold(argv[4], 0);
    int nproc = argc > 5 ? atoi(argv[5]) : 1, id = argc > 6 ? atoi(argv[6]) : 0;
    KG = (i128)kin;

    int km9 = (int)(((kin % 9) + 9) % 9);
    if (km9 != 3 && km9 != 6) {
        fprintf(stderr, "this build only handles k = 3 or 6 (mod 9); k=%lld is %d\n", kin, km9);
        return 1;
    }
    /* k=3 mod 9 -> x,y,z = 1 mod 3 ; k=6 mod 9 -> x,y,z = 2 mod 3 */
    uint64_t rc    = (km9 == 3) ? 1 : 2;       /* each of x,y,z mod 3 */
    uint64_t dmod3 = (2 * rc) % 3;             /* d = x+y mod 3 */
    uint64_t zmod3 = rc;

    i128 B2 = (i128)((u128)(unsigned long long)Bld * (unsigned long long)Bld);
    build_sq();
    if (Dlo < 1) Dlo = 1;
    uint64_t sqlim = (uint64_t)sqrtl((long double)Dhi) + 2;
    build_small_primes(sqlim);

    fprintf(stderr, "k=%lld  d in [%llu,%llu)  d=%llu mod 3  z=%llu mod 3  B=%.3Lg  proc %d/%d\n",
            kin, (unsigned long long)Dlo, (unsigned long long)Dhi,
            (unsigned long long)dmod3, (unsigned long long)zmod3, Bld, id, nproc);

    enum { SEG = 1 << 16, MAXF = 16, MAXR = 4096 };
    uint32_t *rem = malloc(4 * SEG);
    uint32_t (*fp)[MAXF] = malloc(4 * MAXF * SEG);
    uint8_t  (*fe)[MAXF] = malloc(MAXF * SEG);
    uint8_t  *nf = malloc(SEG);
    uint64_t roots[MAXR], tmpr[MAXR];
    double t0 = (double)clock() / CLOCKS_PER_SEC;
    unsigned long long cand = 0, totcand = 0;

    for (uint64_t lo = Dlo; lo < Dhi; lo += SEG) {
        uint64_t hi = lo + SEG; if (hi > Dhi) hi = Dhi;
        uint64_t n = hi - lo;
        for (uint64_t i = 0; i < n; i++) { rem[i] = (uint32_t)(lo + i); nf[i] = 0; }
        for (int pi = 0; pi < nsp; pi++) {
            uint64_t p = sp[pi]; if (p * p >= hi && p >= hi) break;
            uint64_t st = ((lo + p - 1) / p) * p; if (st < p) st = p;
            for (uint64_t j = st; j < hi; j += p) {
                uint64_t i = j - lo;
                if (rem[i] % p == 0) {
                    int e = 0; while (rem[i] % p == 0) { rem[i] /= p; e++; }
                    if (nf[i] < MAXF) { fp[i][nf[i]] = (uint32_t)p; fe[i][nf[i]] = (uint8_t)e; nf[i]++; }
                }
            }
        }
        for (uint64_t i = 0; i < n; i++)
            if (rem[i] > 1 && nf[i] < MAXF) { fp[i][nf[i]] = rem[i]; fe[i][nf[i]] = 1; nf[i]++; }

        for (uint64_t i = 0; i < n; i++) {
            uint64_t d = lo + i;
            if (d % 3 != dmod3) continue;
            if (nproc > 1 && (d / 3) % (uint64_t)nproc != (uint64_t)id) continue;

            /* ---- solve z^3 = k (mod d) ---- */
            int nr = 1; roots[0] = 0; uint64_t mod = 1; int bad = 0;
            for (int t = 0; t < nf[i]; t++) {
                uint64_t p = fp[i][t]; int e = fe[i][t];
                uint64_t rr[3];
                int c = cuberoots_pe(p, e, KG, rr);
                if (c <= 0) { bad = 1; break; }
                uint64_t pe = ipow(p, e);
                uint64_t iv = inv_mod(mod % pe, pe);
                int m2 = 0;
                for (int u = 0; u < nr; u++) for (int v = 0; v < c; v++) {
                    if (m2 >= MAXR) { bad = 1; break; }
                    uint64_t r0 = roots[u];
                    uint64_t tt = mulmod((rr[v] + pe - r0 % pe) % pe, iv, pe);
                    tmpr[m2++] = r0 + mod * tt;
                }
                if (bad) break;
                memcpy(roots, tmpr, sizeof(uint64_t) * m2);
                nr = m2; mod *= pe;
            }
            if (bad || nr == 0) continue;

            /* ---- z range ---- */
            i128 d3 = (i128)d * d * d;
            i128 T = 4 * KG - d3;                       /* need 4z^3 <= T   */
            i128 U = T - 12 * (i128)d * B2;             /* need 4z^3 >= U   */
            i128 zhi, zlo;
            { long double c = cbrtl((long double)T / 4.0L); zhi = (i128)c;
              while (4 * (zhi + 1) * (zhi + 1) * (zhi + 1) <= T) zhi++;
              while (4 * zhi * zhi * zhi > T) zhi--; }
            { long double c = cbrtl((long double)U / 4.0L); zlo = (i128)c;
              while (4 * (zlo - 1) * (zlo - 1) * (zlo - 1) >= U) zlo--;
              while (4 * zlo * zlo * zlo < U) zlo++; }
            if (zlo > zhi) continue;

            uint64_t h = 3 * d;
            /* z must also be = zmod3 (mod 3): CRT with roots mod d */
            for (int u = 0; u < nr; u++) {
                uint64_t r0 = roots[u];                 /* mod d */
                /* R = r0 + d*t, R = zmod3 mod 3 */
                uint64_t t3 = ((zmod3 + 3 - r0 % 3) % 3) * inv_mod(d % 3, 3) % 3;
                uint64_t R = r0 + d * t3;               /* mod h */

                int64_t zr = (int64_t)(zlo % (i128)h); if (zr < 0) zr += (int64_t)h;
                uint64_t off = ((uint64_t)R + h - (uint64_t)zr) % h;
                i128 z0 = zlo + (i128)off;
                if (z0 > zhi) continue;
                u128 count = (u128)((zhi - z0) / (i128)h) + 1;

                i128 D0 = delta_of(d, z0);
                if (count < 4) {
                    totcand += (unsigned long long)count;
                    for (u128 q = 0; q < count; q++) {
                        i128 z = z0 + (i128)q * h, Dv = delta_of(d, z);
                        if (Dv < 0) continue;
                        uint64_t s = isqrt128((u128)Dv);
                        if ((u128)s * s == (u128)Dv) report(d, z, (i128)s);
                    }
                    continue;
                }
                i128 D1v = delta_of(d, z0 + (i128)h);
                i128 D2v = delta_of(d, z0 + 2 * (i128)h);
                i128 dd1 = D1v - D0, dd2 = D2v - 2 * D1v + D0;
                i128 dd3 = -24 * (i128)h * (i128)h;

                uint64_t Dm  = (uint64_t)(((D0  % (i128)SQM) + SQM) % SQM);
                uint64_t D1m = (uint64_t)(((dd1 % (i128)SQM) + SQM) % SQM);
                uint64_t D2m = (uint64_t)(((dd2 % (i128)SQM) + SQM) % SQM);
                uint64_t D3m = (uint64_t)(((dd3 % (i128)SQM) + SQM) % SQM);

                for (u128 q = 0; q < count; q++) {
                    if (maybe_square(Dm)) {
                        cand++;
                        i128 z = z0 + (i128)q * h, Dv = delta_of(d, z);
                        if (Dv >= 0) {
                            uint64_t s = isqrt128((u128)Dv);
                            if ((u128)s * s == (u128)Dv) report(d, z, (i128)s);
                        }
                    }
                    Dm += D1m; if (Dm >= SQM) Dm -= SQM;
                    D1m += D2m; if (D1m >= SQM) D1m -= SQM;
                    D2m += D3m; if (D2m >= SQM) D2m -= SQM;
                }
                totcand += (unsigned long long)count;
            }
        }
        if (((lo / SEG) & 0x3f) == 0)
            fprintf(stderr, "\r  d~%llu  t=%.1fs  cand=%llu", (unsigned long long)hi,
                    (double)clock() / CLOCKS_PER_SEC - t0, cand);
    }
    fprintf(stderr, "\ndone: d in [%llu,%llu)  %.1fs  survivors=%llu  candidates=%llu  solutions=%lld\n",
            (unsigned long long)Dlo, (unsigned long long)Dhi,
            (double)clock() / CLOCKS_PER_SEC - t0, cand, totcand, found);
    return 0;
}
