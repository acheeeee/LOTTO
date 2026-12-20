/* brute.c -- reference brute force: all x<=y<=z in [-N,N] with x^3+y^3+z^3=k
   usage: brute k N      (prints one canonical sorted triple per line) */
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    long long k = atoll(argv[1]), N = atoll(argv[2]);
    for (long long x = -N; x <= N; x++) {
        long long x3 = x * x * x;
        for (long long y = x; y <= N; y++) {
            long long xy = x3 + y * y * y;
            for (long long z = y; z <= N; z++)
                if (xy + z * z * z == k) printf("%lld %lld %lld\n", x, y, z);
        }
    }
    return 0;
}
