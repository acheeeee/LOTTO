#include <stdio.h>
#include "u256.h"
int main(void){
  /* Delta = (4k - d^3 - 4z^3)/(3d) for a case that overflows i128 */
  unsigned long long d=1000003ULL, w=144224957030809ULL; long long k=114;
  u256 A=mul_u128_u64((u128)w*w,4*w), D3=cube_u64(d);
  u256 t=u256_add_small(A,4*k); u256 N=u256_sub(t,D3);
  uint64_t rem; int ov; u128 q=div_u256_u64(N,3*d,&rem,&ov);
  printf("N limbs = %llu %llu %llu %llu\n",(unsigned long long)N.v[0],(unsigned long long)N.v[1],(unsigned long long)N.v[2],(unsigned long long)N.v[3]);
  printf("q_hi=%llu q_lo=%llu rem=%llu ov=%d\n",(unsigned long long)(q>>64),(unsigned long long)q,(unsigned long long)rem,ov);
  return 0;
}
