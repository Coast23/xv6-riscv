#include "kernel/types.h"
#include "user/user.h"

#define WORK 2000000000

signed main(){
    volatile uint x = 1;
    int start = uptime();

    for(uint i = 0; i < WORK; ++i)
        x = x * 1664525U + 1013904223U;

    int end = uptime();
    printf("mlfqtest: start=%d end=%d elapsed=%d checksum=%d\n",
        start, end, end - start, (int)x);
    exit(0);
}
