/* 存储集成教学参考：Linux编译与PTY运行待用户验收。 */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <termios.h>
#include <poll.h>
#include <time.h>
#include <stdint.h>
#include "v1_protocol.h"
#include "measurement_store.h"
#define FRAME_TIMEOUT_MS 3000
static int configure_raw(int fd)
{
    struct termios settings;
    if (tcgetattr(fd, &settings) == -1) {
        perror("tcgetattr");
        return 1;
    }
    cfmakeraw(&settings);
    settings.c_cc[VMIN] = 1;
    settings.c_cc[VTIME] = 0;
    if (tcsetattr(fd, TCSANOW, &settings) == -1) {
        perror("tcsetattr");
        return 1;
    }
    return 0;
}
/* 返回单调时钟的毫秒读数；它不是日历时间。 */
static int monotonic_ms(int64_t *value)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) == -1) {
        perror("clock_gettime");
        return 1;
    }
    *value = (int64_t)now.tv_sec * 1000 + now.tv_nsec / 1000000;
    return 0;
}
/* 超时只丢弃未完成候选帧，不清空累计统计，也不退出程序。 */
static void expire_frame(struct V1Stream *stream, int64_t now,
                         int64_t *deadline, size_t *timeouts)
{
    if (stream->used != 0 && now >= *deadline) {
        printf("frame timeout: discard pending=%zu\n", stream->used);
        stream->used = 0;
        *deadline = 0;
        (*timeouts)++;
    }
}
int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s DEVICE DATABASE\n", argv[0]);
        return 1;
    }
    int fd = open(argv[1], O_RDONLY | O_NOCTTY);
    if (fd == -1) {
        perror("open");
        return 1;
    }
    if (configure_raw(fd) != 0) {
        close(fd);
        return 1;
    }
    /* 使用已有实验库，不自动创建空库。 */
    sqlite3 *db = NULL;
    int db_rc = sqlite3_open_v2(argv[2], &db, SQLITE_OPEN_READWRITE, NULL);
    if (db_rc != SQLITE_OK) {
        fprintf(stderr, "database open: %s\n",
                db != NULL ? sqlite3_errmsg(db) : sqlite3_errstr(db_rc));
        if (db != NULL) sqlite3_close(db);
        close(fd);
        return 1;
    }
    printf("opened raw: %s\n", argv[1]);
    printf("database: %s\n", argv[2]);
    size_t saved = 0;
    unsigned char buffer[4];
    struct V1Stream stream = {0};
    size_t frame_timeouts = 0;
    int64_t deadline = 0;
    int exit_status = 0;
    for (;;) {
        int64_t now;
        if (monotonic_ms(&now) != 0) {
            exit_status = 1;
            break;
        }
        expire_frame(&stream, now, &deadline, &frame_timeouts);
        /* 有半帧时，不能睡过它的剩余期限；空闲时最多等一秒。 */
        int wait_ms = 1000;
        if (stream.used != 0 && deadline - now < wait_ms)
            wait_ms = (int)(deadline - now);
        struct pollfd watched = { .fd = fd, .events = POLLIN, .revents = 0 };
        int ready = poll(&watched, 1, wait_ms);
        if (ready == -1) {
            if (errno == EINTR) continue;
            perror("poll");
            exit_status = 1;
            break;
        }
        if (ready == 0) {
            /* 回循环顶部重新读时钟，不能只凭poll返回0判定帧超时。 */
            continue;
        }
        if (watched.revents & POLLNVAL) {
            fprintf(stderr, "error: invalid device descriptor\n");
            exit_status = 1;
            break;
        }
        if (!(watched.revents & POLLIN)) {
            if (watched.revents & (POLLHUP | POLLERR)) {
                fprintf(stderr, "device hangup/error\n");
                exit_status = 1;
                break;
            }
            continue;
        }
        ssize_t n = read(fd, buffer, sizeof(buffer));
        if (n > 0) {
            printf("read: %zd bytes\n", n);
            /* 逐字节调用现有接口，才能观察批次内的新候选帧起点。 */
            for (size_t i = 0; i < (size_t)n; i++) {
                if (monotonic_ms(&now) != 0) {
                    exit_status = 1;
                    break;
                }
                /* 即使poll因数据就绪而返回，也先检查旧半帧是否到期。 */
                expire_frame(&stream, now, &deadline, &frame_timeouts);
                /* 记住喂入前的成功帧数，喂入后看是否刚完成一帧。 */
                size_t before = stream.frames_ok;
                int result = feed_v1(&stream, &buffer[i], 1);
                if (result != 0) {
                    exit_status = 1;
                    break;
                }
                /* 每次只喂一个字节，最多完成一帧，因此last此刻不会漏中间帧。 */
                if (stream.frames_ok != before) {
                    if (save_measurement(db, &stream.last) != 0) {
                        fprintf(stderr, "storage failed: accepted frame NOT confirmed saved\n");
                        exit_status = 1;
                        break;
                    }
                    saved++;
                    printf("stored: id=%lld seq=%u\n",
                           (long long)sqlite3_last_insert_rowid(db),
                           (unsigned int)stream.last.sequence);
                }
                /* 针对当前V1解析器：逐字节处理后used=1，
                 * 表示开始候选帧或重复AA替换为新的候选起点。 */
                if (stream.used == 1) {
                    deadline = now + FRAME_TIMEOUT_MS;
                    printf("frame timer: started\n");
                } else if (stream.used == 0) {
                    deadline = 0;
                }
                /* used在2至11之间时不修改deadline，防止同一帧无限续期。 */
            }
            if (exit_status != 0) break;
        } else if (n == 0) {
            printf("EOF: input ended\n");
            if (stream.used != 0) {
                fprintf(stderr, "error: incomplete frame at EOF\n");
                exit_status = 1;
            }
            break;
        } else {
            if (errno == EINTR) continue;
            perror("read");
            exit_status = 1;
            break;
        }
    }
    printf("stats: ok=%zu, dropped=%zu, pending=%zu, timeouts=%zu\n",
           stream.frames_ok, stream.frames_dropped,
           stream.used, frame_timeouts);
    printf("storage stats: saved=%zu\n", saved);
    db_rc = sqlite3_close(db);
    if (db_rc != SQLITE_OK) {
        fprintf(stderr, "database close: %s\n", sqlite3_errstr(db_rc));
        exit_status = 1;
    }
    if (close(fd) == -1) {
        perror("close");
        exit_status = 1;
    }
    return exit_status;
}
