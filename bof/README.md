# evtxsearch BOF

Flat layout — one C file, minimal imports, Cobalt Strike script beside the object files.

```text
bof/
  beacon.h          Cobalt Strike BOF API
  imports.h         Small KERNEL32/MSVCRT import list
  evtxsearch.c      All logic
  evtxsearch.x64.o  (after make)
  evtxsearch.x86.o
  evtxsearch.cna
  Makefile
```

## Build

```bash
make -C bof
```

Needs `x86_64-w64-mingw32-gcc` and `i686-w64-mingw32-gcc`.

## Cobalt Strike

```
include /full/path/to/bof/evtxsearch.cna
```

```
evtxsearch System 4624 10000 5
evtxsearch Security "failed password" 5000 3
```

`wevtapi.dll` is loaded at runtime from the beacon process.
