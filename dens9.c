/* how many representations does each k have, bucketed by k mod 9? */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char**argv){
    long long N=atoll(argv[1]);
    static long long cnt[2001]; memset(cnt,0,sizeof cnt);
    for(long long x=-N;x<=N;x++){ long long x3=x*x*x;
      for(long long y=x;y<=N;y++){ long long xy=x3+y*y*y;
        if(xy>1000+N*N*N||xy<-1000-N*N*N) continue;
        for(long long z=y;z<=N;z++){ long long k=xy+z*z*z;
          if(k>=-1000&&k<=1000) cnt[k+1000]++; } } }
    long long bymod[9]={0}, nk[9]={0};
    for(long long k=1;k<=1000;k++){ int m=k%9; bymod[m]+=cnt[k+1000]; nk[m]++; }
    printf("k mod 9 | #k in 1..1000 | total reps (height<=%lld) | reps per k\n",N);
    for(int m=0;m<9;m++){
      const char*tag = (m==4||m==5)?"  <- impossible (+-4 mod 9)":((m==3||m==6)?"  <- the hard class (114 is here)":"");
      printf("   %d    |     %4lld      |        %6lld            |  %7.2f%s\n",
             m,nk[m],bymod[m],nk[m]?(double)bymod[m]/nk[m]:0.0,tag);
    }
    return 0;
}
