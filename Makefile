CC ?= gcc
CFLAGS ?= -Wall -Wextra -O2
LDLIBS ?= -lncurses -lm

TARGET = gps
SOURCE = gps.c

.PHONY: all clean test adb-build adb-run

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

test: test_gps
	./test_gps

test_gps: test_gps.c $(SOURCE)
	$(CC) $(CFLAGS) -o $@ test_gps.c $(LDLIBS)

clean:
	$(RM) $(TARGET) test_gps

adb-build:
	./adb-build.sh

adb-run:
	./adb-run.sh
