#!/bin/sh
# the inside tests, on the computer, with every overflow and stray index caught
cd "$(dirname "$0")/.." && mkdir -p /tmp/lj && cp src/* platform/common.c platform/fm1.h platform/web.c platform/src/libc.c platform/clock.c /tmp/lj && cat src/main.c tests/pins_test.c > /tmp/lj/t.c &&
gcc -g -O1 -w -fsanitize=address,undefined -fno-sanitize=shift -I/tmp/lj -Iplatform/gen -DAPP_NAME='"L"' -DAPP_VER='"0"' /tmp/lj/t.c /tmp/lj/web.c -o /tmp/lj/t && /tmp/lj/t
