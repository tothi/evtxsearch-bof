# evtxsearch

Minimal C tool to search Windows Event Log records by substring in **`<EventData>`** only.

On match, prints the **full event XML**.

DISCLAIMER: AI-assisted code.

## Build

```bat
cl evtxsearch.c /Fe:evtxsearch.exe wevtapi.lib
```

```bash
make
```

## Usage

```text
evtxsearch <channel-or-.evtx-path> <pattern> [--max-scan N] [--max-print M]
```

| Option | Meaning |
|--------|---------|
| `--max-scan N` | Stop after reading **N** events (newest first) |
| `--max-print M` | Stop after printing **M** matches |

Case-insensitive substring search in `<EventData>`. Events without `<EventData>` are skipped.

## Examples

```bat
evtxsearch System 4624 --max-scan 10000 --max-print 5
evtxsearch "C:\logs\Security.evtx" "failed password" --max-scan 2000 --max-print 3
```

## Cobalt Strike BOF

Same logic under [`bof/`](bof/) (flat layout). Build with `make -C bof`, then `include` [`bof/evtxsearch.cna`](bof/evtxsearch.cna).

See [`bof/README.md`](bof/README.md).
