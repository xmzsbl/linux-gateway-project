/* 教学参考：在用户V17基础上加入半帧总期限；尚待Ubuntu编译与实测。 */
#define _DEFAULT_SOURCE
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <termios.h>
#include <poll.h>
#include <time.h>
#include <stdint.h>
#include "gateway_parser.h"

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
static void expire_frame(struct StreamBuffer *stream, int64_t now,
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
    if (argc != 2) {
        fprintf(stderr, "Usage: %s DEVICE\n", argv[0]);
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
    printf("opened raw: %s\n", argv[1]);
    unsigned char buffer[4];
    struct StreamBuffer stream = {0};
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
                int result = feed_bytes(&stream, &buffer[i], 1);
                if (result != 0) {
                    exit_status = 1;
                    break;
                }
                /* 针对当前三字节解析器：逐字节处理后used=1，
                 * 表示新接收帧头或重同步保留了新的AA候选帧头。 */
                if (stream.used == 1) {
                    deadline = now + FRAME_TIMEOUT_MS;
                    printf("frame timer: started\n");
                } else if (stream.used == 0) {
                    deadline = 0;
                }
                /* used=2时不修改deadline，防止同一帧无限续期。 */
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
    printf("stats: ok=%zu, dropped=%zu, skipped=%zu, pending=%zu, timeouts=%zu\n",
           stream.frames_ok, stream.frames_dropped, stream.bytes_skipped,
           stream.used, frame_timeouts);
    if (close(fd) == -1) {
        perror("close");
        exit_status = 1;
    }
    return exit_status;
}
