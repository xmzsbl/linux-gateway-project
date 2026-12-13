/* Source: complete user submission named types.c.
 * Formatting compacted only; logic preserved. Not read from Ubuntu disk. */
#include <stdio.h>
struct TestCase { unsigned char data[8]; size_t received; int expected; };
struct StreamBuffer {
    unsigned char buffer[8]; size_t used;
    size_t frames_ok; size_t frames_dropped; size_t bytes_skipped;
};
struct StreamTestCase {
    const char *name;
    unsigned char data[16]; size_t length;
    size_t chunks[8]; size_t chunk_count;
    size_t expected_ok; size_t expected_dropped;
    size_t expected_skipped; size_t expected_pending;
};
int print_bytes(const unsigned char *data, size_t capacity, size_t received)
{
    if (received > capacity) {
        printf("error: received exceeds capacity\n"); return 1;
    }
    printf("capacity bytes: %zu\n", capacity);
    printf("received bytes: %zu\n", received);
    printf("bytes:");
    for (size_t i = 0; i < received; i++) {
        printf(" %02X", (unsigned int)data[i]);
    }
    printf("\n"); return 0;
}
int parse_frame(const unsigned char *data, size_t capacity, size_t received)
{
    if (received > capacity) {
        printf("error: received exceeds capacity\n"); return 1;
    }
    if (received < 3) {
        printf("error: incomplete frame\n"); return 2;
    }
    if (data[0] != 0xAA) {
        printf("error: invalid header\n"); return 3;
    }
    unsigned char device_id = data[1];
    unsigned char status = data[2];
    if (status != 0x00 && status != 0x01) {
        printf("error: invalid status\n"); return 4;
    }
    printf("device_id: %u\n", (unsigned int)device_id);
    printf("status: %u\n", (unsigned int)status);
    return print_bytes(data, capacity, received);
}
/* Caller supplies a valid StreamBuffer address. */
int append_byte(struct StreamBuffer *s, unsigned char byte)
{
    if (s->used >= sizeof(s->buffer)) {
        printf("error: buffer full\n"); return 1;
    }
    s->buffer[s->used] = byte;
    s->used++;
    printf("append byte=%02X, used=%zu\n", (unsigned int)byte, s->used);
    return 0;
}
int feed_bytes(struct StreamBuffer *s, const unsigned char *data, size_t length)
{
    for (size_t i = 0; i < length; i++) {
        if (s->used == 0 && data[i] != 0xAA) {
            printf("skip: %02X\n", (unsigned int)data[i]);
            s->bytes_skipped++;
            continue;
        }
        int result = append_byte(s, data[i]);
        if (result != 0) { return result; }
        if (s->used == 3) {
            result = parse_frame(s->buffer, sizeof(s->buffer), s->used);
            if (result == 4) {
                printf("drop: invalid status frame\n");
                s->frames_dropped++;
                if (s->buffer[2] == 0xAA) {
                    s->buffer[0] = s->buffer[2];
                    s->used = 1;
                    printf("resync: keep AA, used=%zu\n", s->used);
                } else { s->used = 0; }
                continue;
            }
            if (result != 0) { return result; }
            s->frames_ok++;
            s->used = 0;
        }
    }
    return 0;
}
/* Caller supplies a valid test case address. */
int run_stream_case(const struct StreamTestCase *test)
{
    struct StreamBuffer stream = {0};
    size_t offset = 0;
    printf("stream case: %s\n", test->name);
    if (test->length > sizeof(test->data) ||
        test->chunk_count > sizeof(test->chunks) / sizeof(test->chunks[0])) {
        printf("error: invalid test sizes\n"); return 1;
    }
    for (size_t i = 0; i < test->chunk_count; i++) {
        size_t n = test->chunks[i];
        if (offset > test->length || n > test->length - offset) {
            printf("error: chunk exceeds input\n"); return 1;
        }
        printf("batch[%zu]: offset=%zu, length=%zu\n", i, offset, n);
        int result = feed_bytes(&stream, &test->data[offset], n);
        if (result != 0) { return result; }
        offset += n;
        printf("after batch[%zu]: used=%zu\n", i, stream.used);
    }
    if (offset != test->length) {
        printf("error: input not fully supplied\n"); return 1;
    }
    printf("stats: ok=%zu, dropped=%zu, skipped=%zu, pending=%zu\n",
           stream.frames_ok, stream.frames_dropped, stream.bytes_skipped, stream.used);
    if (stream.frames_ok != test->expected_ok ||
        stream.frames_dropped != test->expected_dropped ||
        stream.bytes_skipped != test->expected_skipped ||
        stream.used != test->expected_pending) {
        printf("stream test: FAIL\n"); return 1;
    }
    printf("stream test: PASS\n"); return 0;
}
int test_append(void)
{
    struct StreamTestCase tests[] = {
        { .name = "valid_split", .data = {0xAA, 0x01, 0x00},
          .length = 3, .chunks = {2, 1}, .chunk_count = 2,
          .expected_ok = 1, .expected_dropped = 0, .expected_skipped = 0, .expected_pending = 0 },
        { .name = "invalid_status_then_valid", .data = {0xAA, 0x01, 0x02, 0xAA, 0x02, 0x00},
          .length = 6, .chunks = {2, 3, 1}, .chunk_count = 3,
          .expected_ok = 1, .expected_dropped = 1, .expected_skipped = 0, .expected_pending = 0 },
        { .name = "keep_header_after_missing_status", .data = {0xAA, 0x01, 0xAA, 0x02, 0x00},
          .length = 5, .chunks = {2, 2, 1}, .chunk_count = 3,
          .expected_ok = 1, .expected_dropped = 1, .expected_skipped = 0, .expected_pending = 0 }
    };
    size_t count = sizeof(tests) / sizeof(tests[0]);
    size_t failed = 0;
    for (size_t i = 0; i < count; i++) {
        int result = run_stream_case(&tests[i]);
        if (result != 0) {
            printf("case[%zu]: FAIL name=%s, result=%d\n", i, tests[i].name, result);
            failed++;
        } else {
            printf("case[%zu]: PASS name=%s\n", i, tests[i].name);
        }
    }
    printf("stream summary: total=%zu, failed=%zu\n", count, failed);
    if (failed != 0) { return 1; }
    return 0;
}
int main(void)
{
    struct TestCase tests[] = {
        { .data = {0xAA, 0x01, 0x00}, .received = 3, .expected = 0 },
        { .data = {0xAA, 0x01, 0x02}, .received = 3, .expected = 4 },
        { .data = {0xAA, 0x01}, .received = 2, .expected = 2 },
        { .data = {0xBB, 0x01, 0x00}, .received = 3, .expected = 3 },
        { .data = {0xAA, 0x01, 0x00}, .received = 9, .expected = 1 }
    };
    size_t count = sizeof(tests) / sizeof(tests[0]);
    size_t failed = 0;
    for (size_t i = 0; i < count; i++) {
        int actual = parse_frame(tests[i].data, sizeof(tests[i].data), tests[i].received);
        if (actual == tests[i].expected) { printf("test[%zu]: PASS\n", i); }
        else {
            printf("test[%zu]: FAIL expected=%d, actual=%d\n", i, tests[i].expected, actual);
            failed++;
        }
    }
    printf("summary: total=%zu, failed=%zu\n", count, failed);
    if (failed != 0) { return 1; }
    return test_append();
}
