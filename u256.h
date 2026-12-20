/* u256.h -- just enough 256-bit arithmetic to reach height 10^18+.
 *
 * At height H the search needs z^3 ~ 3*d*H^2.  For H = 10^18, d = 10^15 that
 * is ~3*10^51, far past the 1.7*10^38 ceiling of __int128.  These helpers
 * carry the three quantities that overflow -- d^3, 4z^3 and their sum -- and
 * then divide by 3d, after which the quotient Delta (<= 4H^2) fits in u128
 * again and the fast path takes over.
 */
#ifndef U256_H
#define U256_H
#include <stdint.h>
typedef unsigned __int128 u128;
typedef __int128 i128;

typedef struct { uint64_t v[4]; } u256;   /* little-endian limbs */

static inline u256 u256_from_u128(u128 a) {
    u256 r; r.v[0] = (uint64_t)a; r.v[1] = (uint64_t)(a >> 64); r.v[2] = 0; r.v[3] = 0;
    return r;
}
/* (a : u128) * (b : u64) -> u256 */
static inline u256 mul_u128_u64(u128 a, uint64_t b) {
    uint64_t a0 = (uint64_t)a, a1 = (uint64_t)(a >> 64);
    u128 p0 = (u128)a0 * b, p1 = (u128)a1 * b;
    u256 r;
    r.v[0] = (uint64_t)p0;
    u128 mid = (p0 >> 64) + (u128)(uint64_t)p1;
    r.v[1] = (uint64_t)mid;
    u128 hi = (p1 >> 64) + (mid >> 64);
    r.v[2] = (uint64_t)hi;
    r.v[3] = (uint64_t)(hi >> 64);
    return r;
}
static inline u256 u256_add(u256 a, u256 b) {
    u256 r; u128 c = 0;
    for (int i = 0; i < 4; i++) { c += (u128)a.v[i] + b.v[i]; r.v[i] = (uint64_t)c; c >>= 64; }
    return r;
}
static inline u256 u256_sub(u256 a, u256 b) {          /* assumes a >= b */
    u256 r; i128 brw = 0;
    for (int i = 0; i < 4; i++) {
        i128 t = (i128)a.v[i] - b.v[i] - brw;
        if (t < 0) { t += ((i128)1 << 64); brw = 1; } else brw = 0;
        r.v[i] = (uint64_t)t;
    }
    return r;
}
static inline int u256_lt(u256 a, u256 b) {
    for (int i = 3; i >= 0; i--) { if (a.v[i] != b.v[i]) return a.v[i] < b.v[i]; }
    return 0;
}
/* add a small signed value */
static inline u256 u256_add_small(u256 a, long long s) {
    u256 t = u256_from_u128((u128)(s < 0 ? -(long long)s : s));
    return s < 0 ? u256_sub(a, t) : u256_add(a, t);
}
/* a / b  with b : u64.  quotient must fit in u128 (true for Delta). */
static inline u128 div_u256_u64(u256 a, uint64_t b, uint64_t *rem, int *overflow) {
    u128 r = 0; uint64_t q[4];
    for (int i = 3; i >= 0; i--) {
        u128 cur = (r << 64) | a.v[i];
        q[i] = (uint64_t)(cur / b);
        r = cur % b;
    }
    *rem = (uint64_t)r;
    *overflow = (q[2] | q[3]) != 0;
    return ((u128)q[1] << 64) | q[0];
}
static inline u256 mul_u128_u128(u128 a, u128 b) {
    uint64_t a0 = (uint64_t)a, a1 = (uint64_t)(a >> 64);
    uint64_t b0 = (uint64_t)b, b1 = (uint64_t)(b >> 64);
    u128 p00 = (u128)a0 * b0, p01 = (u128)a0 * b1, p10 = (u128)a1 * b0, p11 = (u128)a1 * b1;
    u256 r; u128 c = p00;
    r.v[0] = (uint64_t)c;
    c = (c >> 64) + (u128)(uint64_t)p01 + (u128)(uint64_t)p10;
    r.v[1] = (uint64_t)c;
    c = (c >> 64) + (p01 >> 64) + (p10 >> 64) + (u128)(uint64_t)p11;
    r.v[2] = (uint64_t)c;
    r.v[3] = (uint64_t)((c >> 64) + (p11 >> 64));
    return r;
}
static inline u256 mul_u256_u64(u256 a, uint64_t b) {
    u256 r; u128 c = 0;
    for (int i = 0; i < 4; i++) { c += (u128)a.v[i] * b; r.v[i] = (uint64_t)c; c >>= 64; }
    return r;
}
/* cube of a non-negative 64-bit value -> u256 */
static inline u256 cube_u64(uint64_t w) { return mul_u128_u64((u128)w * w, w); }

#endif
