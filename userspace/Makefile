# Userspace Makefile for Custom SoC Peripheral
#
# Builds the userspace library and test application.
#
# Usage:
#   make            - build all
#   make test_app   - build test binary
#   make clean      - remove build artifacts

CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -I../include
LDFLAGS =

TARGET  = test_app
LIB_SRC = libcustom_soc.c
APP_SRC = test_app.c
OBJS    = libcustom_soc.o test_app.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

libcustom_soc.o: libcustom_soc.c libcustom_soc.h ../include/custom_soc_ioctl.h
	$(CC) $(CFLAGS) -c $< -o $@

test_app.o: test_app.c libcustom_soc.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) $(OBJS)

run: $(TARGET)
	sudo ./$(TARGET)

.PHONY: all clean run
