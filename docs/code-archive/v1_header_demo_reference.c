/* 阶段实验：只寻找AA 55，不解析正文、不运行CRC或计时。 */
#include <stdio.h>
#include <stddef.h>

struct HeaderScanner {
    unsigned char buffer[2];
    size_t used;
};

/* 返回1代表刚找到完整帧头；返回0代表还在寻找。
 * 调用方在返回1后负责进入正文收集；本演示由调用方清零。
 */
static int feed_header_byte(struct HeaderScanner *s, unsigned char byte)
{
    if (s->used == 0) {
        if (byte == 0xAA) {
            s->buffer[0] = byte;
            s->used = 1;
        }
        return 0;
    }

    if (s->used == 1) {
        if (byte == 0x55) {
            s->buffer[1] = byte;
            s->used = 2;
            return 1;
        } else if (byte == 0xAA) {
            s->buffer[0] = byte;
            s->used = 1;
        } else {
            s->used = 0;
        }
    }
    return 0;
}

struct HeaderCase {
    const char *name;
    unsigned char data[8];
    size_t length;
    size_t expected_headers;
    size_t expected_pending;
};

int main(void)
{
    const struct HeaderCase tests[] = {
        {"noise_overlap", {0xBB,0xAA,0xAA,0x55}, 4,1,0},
        {"repeat_aa", {0xAA,0xAA,0xAA}, 3,0,1},
        {"reject_candidate", {0xAA,0x10}, 2,0,0},
        {"recover_after_noise", {0xAA,0x10,0xAA,0x55}, 4,1,0}
    };
    size_t failed = 0;
    size_t count = sizeof(tests) / sizeof(tests[0]);
    for (size_t c = 0; c < count; c++) {
        struct HeaderScanner stream = {0};
        size_t headers = 0;
        int content_ok = 1;
        printf("case: %s\n", tests[c].name);
        for (size_t i = 0; i < tests[c].length; i++) {
            int found = feed_header_byte(&stream, tests[c].data[i]);
            printf("byte=%02X used=%zu found=%d\n",
                   (unsigned int)tests[c].data[i], stream.used, found);
            if (found) {
                content_ok = content_ok && stream.used == 2
                             && stream.buffer[0] == 0xAA
                             && stream.buffer[1] == 0x55;
                headers++;
                /* 仅演示扫描多个帧头；完整解析器将在此转去收正文。 */
                stream.used = 0;
            }
        }
        int passed = content_ok && headers == tests[c].expected_headers
                     && stream.used == tests[c].expected_pending;
        if (stream.used == 1)
            passed = passed && stream.buffer[0] == 0xAA;
        printf("%s: %s headers=%zu pending=%zu\n",
               tests[c].name, passed ? "PASS" : "FAIL", headers, stream.used);
        if (!passed) failed++;
    }
    printf("summary: total=%zu, failed=%zu\n", count, failed);
    return failed != 0;
}
