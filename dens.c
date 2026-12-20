#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#define SQM 2882880ULL
int main(void){
    uint64_t *b=calloc(SQM/64+1,8);
    for(uint64_t s=0;s<SQM;s++){uint64_t r=(s*s)%SQM; b[r>>6]|=1ULL<<(r&63);}
    uint64_t c=0; for(uint64_t r=0;r<SQM;r++) if((b[r>>6]>>(r&63))&1) c++;
    printf("squares mod %llu : %llu  (density %.6f, i.e. 1 in %.1f)\n",
        (unsigned long long)SQM,(unsigned long long)c,(double)c/SQM,(double)SQM/c);
    return 0;
}
