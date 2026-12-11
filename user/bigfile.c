#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "kernel/fs.h"
#include "user/user.h"

#define TEST_BLOCKS 779
#define TEST_PATH "bigfile.dat"

static uchar write_buf[BSIZE];
static uchar read_buf[BSIZE];

static void fill_block(int block, uchar *buf){
    for(int i = 0; i < BSIZE; ++i)
        buf[i] = (uchar)(block * 37 + i * 11);
}

static int write_block(int fd, int block){
    int off = 0;

    fill_block(block, write_buf);
    while(off < BSIZE){
        int n = write(fd, write_buf + off, BSIZE - off);
        if(n <= 0) return -1;
        off += n;
    }
    return 0;
}

static int read_block(int fd){
    int off = 0;

    while(off < BSIZE){
        int n = read(fd, read_buf + off, BSIZE - off);
        if(n <= 0) return -1;
        off += n;
    }
    return 0;
}

static int write_test_file(int round){
    int fd = open(TEST_PATH, O_CREATE | O_RDWR | O_TRUNC);
    if(fd < 0){
        printf("bigfile: round %d cannot create file\n", round);
        return -1;
    }

    for(int block = 0; block < TEST_BLOCKS; ++block){
        if(write_block(fd, block) < 0){
            printf("bigfile: round %d write failed at block %d\n", round, block);
            close(fd);
            return -1;
        }
    }

    struct stat st;
    if(fstat(fd, &st) < 0 || st.size != (uint64)TEST_BLOCKS * BSIZE){
        printf("bigfile: round %d wrong file size\n", round);
        close(fd);
        return -1;
    }
    close(fd);
    printf("bigfile: round %d wrote %d blocks\n", round, TEST_BLOCKS);
    return 0;
}

static int verify_test_file(int round){
    int fd = open(TEST_PATH, O_RDONLY);
    if(fd < 0){
        printf("bigfile: round %d cannot reopen file\n", round);
        return -1;
    }

    for(int block = 0; block < TEST_BLOCKS; ++block){
        if(read_block(fd) < 0){
            printf("bigfile: round %d read failed at block %d\n", round, block);
            close(fd);
            return -1;
        }
        fill_block(block, write_buf);
        if(memcmp(write_buf, read_buf, BSIZE) != 0){
            printf("bigfile: round %d data mismatch at block %d\n", round, block);
            close(fd);
            return -1;
        }
    }

    uchar extra;
    if(read(fd, &extra, 1) != 0){
        printf("bigfile: round %d found data past expected EOF\n", round);
        close(fd);
        return -1;
    }
    close(fd);
    printf("bigfile: round %d verified %d blocks\n", round, TEST_BLOCKS);
    return 0;
}

int main(void){
    for(int round = 1; round <= 2; ++round){
        unlink(TEST_PATH);
        if(write_test_file(round) < 0 || verify_test_file(round) < 0) goto fail;
        if(unlink(TEST_PATH) < 0){
            printf("bigfile: round %d cannot unlink file\n", round);
            goto fail;
        }
    }

    printf("bigfile: OK (%d blocks, two rounds)\n", TEST_BLOCKS);
    exit(0);

fail:
    unlink(TEST_PATH);
    printf("bigfile: FAILED\n");
    exit(1);
}
