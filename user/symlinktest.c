#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "user/user.h"

static const char *cleanup_paths[] = {
    "target",
    "hard",
    "link",
    "mid",
    "alias",
    "keep",
    "cyclea",
    "cycleb",
    "reltarget",
    "symdir/rellink",
    "symdir/reltarget",
    "symdir",
};

static void cleanup(void){
    chdir("/");
    for(uint i = 0; i < sizeof(cleanup_paths) / sizeof(cleanup_paths[0]); ++i)
        unlink(cleanup_paths[i]);
}

static void fail(const char *msg){
    printf("symlinktest: %s\n", msg);
    cleanup();
    exit(1);
}

static void fail_path(const char *msg, const char *path){
    printf("symlinktest: %s %s\n", msg, path);
    cleanup();
    exit(1);
}

static void write_all(int fd, const char *text){
    int len = strlen(text);
    int off = 0;

    while(off < len){
        int n = write(fd, text + off, len - off);
        if(n <= 0) fail("write failed");
        off += n;
    }
}

static void write_file(const char *path, const char *text){
    int fd = open(path, O_CREATE | O_WRONLY | O_TRUNC);
    if(fd < 0) fail_path("cannot create", path);
    write_all(fd, text);
    close(fd);
}

static void expect_contents(const char *path, const char *expected){
    char buf[64];
    int len = strlen(expected);
    int fd = open(path, O_RDONLY);
    if(fd < 0) fail_path("cannot open", path);

    int n = read(fd, buf, sizeof(buf));
    if(n != len || memcmp(buf, expected, len) != 0)
        fail_path("wrong contents in", path);

    char extra;
    if(read(fd, &extra, 1) != 0)
        fail_path("unexpected trailing data in", path);
    close(fd);
}

static void expect_open_fails(const char *path){
    int fd = open(path, O_RDONLY);
    if(fd >= 0){
        close(fd);
        fail_path("open unexpectedly succeeded for", path);
    }
}

static void make_symlink(const char *target, const char *path){
    if(symlink(target, path) < 0)
        fail_path("cannot create symbolic link", path);
}

int main(void){
    cleanup();

    write_file("target", "original");
    make_symlink("target", "link");
    expect_contents("link", "original");

    make_symlink("target", "mid");
    make_symlink("mid", "alias");
    expect_contents("alias", "original");

    int fd = open("link", O_CREATE | O_RDWR);
    if(fd >= 0){
        close(fd);
        fail("O_CREATE unexpectedly accepted an existing symbolic link");
    }
    expect_contents("target", "original");

    make_symlink("cycleb", "cyclea");
    make_symlink("cyclea", "cycleb");
    expect_open_fails("cyclea");

    if(unlink("cyclea") < 0) fail("cannot unlink cyclea");
    expect_open_fails("cycleb");
    expect_contents("link", "original");
    if(unlink("alias") < 0) fail("cannot unlink alias");
    expect_contents("link", "original");
    unlink("cycleb");

    if(mkdir("symdir") < 0) fail("cannot create symdir");
    write_file("symdir/reltarget", "relative");
    if(chdir("symdir") < 0) fail("cannot enter symdir");
    make_symlink("reltarget", "rellink");
    expect_contents("rellink", "relative");
    if(chdir("/") < 0) fail("cannot return to root");
    expect_open_fails("symdir/rellink");

    make_symlink("target", "keep");
    fd = open("keep", O_WRONLY);
    if(fd < 0) fail("cannot open keep for writing");
    write_all(fd, "updated!");
    close(fd);
    expect_contents("target", "updated!");
    expect_contents("link", "updated!");

    if(link("target", "hard") < 0) fail("cannot create hard link");
    if(unlink("target") < 0) fail("cannot unlink original target");
    expect_open_fails("keep");
    expect_open_fails("link");
    expect_contents("hard", "updated!");

    cleanup();
    printf("symlinktest: OK\n");
    exit(0);
}
