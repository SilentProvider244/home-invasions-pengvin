// The little of Windows that Home Invasions uses, on PengVIn. platform.cpp has the functions.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// The versions of these that older systems have too.
__asm__(".symver atan2f,atan2f@GLIBC_2.2.5");
__asm__(".symver sqrtf,sqrtf@GLIBC_2.2.5");

#define __declspec(x)
#define WINAPI
#define APIENTRY
#define MAX_PATH 1024
#define DLL_PROCESS_DETACH 0
#define DLL_PROCESS_ATTACH 1
#define MOVEFILE_REPLACE_EXISTING 1
#define GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS 4
#define VK_BACK 8

typedef uint32_t DWORD; typedef uint16_t WORD; typedef uint8_t BYTE; typedef int16_t SHORT; typedef int BOOL; typedef unsigned UINT;
typedef void* LPVOID; typedef void* HANDLE; typedef struct HiModule* HMODULE; typedef uintptr_t HWND; typedef const wchar_t* LPCWSTR;
typedef void (*FARPROC)();
typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID);
struct WIN32_FILE_ATTRIBUTE_DATA { DWORD dwFileAttributes = 0, nFileSizeHigh = 0, nFileSizeLow = 0; };
enum GET_FILEEX_INFO_LEVELS { GetFileExInfoStandard };

uint64_t GetTickCount64();
void Sleep(DWORD ms);
HMODULE GetModuleHandleW(const wchar_t* name);
BOOL GetModuleHandleExW(DWORD flags, LPCWSTR address, HMODULE* out);
DWORD GetModuleFileNameW(HMODULE module, wchar_t* out, DWORD size);
FARPROC GetProcAddress(HMODULE module, const char* name);
BOOL GetFileAttributesExW(const wchar_t* path, GET_FILEEX_INFO_LEVELS, void* out);
BOOL MoveFileExW(const wchar_t* from, const wchar_t* to, DWORD);
UINT GetPrivateProfileIntW(const wchar_t* section, const wchar_t* key, int first, const wchar_t* file);
HANDLE CreateThread(void*, size_t, LPTHREAD_START_ROUTINE, LPVOID, DWORD, DWORD*);
inline BOOL CloseHandle(HANDLE) { return 1; }
inline BOOL FreeLibrary(HMODULE) { return 1; }
struct ThreadEnded {};
[[noreturn]] inline void FreeLibraryAndExitThread(HMODULE, DWORD) { throw ThreadEnded{}; }   // CreateThread catches it
inline BOOL DisableThreadLibraryCalls(HMODULE) { return 1; }
HWND GetForegroundWindow();
DWORD GetWindowThreadProcessId(HWND, DWORD*);
DWORD GetCurrentProcessId();
SHORT GetAsyncKeyState(int vk);
FILE* _wfopen(const wchar_t* path, const wchar_t* mode);

std::string hi_path(const wchar_t* path);   // the real place of a file
extern "C" __attribute__((visibility("hidden"))) void hi_log(const char* line);
