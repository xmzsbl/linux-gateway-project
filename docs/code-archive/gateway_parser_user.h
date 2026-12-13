#ifndef GATEWAY_PARSER_H
#define GATEWAY_PARSER_H

#include <stddef.h>

struct StreamBuffer
{
    unsigned char buffer[8];
    size_t used;

    size_t frames_ok;
    size_t frames_dropped;
    size_t bytes_skipped;
};

int parse_frame(const unsigned char *data,
                size_t capacity,
                size_t received);

int feed_bytes(struct StreamBuffer *s,
               const unsigned char *data,
               size_t length);

#endif
