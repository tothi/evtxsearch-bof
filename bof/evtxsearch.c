/*
 * evtxsearch BOF - search <EventData> in Windows Event Log XML
 * Build: make -C bof
 */

#ifdef BOF
#include "imports.h"
#include "beacon.h"
#endif

#include <windows.h>

typedef HANDLE EVT_HANDLE;

#define EVT_QUERY_CHANNEL_PATH       0x1
#define EVT_QUERY_FILE_PATH          0x2
#define EVT_QUERY_REVERSE_DIRECTION  0x200
#define EVT_RENDER_EVENT_XML         1

typedef EVT_HANDLE (WINAPI *fnEvtQuery)(EVT_HANDLE, LPCWSTR, LPCWSTR, DWORD);
typedef BOOL (WINAPI *fnEvtNext)(EVT_HANDLE, DWORD, EVT_HANDLE *, DWORD, DWORD, PDWORD);
typedef BOOL (WINAPI *fnEvtRender)(EVT_HANDLE, EVT_HANDLE, DWORD, DWORD, PVOID, PDWORD, PDWORD);
typedef BOOL (WINAPI *fnEvtClose)(EVT_HANDLE);

typedef struct {
    unsigned char *bytes;
    DWORD nbytes;
    BOOL utf16;
} event_xml_t;

static fnEvtQuery EvtQuery_fn;
static fnEvtNext EvtNext_fn;
static fnEvtRender EvtRender_fn;
static fnEvtClose EvtClose_fn;
static HMODULE wevt_mod;

#ifdef BOF
#define LOG_OUT  CALLBACK_OUTPUT
#else
#include <stdio.h>
#define LOG_OUT  0
#define BeaconPrintf(t, ...) printf(__VA_ARGS__)
#define BeaconOutput(t, d, l) fputs((d), stdout)
#define intAlloc(s) malloc(s)
#define intFree(p)  free(p)
#define KERNEL32$GetLastError GetLastError
#define KERNEL32$LoadLibraryA LoadLibraryA
#define KERNEL32$GetProcAddress GetProcAddress
#define KERNEL32$WideCharToMultiByte WideCharToMultiByte
#define MSVCRT$strlen strlen
#define MSVCRT$strstr strstr
#define MSVCRT$_strnicmp _strnicmp
#define MSVCRT$wcslen wcslen
#define MSVCRT$wcsstr wcsstr
#define MSVCRT$memcpy memcpy
#define MSVCRT$_wcsnicmp _wcsnicmp
#endif

static BOOL load_wevt(void)
{
    wevt_mod = KERNEL32$LoadLibraryA("wevtapi.dll");
    if (!wevt_mod)
        return FALSE;
    EvtQuery_fn = (fnEvtQuery)KERNEL32$GetProcAddress(wevt_mod, "EvtQuery");
    EvtNext_fn = (fnEvtNext)KERNEL32$GetProcAddress(wevt_mod, "EvtNext");
    EvtRender_fn = (fnEvtRender)KERNEL32$GetProcAddress(wevt_mod, "EvtRender");
    EvtClose_fn = (fnEvtClose)KERNEL32$GetProcAddress(wevt_mod, "EvtClose");
    return EvtQuery_fn && EvtNext_fn && EvtRender_fn && EvtClose_fn;
}

static DWORD xml_byte_len(const unsigned char *p, DWORD nbytes)
{
    DWORD len = nbytes;
    while (len > 0 && p[len - 1] == 0)
        len--;
    return len;
}

/* UTF-16 LE starts with "<\0"; UTF-8 starts with "<" then non-zero. */
static BOOL xml_is_utf16_le(const unsigned char *p, DWORD nbytes)
{
    if (nbytes < 4)
        return FALSE;
    return (p[0] == '<' && p[1] == 0);
}

static char *wide_to_utf8(const wchar_t *w)
{
    int n, written;
    char *s;

    if (!w || !*w)
        return NULL;

    n = KERNEL32$WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 1)
        return NULL;

    s = (char *)intAlloc((size_t)n);
    if (!s)
        return NULL;

    written = KERNEL32$WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    if (written <= 1) {
        intFree(s);
        return NULL;
    }
    return s;
}

