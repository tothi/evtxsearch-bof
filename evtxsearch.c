/*
 * evtxsearch - substring search in <EventData> of Windows Event Log XML
 *
 * Build (MSVC):  cl evtxsearch.c /Fe:evtxsearch.exe wevtapi.lib
 * Build (MinGW): gcc -o evtxsearch.exe evtxsearch.c -lwevtapi
 *
 * Usage:
 *   evtxsearch <channel-or-evtx-path> <pattern> [--max-scan N] [--max-print M]
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <winevt.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "wevtapi.lib")

static int wcsieq(const WCHAR *a, const WCHAR *b)
{
    return _wcsicmp(a, b) == 0;
}

static void wide_to_stdout(const WCHAR *w)
{
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 0)
        return;
    char *s = (char *)malloc((size_t)n);
    if (!s)
        return;
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    fputs(s, stdout);
    free(s);
}

static int wcsicontains(const WCHAR *hay, const WCHAR *needle)
{
    size_t nlen, hlen, i;

    if (!needle || !*needle)
        return 1;
    if (!hay || !*hay)
        return 0;

    nlen = wcslen(needle);
    hlen = wcslen(hay);
    if (hlen < nlen)
        return 0;

    for (i = 0; i <= hlen - nlen; i++) {
        if (_wcsnicmp(hay + i, needle, nlen) == 0)
            return 1;
    }
    return 0;
}

/* BufferUsed from EvtRender is bytes; output is a null-terminated UTF-16 string. */
static WCHAR *render_event_xml(EVT_HANDLE hEvent)
{
    DWORD bufferSize = 0;
    DWORD bufferUsed = 0;
    DWORD propertyCount = 0;
    WCHAR *buf = NULL;

    if (EvtRender(NULL, hEvent, EvtRenderEventXml, 0, NULL, &bufferUsed, &propertyCount))
        return NULL;
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bufferUsed == 0)
        return NULL;

    bufferSize = bufferUsed;
    buf = (WCHAR *)malloc((size_t)bufferSize);
    if (!buf)
        return NULL;

    bufferUsed = 0;
    propertyCount = 0;
    if (!EvtRender(NULL, hEvent, EvtRenderEventXml, bufferSize, buf,
                   &bufferUsed, &propertyCount)) {
        free(buf);
        return NULL;
    }
    return buf;
}

/* Copy <EventData>...</EventData>; caller frees. */
static WCHAR *extract_eventdata(const WCHAR *xml)
{
    const WCHAR *start = wcsstr(xml, L"<EventData");
    const WCHAR *end;
    size_t len;
    WCHAR *block;

    if (!start)
        return NULL;
    end = wcsstr(start, L"</EventData>");
    if (!end)
        return NULL;
    end += wcslen(L"</EventData>");

    len = (size_t)(end - start);
    block = (WCHAR *)malloc((len + 1) * sizeof(WCHAR));
    if (!block)
        return NULL;
    memcpy(block, start, len * sizeof(WCHAR));
    block[len] = L'\0';
    return block;
}

static void usage(const char *argv0)
{
    fprintf(stderr,
        "Usage: %s <channel-or-.evtx-path> <pattern> [--max-scan N] [--max-print M]\n"
        "\n"
        "  Case-insensitive substring search in <EventData> only.\n"
        "  On match, prints the full event XML.\n"
        "\n"
        "  --max-scan N   Stop after scanning N events (default: unlimited)\n"
        "  --max-print M  Stop after printing M matches (default: unlimited)\n",
        argv0);
}

int main(void)
{
    int argc = 0;
    WCHAR **argv = NULL;
    const WCHAR *channel;
    const WCHAR *pattern;
    WCHAR query[] = L"*";
    EVT_HANDLE hQuery = NULL;
    EVT_HANDLE events[1];
    DWORD returned = 0;
    unsigned long scanned = 0, printed = 0;
    unsigned long max_scan = 0, max_print = 0;
    int i;
    int exit_code = 1;
    char exe_path[MAX_PATH];

    argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv || argc < 3) {
        if (GetModuleFileNameA(NULL, exe_path, MAX_PATH))
            usage(exe_path);
        else
            usage("evtxsearch");
        LocalFree(argv);
        return 1;
    }

    channel = argv[1];
    pattern = argv[2];

    for (i = 3; i < argc; i++) {
        if (wcsieq(argv[i], L"--max-scan") && i + 1 < argc) {
            max_scan = wcstoul(argv[++i], NULL, 10);
        } else if (wcsieq(argv[i], L"--max-print") && i + 1 < argc) {
            max_print = wcstoul(argv[++i], NULL, 10);
        } else {
            fprintf(stderr, "Unknown argument.\n");
            if (GetModuleFileNameA(NULL, exe_path, MAX_PATH))
                usage(exe_path);
            LocalFree(argv);
            return 1;
        }
    }

    if (!pattern[0]) {
        fprintf(stderr, "Pattern must not be empty.\n");
        LocalFree(argv);
        return 1;
    }

    hQuery = EvtQuery(NULL, channel, query, EvtQueryChannelPath | EvtQueryReverseDirection);
    if (!hQuery)
        hQuery = EvtQuery(NULL, channel, query, EvtQueryFilePath | EvtQueryReverseDirection);
    if (!hQuery) {
        fprintf(stderr, "EvtQuery failed (%lu). Check channel/path and permissions.\n",
                GetLastError());
        LocalFree(argv);
        return 1;
    }

    for (;;) {
        WCHAR *xml = NULL;
        WCHAR *eventdata = NULL;

        if (max_scan && scanned >= max_scan)
            break;
        if (max_print && printed >= max_print)
            break;

        if (!EvtNext(hQuery, 1, events, INFINITE, 0, &returned)) {
            DWORD err = GetLastError();
            if (err == ERROR_NO_MORE_ITEMS)
                break;
            fprintf(stderr, "EvtNext failed (%lu).\n", err);
            goto done;
        }

        scanned++;

        xml = render_event_xml(events[0]);
        if (xml)
            eventdata = extract_eventdata(xml);

        if (eventdata && wcsicontains(eventdata, pattern)) {
            printf("=== match %lu (scanned %lu) ===\n", printed + 1, scanned);
            wide_to_stdout(xml);
            printf("\n");
            printed++;
        }

        free(eventdata);
        free(xml);
        EvtClose(events[0]);
    }

    fprintf(stderr, "Done: scanned %lu, matched %lu\n", scanned, printed);
    exit_code = 0;

done:
    if (hQuery)
        EvtClose(hQuery);
    LocalFree(argv);
    return exit_code;
}
