# Windows only (wevtapi). Cross-compile with mingw-w64 on Linux:
#   make CC=x86_64-w64-mingw32-gcc

CC ?= gcc
TARGET = evtxsearch.exe

.PHONY: all clean

all: $(TARGET)

$(TARGET): evtxsearch.c
	$(CC) -Wall -Wextra -O2 -o $(TARGET) evtxsearch.c -lwevtapi

clean:
	rm -f $(TARGET)
