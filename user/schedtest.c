#include "kernel/types.h"
#include "user/user.h"

#define WORK 500000000

struct result {
    int pid;
    int priority;
    uint start;
    uint end;
    uint checksum;
};

static void fail(char *message){
    printf("schedtest: %s\n", message);
    exit(1);
}

static int readall(int fd, void *buffer, int size){
    int done = 0;
    char *p = buffer;

    while(done < size){
        int n = read(fd, p + done, size - done);
        if(n <= 0) return -1;
        done += n;
    }
    return 0;
}

static void worker(int gate, int report){
    char token;
    struct result r;
    volatile uint x = 1;

    if(read(gate, &token, 1) != 1) exit(1);
    close(gate);

    r.pid = getpid();
    r.priority = getprio(0);
    r.start = uptime();

    for(uint i = 0; i < WORK; i++)
        x = x * 1664525U + 1013904223U;

    r.end = uptime();
    r.checksum = x;

    if(write(report, &r, sizeof(r)) != sizeof(r)) exit(1);
    close(report);
    exit(0);
}

signed main(int argc, char *argv[]){
    int priorities[2] = {5, 25};
    int pids[2];
    int gate[2];
    int report[2];
    struct result results[2];
    uint released;
    int status;

    if(argc != 1 && argc != 3)
        fail("usage: schedtest [priority1 priority2]");

    if(argc == 3){
        priorities[0] = atoi(argv[1]);
        priorities[1] = atoi(argv[2]);
    }

    for(int i = 0; i < 2; i++){
        if(priorities[i] < 0 || priorities[i] > 31)
            fail("priorities must be 0..31");
    }

    // 父进程优先完成创建、设置优先级和放行。
    if(setprio(0, 0) < 0)
        fail("set parent priority failed");

    if(pipe(gate) < 0 || pipe(report) < 0)
        fail("pipe failed");

    for(int i = 0; i < 2; i++){
        pids[i] = fork();
        if(pids[i] < 0)
            fail("fork failed");
        if(pids[i] == 0){
            close(gate[1]);
            close(report[0]);
            worker(gate[0], report[1]);
            exit(1);
        }
    }

    close(gate[0]);
    close(report[1]);

    for(int i = 0; i < 2; i++){
        if(setprio(pids[i], priorities[i]) < 0)
            fail("set child priority failed");
    }

    released = uptime();

    if(write(gate[1], "AB", 2) != 2)
        fail("release failed");
    close(gate[1]);

    for(int i = 0; i < 2; i++){
        if(readall(report[0], &results[i], sizeof(results[i])) < 0)
            fail("read result failed");
    }
    close(report[0]);

    for(int i = 0; i < 2; i++){
        if(wait(&status) < 0 || status != 0)
            fail("child failed");
    }

    printf("child1 pid=%d priority=%d\n", pids[0], priorities[0]);
    printf("child2 pid=%d priority=%d\n", pids[1], priorities[1]);

    for(int i = 0; i < 2; i++){
        struct result *r = &results[i];

        printf("report=%d pid=%d priority=%d\n", i + 1, r->pid, r->priority);
        printf("       start_after_release=%d work_elapsed=%d finish_after_release=%d checksum=%d\n",
            (int)(r->start - released),
            (int)(r->end - r->start),
            (int)(r->end - released),
            (int)r->checksum);
    }

    printf("TEST COMPLETED\n");
    exit(0);
}
