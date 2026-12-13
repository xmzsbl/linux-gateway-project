.RECIPEPREFIX := >

CC = gcc
CFLAGS = -Wall -Wextra -g

.PHONY: all test

all: stdin_gateway gateway_tests pty_gateway v1_stream_tests pty_v1_gateway pty_v1_storage_gateway

stdin_gateway: stdin_gateway.c gateway_parser.c gateway_parser.h
>$(CC) $(CFLAGS) stdin_gateway.c gateway_parser.c -o stdin_gateway

gateway_tests: gateway_tests.c gateway_parser.c gateway_parser.h
>$(CC) $(CFLAGS) gateway_tests.c gateway_parser.c -o gateway_tests

pty_gateway: pty_gateway.c gateway_parser.c gateway_parser.h
>$(CC) $(CFLAGS) pty_gateway.c gateway_parser.c -o pty_gateway

v1_stream_tests: v1_stream_tests.c v1_protocol.c v1_protocol.h
>$(CC) $(CFLAGS) -std=c11 v1_stream_tests.c v1_protocol.c -o v1_stream_tests

pty_v1_gateway: pty_v1_gateway.c v1_protocol.c v1_protocol.h
>$(CC) $(CFLAGS) -std=c11 pty_v1_gateway.c v1_protocol.c -o pty_v1_gateway

pty_v1_storage_gateway: pty_v1_storage_gateway.c v1_protocol.c v1_protocol.h measurement_store.c measurement_store.h
>$(CC) $(CFLAGS) -std=c11 pty_v1_storage_gateway.c v1_protocol.c measurement_store.c -o pty_v1_storage_gateway -lsqlite3

test: gateway_tests v1_stream_tests
>./gateway_tests
>./v1_stream_tests
