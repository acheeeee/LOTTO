#!/bin/zsh
# compare d-search against brute force inside the box |x|,|y|,|z| <= N
N=$2
K=$1
./brute $K $N | sort -u > /tmp/bf.txt
{ ./cubes  $K 1 $((2*N+2)) $N 2>/dev/null | sed 's/.*x=\([-0-9]*\)  y=\([-0-9]*\)  z=\([-0-9]*\).*/\1 \2 \3/'
  ./cubes -$K 1 $((2*N+2)) $N 2>/dev/null | sed 's/.*x=\([-0-9]*\)  y=\([-0-9]*\)  z=\([-0-9]*\).*/\1 \2 \3/' | awk '{print -$1, -$2, -$3}'
} | awk -v n=$N '{a[1]=$1;a[2]=$2;a[3]=$3; for(i=1;i<3;i++)for(j=i+1;j<=3;j++)if(a[i]>a[j]){t=a[i];a[i]=a[j];a[j]=t}
     ok=1; for(i=1;i<=3;i++) if(a[i]<-n||a[i]>n) ok=0; if(ok) print a[1],a[2],a[3]}' | sort -u > /tmp/ds.txt
echo "k=$K  N=$N   brute=$(wc -l < /tmp/bf.txt)  dsearch=$(wc -l < /tmp/ds.txt)"
diff /tmp/bf.txt /tmp/ds.txt > /dev/null && echo "   MATCH" || { echo "   *** MISMATCH ***"; diff /tmp/bf.txt /tmp/ds.txt | head; }
