#!/usr/bin/env bash
# Run from this script's directory. Stop on any failed check.
set -eu
cd -- "$(dirname -- "$0")"
if [ "${1:-}" = "--self-test-failure" ]; then
    false
    printf 'ERROR: failure was ignored\n'
fi
printf '\n[1/4] Rebuild existing Makefile targets\n'
make -B
# Existing Makefile predates the forwarding executables.
gcc -std=c11 -Wall -Wextra -g forward_once.c -o forward_once -lsqlite3
gcc -std=c11 -Wall -Wextra -g forward_retry.c -o forward_retry -lsqlite3
printf '\n[2/4] Parser regression tests\n'
make test
printf '\n[3/4] Pending limit (in-memory database)\n'
python3 test_pending_limit.py
printf '\n[4/4] Receiver faults (temporary database)\n'
python3 test_receiver_auto.py
printf '\nALL CHECKS PASSED\n'
