#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "kernel/fs.h"
#include "user/user.h"

#define BIG_PATH "fullbig"
#define LINK_PATH "full_link"
#define FILL_BYTES (3 * BSIZE)

static uchar block[FILL_BYTES];
static const char *cleanup_paths[] = {
    LINK_PATH,
    BIG_PATH,
};

static void cleanup(void){
    for(uint i = 0; i < sizeof(cleanup_paths) / sizeof(cleanup_paths[0]); ++i)
        unlink(cleanup_paths[i]);
}

static void fail(const char *msg){
    printf("fsfull: %s\n", msg);
    cleanup();
    exit(1);
}

static int fill_disk(void){
    unlink(BIG_PATH);
    int fd = open(BIG_PATH, O_CREATE | O_RDWR | O_TRUNC);
    if(fd < 0) fail("cannot create big file");

    for(;;){
        int n = write(fd, block, FILL_BYTES);
        if(n == FILL_BYTES) continue;
        if(n != -1) fail("fill write returned an unexpected result");
        break;
    }

    struct stat st;
    if(fstat(fd, &st) < 0 || st.size % BSIZE != 0)
        fail("file size is wrong after disk filled");
    int blocks = st.size / BSIZE;
    if(blocks == 0) fail("disk filled before any complete block was written");

    if(write(fd, block, BSIZE) != -1)
        fail("write after disk filled did not fail");
    if(fstat(fd, &st) < 0 || st.size != (uint64)blocks * BSIZE)
        fail("failed write changed file size");

    close(fd);
    printf("fsfull: filled %d complete blocks\n", blocks);
    return blocks;
}

int main(void){
    cleanup();

    int first_blocks = fill_disk();

    if(symlink("fulltarget", LINK_PATH) == 0){
        unlink(LINK_PATH);
        fail("symlink creation succeeded on a full disk");
    }
    if(unlink(LINK_PATH) == 0)
        fail("failed symlink creation left a directory entry");

    if(unlink(BIG_PATH) < 0) fail("cannot remove first big file");
    int second_blocks = fill_disk();
    if(first_blocks != second_blocks){
        printf("fsfull: block counts differ: %d vs %d\n",
               first_blocks, second_blocks);
        cleanup();
        exit(1);
    }

    if(unlink(BIG_PATH) < 0) fail("cannot remove second big file");
    printf("fsfull: OK (%d blocks recovered)\n", first_blocks);
    exit(0);
}