static void bof_print_bytes(const unsigned char *data, int len)
{
    if (!data || len <= 0)
        return;
    BeaconOutput(LOG_OUT, (char *)data, len);
}

static void output_event_xml(const event_xml_t *xml)
{
    DWORD len;
    char *utf8;

    if (!xml || !xml->bytes || xml->nbytes == 0)
        return;

    len = xml_byte_len(xml->bytes, xml->nbytes);

    if (!xml->utf16) {
        /* EvtRender gave UTF-8 XML — print as-is (do not treat as UTF-16). */
        bof_print_bytes(xml->bytes, (int)len);
        return;
    }

    utf8 = wide_to_utf8((const wchar_t *)xml->bytes);
    if (utf8) {
        bof_print_bytes((unsigned char *)utf8, (int)MSVCRT$strlen(utf8));
        intFree(utf8);
    }
}

static int stricontains(const char *hay, const char *needle)
{
    size_t nlen, hlen, i;

    if (!needle || !*needle)
        return 1;
    if (!hay || !*hay)
        return 0;

    nlen = MSVCRT$strlen(needle);
    hlen = MSVCRT$strlen(hay);
    if (hlen < nlen)
        return 0;

    for (i = 0; i <= hlen - nlen; i++) {
        if (MSVCRT$_strnicmp(hay + i, needle, nlen) == 0)
            return 1;
    }
    return 0;
}

static int wcsicontains(const wchar_t *hay, const wchar_t *needle)
{
    size_t nlen, hlen, i;

    if (!needle || !*needle)
        return 1;
    if (!hay || !*hay)
        return 0;

    nlen = MSVCRT$wcslen(needle);
    hlen = MSVCRT$wcslen(hay);
    if (hlen < nlen)
        return 0;

    for (i = 0; i <= hlen - nlen; i++) {
        if (MSVCRT$_wcsnicmp(hay + i, needle, nlen) == 0)
            return 1;
    }
    return 0;
}

static event_xml_t *render_event_xml(EVT_HANDLE hEvent)
{
    DWORD bufsize = 0, used = 0, count = 0;
    event_xml_t *xml;

    if (EvtRender_fn(NULL, hEvent, EVT_RENDER_EVENT_XML, 0, NULL, &used, &count))
        return NULL;
    if (KERNEL32$GetLastError() != ERROR_INSUFFICIENT_BUFFER || used == 0)
        return NULL;

    xml = (event_xml_t *)intAlloc(sizeof(event_xml_t));
    if (!xml)
        return NULL;

    bufsize = used;
    xml->bytes = (unsigned char *)intAlloc((size_t)bufsize);
    if (!xml->bytes) {
        intFree(xml);
        return NULL;
    }

    used = 0;
    count = 0;
    if (!EvtRender_fn(NULL, hEvent, EVT_RENDER_EVENT_XML, bufsize, xml->bytes, &used, &count)) {
        intFree(xml->bytes);
        intFree(xml);
        return NULL;
    }

    xml->nbytes = used;
    xml->utf16 = xml_is_utf16_le(xml->bytes, xml->nbytes);
    return xml;
}

static void *extract_eventdata(const event_xml_t *xml, DWORD *out_len)
{
    const char *tag_open = "<EventData";
    const char *tag_close = "</EventData>";
    const wchar_t *wstart, *wend;
    const char *start, *end;
    size_t len;
    void *block;

    *out_len = 0;
    if (!xml || !xml->bytes)
        return NULL;

    if (xml->utf16) {
        wstart = MSVCRT$wcsstr((const wchar_t *)xml->bytes, L"<EventData");
        if (!wstart)
            return NULL;
        wend = MSVCRT$wcsstr(wstart, L"</EventData>");
        if (!wend)
            return NULL;
        wend += MSVCRT$wcslen(L"</EventData>");

        len = (size_t)(wend - wstart);
        block = intAlloc((len + 1) * sizeof(wchar_t));
        if (!block)
            return NULL;
        MSVCRT$memcpy(block, wstart, len * sizeof(wchar_t));
        ((wchar_t *)block)[len] = L'\0';
        *out_len = (DWORD)(len * sizeof(wchar_t));
        return block;
    }

    start = MSVCRT$strstr((const char *)xml->bytes, tag_open);
    if (!start)
        return NULL;
    end = MSVCRT$strstr(start, tag_close);
    if (!end)
        return NULL;
    end += MSVCRT$strlen(tag_close);

    len = (size_t)(end - start);
    block = intAlloc(len + 1);
    if (!block)
        return NULL;
    MSVCRT$memcpy(block, start, len);
    ((char *)block)[len] = '\0';
    *out_len = (DWORD)len;
    return block;
}

