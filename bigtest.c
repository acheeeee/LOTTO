/* bigtest.c -- validate the 128-bit arithmetic of the search at full scale.
 * For random large x,y,z we form K = x^3+y^3+z^3 and check that the
 * quantities the search relies on are reproduced exactly:
 *      d     = x+y
 *      z^3  == K   (mod d)                 <- the residue condition
 *      Delta = (4K - d^3 - 4z^3)/(3d) == (x-y)^2
 *      isqrt128(Delta) == |x-y|
 * This is the arithmetic the real run does at |x|,|y| ~ 1e15, which cannot
 * be reached with |k| <= 1000 inputs, so it is checked directly here. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
typedef __int128 i128; typedef unsigned __int128 u128;

static uint64_t isqrt128(u128 v){
    if(!v) return 0;
    uint64_t r=(uint64_t)sqrtl((long double)v);
    while(r>0 && (u128)r*r>v) r--;
    while((u128)(r+1)*(r+1)<=v) r++;
    return r;
}
static void pr(const char*t,i128 v){
    char b[64]; int n=0,neg=v<0; u128 a=neg?(u128)(-v):(u128)v;
    if(!a)b[n++]='0'; while(a){b[n++]='0'+(int)(a%10);a/=10;}
    printf("%s",t); if(neg)putchar('-'); while(n)putchar(b[--n]);
}
int main(void){
    srandom(12345);
    int bad=0;
    for(int trial=0; trial<200000; trial++){
        /* x,y,z = 2 mod 3, |x|,|y| ~ 1e15, x+y = d small, z ~ -1e10 */
        uint64_t d = (uint64_t)(random()%3000000)*3 + 1;          /* d = 1 mod 3 */
        i128 x = (i128)((uint64_t)random()*(uint64_t)random() % 1000000000000000ULL);
        x = x - (x % 3) + 2;                                       /* x = 2 mod 3 */
        i128 y = (i128)d - x;                                      /* y = 2 mod 3 since d = 1 mod 3 */
        i128 z = -(i128)((uint64_t)random()%100000000000ULL);
        z = z - (((z % 3) + 3) % 3) + 2;
        i128 K = x*x*x + y*y*y + z*z*z;

        /* residue condition z^3 = K (mod d) */
        i128 zr = ((z % (i128)d) + d) % d;
        i128 z3 = (zr*zr % (i128)d) * zr % (i128)d;
        i128 kr = ((K % (i128)d) + d) % d;
        if (z3 != kr) { printf("residue FAIL trial %d\n", trial); bad++; if(bad>3)break; continue; }

        /* Delta */
        i128 d3 = (i128)d*d*d;
        i128 num = 4*K - d3 - 4*z*z*z;
        if (num % (3*(i128)d) != 0) { printf("divisibility FAIL trial %d\n", trial); bad++; if(bad>3)break; continue; }
        i128 Delta = num / (3*(i128)d);
        i128 want = (x-y)*(x-y);
        if (Delta != want) { printf("delta FAIL trial %d\n", trial); bad++; if(bad>3)break; continue; }
        uint64_t s = isqrt128((u128)Delta);
        i128 absxy = (x-y) < 0 ? -(x-y) : (x-y);
        if ((i128)s != absxy) { printf("isqrt FAIL trial %d\n", trial); bad++; if(bad>3)break; continue; }
        /* reconstruct */
        if (((i128)d + (i128)s)/2 != (x>y?x:y)) { printf("reconstruct FAIL %d\n",trial); bad++; if(bad>3)break; }
    }
    /* show the magnitudes involved in the last trial */
    printf(bad? "FAILURES: %d\n" : "all 200000 random large trials passed (%d failures)\n", bad);
    /* explicit worst-case magnitude check */
    i128 zmax = -3000000000000LL;                 /* |z| ~ 3e12, the run's cap */
    pr("  4*z^3 magnitude used in run = ", -4*zmax*zmax*zmax); printf("\n");
    pr("  i128 max                    = ", (i128)(((u128)1<<127)-1)); printf("\n");
    return bad!=0;
}
