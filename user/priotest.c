#include "kernel/types.h"
#include "user/user.h"

#define RR_WORKERS 4
#define RR_ROUNDS 3
#define RR_WORK 150000000
#define SLEEP_WORK 100000000

static int fails;

static void check(const char *name, int ok){
    if(ok) printf("priotest: %s ... ok\n", name);
    else{
        printf("priotest: %s ... FAILED\n", name);
        fails++;
    }
}

static int write_int(int fd, int value){
    return write(fd, &value, sizeof(value)) == sizeof(value) ? 0 : -1;
}

static int read_int(int fd, int *value){
    return read(fd, value, sizeof(*value)) == sizeof(*value) ? 0 : -1;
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

static void test_self(void){
    check("default priority is 15", getprio(0) == 15);
    check("default priority by pid is 15", getprio(getpid()) == 15);
    printf("\n");

    check("setprio(0, 5) succeeds", setprio(0, 5) == 0);
    check("getprio(0) is 5", getprio(0) == 5);
    printf("\n");

    check("setprio rejects -1", setprio(0, -1) == -1);
    check("priority unchanged after -1", getprio(0) == 5);
    check("setprio rejects 32", setprio(0, 32) == -1);
    check("priority unchanged after 32", getprio(0) == 5);
    printf("\n");

    check("setprio(0, 10) succeeds", setprio(0, 10) == 0);
    check("getprio(0) is 10", getprio(0) == 10);
    printf("\n");

    check("setprio(getpid(), 7) succeeds", setprio(getpid(), 7) == 0);
    check("getprio(0) sees 7", getprio(0) == 7);
    printf("\n");

    check("priority 0 accepted", setprio(0, 0) == 0 && getprio(0) == 0);
    check("priority 31 accepted", setprio(0, 31) == 0 && getprio(0) == 31);
    check("restore default", setprio(0, 15) == 0 && getprio(0) == 15);
    printf("\n");
}

static void test_nonexistent(void){
    check("getprio nonexistent pid returns -1", getprio(1145) == -1);
    check("setprio nonexistent pid returns -1", setprio(1145, 10) == -1);
    check("getprio negative pid returns -1", getprio(-1) == -1);
    check("setprio negative pid returns -1", setprio(-1, 10) == -1);
    check("priority still default", getprio(0) == 15);
    printf("\n");
}

static void test_fork_default(void){
    int fds[2];
    int pid;
    int priority = -1;
    int status = -1;

    if(pipe(fds) < 0){
        check("fork default: pipe", 0);
        return;
    }
    if(setprio(0, 0) < 0){
        check("fork default: set parent priority", 0);
        close(fds[0]);
        close(fds[1]);
        return;
    }

    pid = fork();
    if(pid < 0){
        check("fork default: fork", 0);
        setprio(0, 15);
        close(fds[0]);
        close(fds[1]);
        return;
    }
    if(pid == 0){
        close(fds[0]);
        priority = getprio(0);
        write_int(fds[1], priority);
        close(fds[1]);
        exit(0);
    }

    close(fds[1]);
    read_int(fds[0], &priority);
    close(fds[0]);
    wait(&status);
    setprio(0, 15);

    check("fork child uses default 15", priority == 15);
    check("fork child exits cleanly", status == 0);
    printf("\n");
}

static void test_other(void){
    int gate[2];
    int report[2];
    int pid;
    int priority = -1;
    int status = -1;
    char token = 'x';

    if(pipe(gate) < 0 || pipe(report) < 0){
        check("other pid: pipe", 0);
        return;
    }

    pid = fork();
    if(pid < 0){
        check("other pid: fork", 0);
        close(gate[0]);
        close(gate[1]);
        close(report[0]);
        close(report[1]);
        return;
    }
    if(pid == 0){
        close(gate[1]);
        close(report[0]);
        if(read(gate[0], &token, 1) != 1) exit(1);
        close(gate[0]);
        priority = getprio(0);
        write_int(report[1], priority);
        close(report[1]);
        exit(0);
    }

    close(gate[0]);
    close(report[1]);

    check("setprio(other pid) succeeds", setprio(pid, 3) == 0);
    check("getprio(other pid) sees 3", getprio(pid) == 3);

    if(write(gate[1], &token, 1) != 1){
        check("other pid: release gate", 0);
    }
    close(gate[1]);

    read_int(report[0], &priority);
    close(report[0]);
    wait(&status);

    check("other process sees priority 3", priority == 3);
    check("other process exits cleanly", status == 0);
    printf("\n");
}

static void test_high_sleep(void){
    int gate[2];
    int report[2];
    int pid;
    int status = -1;
    int begin;
    int end;
    int child_start = -1;
    int child_end = -1;
    char token = 'x';

    if(pipe(gate) < 0 || pipe(report) < 0){
        check("high sleep: pipe", 0);
        return;
    }
    if(setprio(0, 0) < 0){
        check("high sleep: set parent priority", 0);
        return;
    }

    pid = fork();
    if(pid < 0){
        check("high sleep: fork", 0);
        setprio(0, 15);
        return;
    }
    if(pid == 0){
        volatile uint x = 1;

        close(gate[1]);
        close(report[0]);
        if(read(gate[0], &token, 1) != 1) exit(1);
        close(gate[0]);

        child_start = uptime();
        for(uint i = 0; i < SLEEP_WORK; ++i)
            x = x * 1664525U + 1013904223U;
        child_end = uptime();

        write_int(report[1], child_start);
        write_int(report[1], child_end);
        close(report[1]);
        exit(0);
    }

    close(gate[0]);
    close(report[1]);

    if(setprio(pid, 31) < 0) check("high sleep: set child priority", 0);

    begin = uptime();
    if(write(gate[1], &token, 1) != 1) check("high sleep: release gate", 0);
    close(gate[1]);

    pause(10);
    end = uptime();

    read_int(report[0], &child_start);
    read_int(report[0], &child_end);
    close(report[0]);
    wait(&status);
    setprio(0, 15);

    printf("priotest: high sleep begin=%d end=%d child=%d..%d\n",
        begin, end, child_start, child_end);
    check("high sleep: child ran while parent slept",
        child_start >= begin && child_end <= end);
    check("high sleep: child exits cleanly", status == 0);
    printf("\n");
}

static void rr_child(int index, int gate, int progress){
    char token;
    char marker = '0' + index;
    volatile uint x = 1;

    if(read(gate, &token, 1) != 1) exit(1);
    close(gate);

    for(int round = 0; round < RR_ROUNDS; round++){
        for(uint i = 0; i < RR_WORK; ++i)
            x = x * 1664525U + 1013904223U;
        if(write(progress, &marker, 1) != 1) exit(1);
    }

    close(progress);
    exit(0);
}

static void test_many_rr(void){
    int gate[2];
    int progress[2];
    int pids[RR_WORKERS];
    char seq[RR_WORKERS * RR_ROUNDS];
    char tokens[RR_WORKERS];
    int counts[RR_WORKERS];
    int status;
    int ok = 1;
    int distinct = 0;
    int first_distinct = 0;

    if(pipe(gate) < 0 || pipe(progress) < 0){
        check("many rr: pipe", 0);
        return;
    }

    for(int i = 0; i < RR_WORKERS; ++i){
        pids[i] = fork();
        if(pids[i] < 0){
            check("many rr: fork", 0);
            return;
        }
        if(pids[i] == 0){
            close(gate[1]);
            close(progress[0]);
            rr_child(i, gate[0], progress[1]);
            exit(1);
        }
    }

    close(gate[0]);
    close(progress[1]);

    for(int i = 0; i < RR_WORKERS; ++i){
        if(setprio(pids[i], 10) < 0) ok = 0;
    }

    for(int i = 0; i < RR_WORKERS; ++i) tokens[i] = 'x';
    if(write(gate[1], tokens, RR_WORKERS) != RR_WORKERS) ok = 0;
    close(gate[1]);

    for(int i = 0; i < (int)sizeof(seq); ++i) seq[i] = '?';
    if(readall(progress[0], seq, sizeof(seq)) < 0) ok = 0;
    close(progress[0]);

    for(int i = 0; i < RR_WORKERS; ++i){
        if(wait(&status) < 0 || status != 0) ok = 0;
    }

    for(int i = 0; i < RR_WORKERS; ++i) counts[i] = 0;
    for(int i = 0; i < (int)sizeof(seq); ++i){
        int index = seq[i] - '0';
        if(index >= 0 && index < RR_WORKERS) counts[index]++;
    }

    for(int i = 0; i < RR_WORKERS; ++i){
        if(counts[i] > 0) distinct++;
        if(counts[i] != RR_ROUNDS) ok = 0;
    }

    for(int i = 0; i < RR_WORKERS; ++i){
        int seen = 0;
        for(int j = 0; j < i; j++){
            if(seq[i] == seq[j]) seen = 1;
        }
        if(!seen) first_distinct++;
    }

    printf("priotest: rr markers=");
    for(int i = 0; i < (int)sizeof(seq); ++i) printf("%c", seq[i]);
    printf("\n");

    check("many rr: all children completed", ok);
    check("many rr: every child made progress", distinct == RR_WORKERS);
    check("many rr: equal priorities interleave", first_distinct >= 2);
    printf("\n");
}

signed main(){
    printf("priotest: start\n");

    test_self();
    test_nonexistent();
    test_fork_default();
    test_other();
    test_high_sleep();
    test_many_rr();

    if(fails == 0){
        printf("priotest: ALL TESTS PASSED\n");
        exit(0);
    }
    printf("priotest: %d TEST(S) FAILED\n", fails);
    exit(1);
}