static int eventdata_matches(const void *eventdata, DWORD ed_len, BOOL xml_utf16,
                             const wchar_t *pattern, const char *pattern_utf8)
{
    if (xml_utf16)
        return wcsicontains((const wchar_t *)eventdata, pattern);
    return stricontains((const char *)eventdata, pattern_utf8);
}

static void run_search(const wchar_t *channel, const wchar_t *pattern, int max_scan, int max_print)
{
    wchar_t query[] = L"*";
    EVT_HANDLE hQuery = NULL;
    EVT_HANDLE events[1];
    DWORD returned = 0;
    unsigned long scanned = 0, printed = 0;
    char *pattern_utf8 = NULL;

    if (!channel || !*channel || !pattern || !*pattern) {
        BeaconPrintf(CALLBACK_OUTPUT, "Channel and pattern are required.\n");
        return;
    }

    pattern_utf8 = wide_to_utf8(pattern);

    hQuery = EvtQuery_fn(NULL, channel, query, EVT_QUERY_CHANNEL_PATH | EVT_QUERY_REVERSE_DIRECTION);
    if (!hQuery)
        hQuery = EvtQuery_fn(NULL, channel, query, EVT_QUERY_FILE_PATH | EVT_QUERY_REVERSE_DIRECTION);
    if (!hQuery) {
        BeaconPrintf(CALLBACK_OUTPUT, "EvtQuery failed (%lu).\n", KERNEL32$GetLastError());
        goto done;
    }

    for (;;) {
        event_xml_t *xml = NULL;
        void *eventdata = NULL;
        DWORD ed_len = 0;

        if (max_scan > 0 && scanned >= (unsigned long)max_scan)
            break;
        if (max_print > 0 && printed >= (unsigned long)max_print)
            break;

        if (!EvtNext_fn(hQuery, 1, events, INFINITE, 0, &returned)) {
            DWORD err = KERNEL32$GetLastError();
            if (err == ERROR_NO_MORE_ITEMS)
                break;
            BeaconPrintf(CALLBACK_OUTPUT, "EvtNext failed (%lu).\n", err);
            break;
        }

        scanned++;

        xml = render_event_xml(events[0]);
        if (xml)
            eventdata = extract_eventdata(xml, &ed_len);

        if (eventdata && eventdata_matches(eventdata, ed_len, xml->utf16, pattern, pattern_utf8)) {
            BeaconPrintf(CALLBACK_OUTPUT, "=== match %lu (scanned %lu) ===\r\n", printed + 1, scanned);
            output_event_xml(xml);
            bof_print_bytes((unsigned char *)"\r\n", 2);
            printed++;
        }

        if (eventdata)
            intFree(eventdata);
        if (xml) {
            intFree(xml->bytes);
            intFree(xml);
        }
        EvtClose_fn(events[0]);
    }

    EvtClose_fn(hQuery);

done:
    if (pattern_utf8)
        intFree(pattern_utf8);
    BeaconPrintf(CALLBACK_OUTPUT, "Done: scanned %lu, matched %lu\r\n", scanned, printed);
}

#ifdef BOF
VOID go(char *args, int len)
{
    datap parser;
    wchar_t *channel;
    wchar_t *pattern;
    int max_scan;
    int max_print;

    if (!load_wevt()) {
        BeaconPrintf(CALLBACK_ERROR, "Failed to load wevtapi.dll\n");
        return;
    }

    BeaconDataParse(&parser, args, len);
    channel = (wchar_t *)BeaconDataExtract(&parser, NULL);
    pattern = (wchar_t *)BeaconDataExtract(&parser, NULL);
    max_scan = BeaconDataInt(&parser);
    max_print = BeaconDataInt(&parser);

    run_search(channel, pattern, max_scan, max_print);
}
#endif
