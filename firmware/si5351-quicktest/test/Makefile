# PC build of the hardware-independent firmware parts and their tests.
#   make check      build and run the tests
#   make            also builds sched_dump for the PC tool's tests
CC ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror -std=c11
SRC := ../src/si5351_regs.c ../src/i2c_wave.c ../src/sched.c ../src/util.c ../src/cmdcfg.c
HDR := $(wildcard ../src/*.h)

all: test_core sched_dump

test_core: test_core.c $(SRC) $(HDR)
	$(CC) $(CFLAGS) -I../src -o $@ test_core.c $(SRC) -lm

sched_dump: sched_dump.c $(SRC) $(HDR)
	$(CC) $(CFLAGS) -I../src -o $@ sched_dump.c $(SRC) -lm

check: test_core sched_dump
	./test_core

clean:
	rm -f test_core sched_dump

.PHONY: all check clean
