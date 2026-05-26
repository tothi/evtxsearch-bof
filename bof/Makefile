CC64 := x86_64-w64-mingw32-gcc
CC86 := i686-w64-mingw32-gcc

all: evtxsearch.x64.o evtxsearch.x86.o

evtxsearch.x64.o: evtxsearch.c beacon.h imports.h
	$(CC64) -Os -c evtxsearch.c -o $@ -DBOF

evtxsearch.x86.o: evtxsearch.c beacon.h imports.h
	$(CC86) -Os -c evtxsearch.c -o $@ -DBOF

clean:
	rm -f evtxsearch.x64.o evtxsearch.x86.o
