/* 固定测试消息：核对匹配ACK，不修改网关本地记录状态。 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <arpa/inet.h>

int main(void)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1) {
        perror("socket");
        return 1;
    }
    int exit_status = 1;

    /* 为本实验的阻塞网络操作设置等待限制；不是完整业务总期限。 */
    struct timeval timeout = { .tv_sec = 5, .tv_usec = 0 };
    if (setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout)) == -1 ||
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == -1) {
        perror("setsockopt");
        goto cleanup;
    }

    struct sockaddr_in server = {0};
    server.sin_family = AF_INET;
    server.sin_port = htons(9000);
    if (inet_pton(AF_INET, "127.0.0.1", &server.sin_addr) != 1) {
        fprintf(stderr, "invalid server address\n");
        goto cleanup;
    }
    if (connect(fd, (struct sockaddr *)&server, sizeof(server)) == -1) {
        perror("connect");
        goto cleanup;
    }
    printf("connected: 127.0.0.1:9000\n");

    const char message[] = "DATA lab-001 1 3 -53 0\n";
    size_t sent = 0;
    size_t length = sizeof(message) - 1; /* 不发送C字符串末尾的零字节 */
    while (sent < length) {
        /* Linux MSG_NOSIGNAL：对方关闭时返回错误，不让SIGPIPE直接终止程序。 */
        ssize_t n = send(fd, message + sent, length - sent, MSG_NOSIGNAL);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("send");
            goto cleanup;
        }
        if (n == 0) {
            fprintf(stderr, "send: no progress\n");
            goto cleanup;
        }
        sent += (size_t)n;
    }
    printf("sent: DATA lab-001 1 3 -53 0\n");

    char reply[64];
    size_t used = 0;
    for (;;) {
        char byte;
        ssize_t n = recv(fd, &byte, 1, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            perror("recv");
            goto cleanup;
        }
        if (n == 0) {
            fprintf(stderr, "recv: connection closed before newline\n");
            goto cleanup;
        }
        if (byte == '\n') break;
        if (used >= sizeof(reply) - 1) {
            fprintf(stderr, "recv: reply too long\n");
            goto cleanup;
        }
        reply[used++] = byte;
    }
    reply[used] = '\0';
    /* 同时比较长度及字节，避免中间零字节掩盖额外内容。 */
    const char expected[] = "ACK lab-001";
    if (used != sizeof(expected) - 1 ||
        memcmp(reply, expected, sizeof(expected) - 1) != 0) {
        fprintf(stderr, "recv: unexpected reply\n");
        goto cleanup;
    }
    printf("reply: %s\n", reply);
    exit_status = 0;

cleanup:
    if (close(fd) == -1) {
        perror("close");
        exit_status = 1;
    }
    return exit_status;
}
