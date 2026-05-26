#pragma once

#include <windows.h>

#ifdef BOF

WINBASEAPI HANDLE WINAPI KERNEL32$GetProcessHeap(VOID);
WINBASEAPI LPVOID WINAPI KERNEL32$HeapAlloc(HANDLE hHeap, DWORD dwFlags, SIZE_T dwBytes);
WINBASEAPI BOOL WINAPI KERNEL32$HeapFree(HANDLE hHeap, DWORD dwFlags, LPVOID lpMem);
WINBASEAPI DWORD WINAPI KERNEL32$GetLastError(VOID);
WINBASEAPI HMODULE WINAPI KERNEL32$LoadLibraryA(LPCSTR lpLibFileName);
WINBASEAPI FARPROC WINAPI KERNEL32$GetProcAddress(HMODULE hModule, LPCSTR lpProcName);
WINBASEAPI int WINAPI KERNEL32$WideCharToMultiByte(
    UINT CodePage, DWORD dwFlags, LPCWCH lpWideCharStr, int cchWideChar,
    LPSTR lpMultiByteStr, int cbMultiByte, LPCCH lpDefaultChar, LPBOOL lpUsedDefaultChar);

WINBASEAPI size_t __cdecl MSVCRT$strlen(const char *_Str);
WINBASEAPI char *__cdecl MSVCRT$strstr(const char *_Str, const char *_SubStr);
WINBASEAPI int __cdecl MSVCRT$_strnicmp(const char *_Str1, const char *_Str2, size_t _Count);
WINBASEAPI size_t __cdecl MSVCRT$wcslen(const wchar_t *_Str);
WINBASEAPI wchar_t *__cdecl MSVCRT$wcsstr(const wchar_t *_Str, const wchar_t *_SubStr);
WINBASEAPI void *__cdecl MSVCRT$memcpy(void *_Dst, const void *_Src, size_t _MaxCount);
WINBASEAPI int __cdecl MSVCRT$_wcsnicmp(const wchar_t *_Str1, const wchar_t *_Str2, size_t _Count);

#define intAlloc(size) KERNEL32$HeapAlloc(KERNEL32$GetProcessHeap(), HEAP_ZERO_MEMORY, (size))
#define intFree(addr)  KERNEL32$HeapFree(KERNEL32$GetProcessHeap(), 0, (addr))

#endif
