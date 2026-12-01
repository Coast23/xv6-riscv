#include "kernel/types.h"
#include "user/user.h"

#define HOG_WORK 2000000000
#define BURST_ROUNDS 10
#define BURST_WORK 100000000
#define BURST_SLEEP 2
#define IO_ROUNDS 3
#define IO_WORK 40000000
#define IO_SLEEP 8
#define STARVE_READY_TICKS 22
#define STARVE_CHUNK 100000000
#define STARVE_TAIL 200000000
#define STARVE_HOG_WORK 4000000000
#define STARVE_HOGS 10

static int write_int(int fd, int value){
    return write(fd, &value, sizeof(value)) == sizeof(value) ? 0 : -1;
}

static int read_int(int fd, int *value){
    return read(fd, value, sizeof(*value)) == sizeof(*value) ? 0 : -1;
}

static void spin(uint work){
    volatile uint x = 1;

    for(uint i = 0; i < work; ++i)
        x = x * 1664525U + 1013904223U;
}

static void hog(void){
    int start = uptime();

    spin(HOG_WORK);

    int end = uptime();
    printf("mlfqtest: hog start=%d end=%d elapsed=%d\n",
        start, end, end - start);
    exit(0);
}

static void burst(void){
    int start = uptime();

    for(int round = 0; round < BURST_ROUNDS; ++round){
        spin(BURST_WORK);
        pause(BURST_SLEEP);
    }

    int end = uptime();
    printf("mlfqtest: burst start=%d end=%d elapsed=%d\n",
        start, end, end - start);
    exit(0);
}

static void io(void){
    int start = uptime();

    for(int round = 0; round < IO_ROUNDS; ++round){
        pause(IO_SLEEP);
        spin(IO_WORK);
    }

    int end = uptime();
    printf("mlfqtest: io start=%d end=%d elapsed=%d\n",
        start, end, end - start);
    exit(0);
}

static void starve(void){
    int ready[2];
    int report[2];
    int pids[STARVE_HOGS];
    int pid;
    int status;
    int begin;
    int token;
    int vstart = -1;
    int vend = -1;

    if(pipe(ready) < 0 || pipe(report) < 0){
        printf("mlfqtest: pipe failed\n");
        exit(1);
    }
    for(int i = 0; i < STARVE_HOGS; ++i) pids[i] = 0;

    begin = uptime();

    pid = fork();
    if(pid < 0){
        printf("mlfqtest: fork failed\n");
        exit(1);
    }
    if(pid == 0){
        close(ready[0]);
        close(report[0]);

        vstart = uptime();
        while(uptime() - vstart < STARVE_READY_TICKS)
            spin(STARVE_CHUNK);

        // 已在 Q3，通知父进程放 hog。
        write_int(ready[1], 1);
        close(ready[1]);

        spin(STARVE_TAIL);
        vend = uptime();
        write_int(report[1], vstart);
        write_int(report[1], vend);
        close(report[1]);
        exit(0);
    }

    close(ready[1]);
    close(report[1]);

    read_int(ready[0], &token);
    close(ready[0]);

    for(int i = 0; i < STARVE_HOGS; ++i){
        pids[i] = fork();
        if(pids[i] < 0){
            printf("mlfqtest: hog fork failed\n");
            break;
        }
        if(pids[i] == 0){
            spin(STARVE_HOG_WORK);
            exit(0);
        }
    }

    read_int(report[0], &vstart);
    read_int(report[0], &vend);
    close(report[0]);

    for(int i = 0; i < STARVE_HOGS; ++i){
        if(pids[i] > 0) kill(pids[i]);
    }
    for(int i = 0; i < STARVE_HOGS; ++i){
        if(pids[i] > 0) wait(&status);
    }
    wait(&status);

    printf("mlfqtest: starve begin=%d victim=%d..%d elapsed=%d\n",
        begin, vstart, vend, vend - begin);
    exit(0);
}

signed main(int argc, char *argv[]){
    if(argc == 1 || (argc == 2 && strcmp(argv[1], "hog") == 0)){
        hog();
    }
    if(argc == 2 && strcmp(argv[1], "burst") == 0){
        burst();
    }
    if(argc == 2 && strcmp(argv[1], "io") == 0){
        io();
    }
    if(argc == 2 && strcmp(argv[1], "starve") == 0){
        starve();
    }
    printf("usage: mlfqtest [hog|burst|io|starve]\n");
    exit(1);
}
