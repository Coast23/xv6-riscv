#include "kernel/types.h"
#include "user/user.h"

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
}

signed main(){
    printf("priotest: start\n");

    test_self();
    test_nonexistent();
    test_fork_default();
    test_other();

    if(fails == 0){
        printf("priotest: ALL TESTS PASSED\n");
        exit(0);
    }
    printf("priotest: %d TEST(S) FAILED\n", fails);
    exit(1);
}
