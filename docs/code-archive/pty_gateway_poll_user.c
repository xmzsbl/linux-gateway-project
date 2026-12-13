#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include "gateway_parser.h"
#include <termios.h>
#include <poll.h>

/* 配置本次实验专用的PTY从端 */
static int configure_raw(int fd)
{
    struct termios settings;
    if (tcgetattr(fd, &settings) == -1)
    {
        perror("tcgetattr");
        return 1;
    }
    cfmakeraw(&settings);
    settings.c_cc[VMIN] = 1;
    settings.c_cc[VTIME] = 0;
    if (tcsetattr(fd, TCSANOW, &settings) == -1)
    {
        perror("tcsetattr");
        return 1;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc != 2)
    {
        fprintf(stderr, "Usage: %s DEVICE\n", argv[0]);
        return 1;
    }
    /* 原回交注释为“本轮raw模式仍由Python模拟器设置”，已过期；实际由下方configure_raw配置。 */
    int fd = open(argv[1], O_RDONLY | O_NOCTTY);
    if (fd == -1)
    {
        perror("open");
        return 1;
    }
    if (configure_raw(fd) != 0)
    {
        close(fd);
        return 1;
    }
    printf("opened raw: %s\n", argv[1]);
    unsigned char buffer[4];
    struct StreamBuffer stream = {0};
    int exit_status = 0;
    for (;;)
    {
        struct pollfd watched = {
            .fd = fd,
            .events = POLLIN,
            .revents = 0
        };
        int ready = poll(&watched, 1, 1000);
        if (ready == -1)
        {
            if (errno == EINTR) continue;
            perror("poll");
            exit_status = 1;
            break;
        }
        if (ready == 0)
        {
            printf("wait timeout: pending=%zu\n", stream.used);
            continue;
        }
        if (watched.revents & POLLNVAL)
        {
            fprintf(stderr, "error: invalid device descriptor\n");
            exit_status = 1;
            break;
        }
        /* 可读与挂断同时出现时，先尝试读取。 */
        if (!(watched.revents & POLLIN))
        {
            if (watched.revents & (POLLHUP | POLLERR))
            {
                fprintf(stderr, "device hangup/error\n");
                exit_status = 1;
                break;
            }
            continue;
        }
        ssize_t n = read(fd, buffer, sizeof(buffer));
        if (n > 0)
        {
            printf("read: %zd bytes\n", n);
            int result = feed_bytes(&stream, buffer, (size_t)n);
            if (result != 0)
            {
                exit_status = 1;
                break;
            }
        }
        else if (n == 0)
        {
            printf("EOF: input ended\n");
            if (stream.used != 0)
            {
                printf("error: incomplete frame at EOF\n");
                exit_status = 1;
            }
            break;
        }
        else
        {
            if (errno == EINTR) continue;
            perror("read");
            exit_status = 1;
            break;
        }
    }
    printf("stats: ok=%zu, dropped=%zu, skipped=%zu, pending=%zu\n",
           stream.frames_ok, stream.frames_dropped,
           stream.bytes_skipped, stream.used);
    if (close(fd) == -1)
    {
        perror("close");
        exit_status = 1;
    }
    return exit_status;
}
