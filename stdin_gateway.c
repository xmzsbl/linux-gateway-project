/* 发布整理：为用户归档的 main 片段补齐头文件；main 内容保持不变。 */
#include <stdio.h>
#include <unistd.h>
#include <errno.h>
#include "gateway_parser.h"
int main(void)
{
    unsigned char buffer[4];
    struct StreamBuffer stream = {0};

    for (;;)
    {
        ssize_t n = read(STDIN_FILENO, buffer, sizeof(buffer));

        if (n > 0)
        {
            printf("read: %zd bytes\n", n);
            int result = feed_bytes(&stream, buffer, (size_t)n);
            if (result != 0)
            {
                return result;
            }
        }
        else if (n == 0)
        {
            printf("EOF: input ended\n");
            printf("stats: ok=%zu, dropped=%zu, skipped=%zu, pending=%zu\n",
                   stream.frames_ok,
                   stream.frames_dropped,
                   stream.bytes_skipped,
                   stream.used);
            if (stream.used != 0)
            {
                printf("error: incomplete frame at EOF\n");
                return 1;
            }
            return 0;
        }
        else
        {
            if (errno == EINTR)
            {
                continue;
            }
            perror("read");
            return 1;
        }
    }
}
