# Host tests (Linux or WSL, x86-64, gcc). Not part of the Keil project.
#   make            build and run all tests
#   make run T=SYS  run only the tests whose ID starts with SYS
#   make clean

CC      := gcc
CFLAGS  := -std=gnu11 -g -O1 -Wall -Wextra -Wno-int-to-pointer-cast \
           -I. -I../Core -I../Drivers -I../BSP -I../App
FW_SRC  := $(wildcard ../Core/*.c ../Drivers/*.c ../BSP/*.c ../App/*.c)
T_SRC   := $(wildcard *.c)
FW_OBJ  := $(addprefix build/fw_,$(notdir $(FW_SRC:.c=.o)))
T_OBJ   := $(addprefix build/,$(T_SRC:.c=.o))
HEADERS := $(wildcard *.h ../Core/*.h ../Drivers/*.h ../BSP/*.h ../App/*.h)
VPATH   := ../Core:../Drivers:../BSP:../App

.PHONY: run clean
run: build/run_tests
	./build/run_tests $(T)

build/run_tests: $(FW_OBJ) $(T_OBJ)
	$(CC) $^ -o $@

# The firmware main() is started by the simulator under another name.
build/fw_%.o: %.c $(HEADERS) | build
	$(CC) $(CFLAGS) -Dmain=firmware_main -c $< -o $@

build/%.o: %.c $(HEADERS) | build
	$(CC) $(CFLAGS) -c $< -o $@

build:
	mkdir -p build

clean:
	rm -rf build
