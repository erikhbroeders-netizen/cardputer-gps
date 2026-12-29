CC ?= gcc
CFLAGS ?= -Wall -Wextra -O2
LDLIBS ?= -lncurses -lm

TARGET = gps
SOURCE = gps.c

.PHONY: all clean adb-build adb-run

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CC) $(CFLAGS) -o $@ $< $(LDLIBS)

clean:
	$(RM) $(TARGET)

adb-build:
	./adb-build.sh

adb-run:
	./adb-run.sh
