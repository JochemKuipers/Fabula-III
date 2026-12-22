#pragma once
// Linux stand-in for the Win32 subset the Fable III runtime already calls.
// Types and COM come from DXVK Native; the functions live in win32.cpp.
#ifndef _WIN32
#include_next <windows.h>

#include <pthread.h>
#include <stdarg.h>
#include <stddef.h>
#include <wchar.h>
#ifdef __cplusplus
#include <filesystem>
#include <string>
#endif

#ifdef __cplusplus
extern "C" {
#endif

#ifndef WINAPI
#define WINAPI
#endif
#ifndef CALLBACK
#define CALLBACK
#endif
#ifndef NTAPI
#define NTAPI
#endif

typedef wchar_t* LPWSTR_MUT;
typedef const wchar_t* LPCWCH;
typedef DWORD* PDWORD;
typedef ULONG* PULONG;
typedef ULONGLONG DWORD64;
typedef ULONGLONG ULONG64;
#ifndef _WIN32
typedef int BOOLEAN;
#endif
typedef LONG HRESULT_PLACEHOLDER_AVOID;

#define ERROR_SUCCESS 0
#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define ERROR_INVALID_HANDLE 6
#define ERROR_NOACCESS 998
#define ERROR_NOT_READY 21
#define ERROR_FILE_EXISTS 80
#define ERROR_INVALID_PARAMETER 87
#define ERROR_INSUFFICIENT_BUFFER 122
#define ERROR_ALREADY_EXISTS 183
#define ERROR_CLASS_ALREADY_EXISTS 1410
#define ERROR_DEVICE_NOT_CONNECTED 1167
#define ERROR_NO_MORE_FILES 18
#define ERROR_HANDLE_EOF 38
#define ERROR_IO_PENDING 997

#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 0x1
#define FILE_SHARE_WRITE 0x2
#define FILE_SHARE_DELETE 0x4
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5
#define FILE_ATTRIBUTE_READONLY 0x1
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_FLAG_RANDOM_ACCESS 0x10000000
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)
#define INVALID_FILE_SIZE ((DWORD)-1)
#define GetFileExInfoStandard 0
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2

#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_DECOMMIT 0x4000
#define MEM_RELEASE 0x8000
#define MEM_TOP_DOWN 0x100000
#define PAGE_NOACCESS 0x01
#define PAGE_READONLY 0x02
#define PAGE_READWRITE 0x04
#define PAGE_EXECUTE_READWRITE 0x40
#define SEC_RESERVE 0x04000000
#define FILE_MAP_ALL_ACCESS 0xF001F

#define INFINITE_WAIT INFINITE
#define WAIT_OBJECT_0_LOCAL WAIT_OBJECT_0
#define STILL_ACTIVE 259
#define CREATE_SUSPENDED 0x4
#define STACK_SIZE_PARAM_IS_A_RESERVATION 0x10000

#define CP_UTF8 65001
#define MB_OK 0
#define MB_ICONERROR 0x10

#define CSIDL_PERSONAL 0x0005
#define SUCCEEDED_OK 0
#ifndef FAILED
#define FAILED(hr) ((HRESULT)(hr) < 0)
#endif

#define WM_CLOSE 0x0010
#define WM_DESTROY 0x0002
#define WM_INPUT 0x00FF
#define WM_SETCURSOR 0x0020
#define PM_REMOVE 0x0001
#define HTCLIENT 1
#define SW_SHOW 5
#define WS_OVERLAPPEDWINDOW 0x00CF0000
#define WS_POPUP 0x80000000
#define CW_USEDEFAULT ((int)0x80000000)
#define HWND_TOP ((HWND)0)
#define HWND_NOTOPMOST ((HWND)-2)
#define SWP_FRAMECHANGED 0x0020
#define SWP_NOOWNERZORDER 0x0200
#define GWL_STYLE (-16)
#define IDC_ARROW ((LPCWSTR)32512)
#define MONITOR_DEFAULTTONEAREST 2

#define VK_LBUTTON 0x01
#define VK_RBUTTON 0x02
#define VK_MBUTTON 0x04
#define VK_BACK 0x08
#define VK_TAB 0x09
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_CONTROL 0x11
#define VK_MENU 0x12
#define VK_PAUSE 0x13
#define VK_CAPITAL 0x14
#define VK_ESCAPE 0x1B
#define VK_SPACE 0x20
#define VK_PRIOR 0x21
#define VK_NEXT 0x22
#define VK_END 0x23
#define VK_HOME 0x24
#define VK_LEFT 0x25
#define VK_UP 0x26
#define VK_RIGHT 0x27
#define VK_DOWN 0x28
#define VK_INSERT 0x2D
#define VK_DELETE 0x2E
#define VK_F1 0x70
#define VK_F2 0x71
#define VK_F9 0x78
#define VK_NUMPAD0 0x60
#define VK_MULTIPLY 0x6A
#define VK_ADD 0x6B
#define VK_SUBTRACT 0x6D
#define VK_DIVIDE 0x6F
#define VK_XBUTTON1 0x05
#define VK_XBUTTON2 0x06
#define VK_OEM_1 0xBA
#define VK_OEM_PLUS 0xBB
#define VK_OEM_COMMA 0xBC
#define VK_OEM_MINUS 0xBD
#define VK_OEM_PERIOD 0xBE
#define VK_OEM_2 0xBF
#define VK_OEM_3 0xC0
#define VK_OEM_4 0xDB
#define VK_OEM_5 0xDC
#define VK_OEM_6 0xDD
#define VK_OEM_7 0xDE

#define RIM_TYPEMOUSE 0
#define MOUSE_MOVE_ABSOLUTE 0x0001
#define RID_INPUT 0x10000003

#define FW_SEMIBOLD 600
#define DEFAULT_CHARSET 1
#define CLEARTYPE_QUALITY 5
#define ANTIALIASED_QUALITY 4
#define TRANSPARENT 1
#define DT_CENTER 0x1
#define DT_VCENTER 0x4
#define DT_SINGLELINE 0x20
#define DT_LEFT 0x0
#define DIB_RGB_COLORS 0

#define EXCEPTION_ACCESS_VIOLATION 0xC0000005
#define EXCEPTION_CONTINUE_EXECUTION (-1)
#define EXCEPTION_CONTINUE_SEARCH 0
#define CONTEXT_CONTROL 0x1
#define CONTEXT_INTEGER 0x2
#define UNW_FLAG_NHANDLER 0

typedef UINT_PTR WPARAM;
typedef LONG_PTR LPARAM;
typedef LONG_PTR LRESULT;
typedef HANDLE HGDIOBJ;
typedef HANDLE HFONT;
typedef HANDLE HBRUSH;
typedef HANDLE HBITMAP;
typedef HANDLE HCURSOR;
typedef HANDLE HRAWINPUT;

typedef struct FILETIME { DWORD dwLowDateTime; DWORD dwHighDateTime; } FILETIME;
typedef struct WIN32_FILE_ATTRIBUTE_DATA {
  DWORD dwFileAttributes;
  FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
  DWORD nFileSizeHigh, nFileSizeLow;
} WIN32_FILE_ATTRIBUTE_DATA;
typedef struct WIN32_FIND_DATAW {
  DWORD dwFileAttributes;
  FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime;
  DWORD nFileSizeHigh, nFileSizeLow, dwReserved0, dwReserved1;
  wchar_t cFileName[MAX_PATH];
  wchar_t cAlternateFileName[14];
} WIN32_FIND_DATAW;
typedef struct OVERLAPPED {
  ULONG_PTR Internal, InternalHigh;
  DWORD Offset, OffsetHigh;
  HANDLE hEvent;
} OVERLAPPED;
typedef struct MEMORY_BASIC_INFORMATION {
  PVOID BaseAddress, AllocationBase;
  DWORD AllocationProtect;
  SIZE_T RegionSize;
  DWORD State, Protect, Type;
} MEMORY_BASIC_INFORMATION;
typedef struct MSG {
  HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt;
} MSG;
typedef LRESULT (CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct WNDCLASSW {
  UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra;
  HINSTANCE hInstance; HANDLE hIcon, hCursor, hbrBackground;
  LPCWSTR lpszMenuName, lpszClassName;
} WNDCLASSW;
typedef struct MONITORINFO {
  DWORD cbSize; RECT rcMonitor, rcWork; DWORD dwFlags;
} MONITORINFO;
typedef struct RAWINPUTHEADER { DWORD dwType, dwSize; HANDLE hDevice; WPARAM wParam; } RAWINPUTHEADER;
typedef struct RAWMOUSE {
  USHORT usFlags; union { ULONG ulButtons; struct { USHORT usButtonFlags, usButtonData; }; };
  ULONG ulRawButtons; LONG lLastX, lLastY; ULONG ulExtraInformation;
} RAWMOUSE;
typedef struct RAWINPUT { RAWINPUTHEADER header; union { RAWMOUSE mouse; } data; } RAWINPUT;
typedef struct RAWINPUTDEVICE { USHORT usUsagePage, usUsage; DWORD dwFlags; HWND hwndTarget; } RAWINPUTDEVICE;
typedef struct BITMAPINFOHEADER {
  DWORD biSize; LONG biWidth, biHeight; WORD biPlanes, biBitCount; DWORD biCompression, biSizeImage;
  LONG biXPelsPerMeter, biYPelsPerMeter; DWORD biClrUsed, biClrImportant;
} BITMAPINFOHEADER;
typedef struct BITMAPINFO { BITMAPINFOHEADER bmiHeader; } BITMAPINFO;
typedef struct EXCEPTION_RECORD {
  DWORD ExceptionCode, ExceptionFlags;
  struct EXCEPTION_RECORD* ExceptionRecord;
  PVOID ExceptionAddress;
  DWORD NumberParameters;
  ULONG_PTR ExceptionInformation[15];
} EXCEPTION_RECORD;
typedef struct CONTEXT { DWORD ContextFlags; DWORD64 Rip; DWORD EFlags; } CONTEXT;
#define EXCEPTION_SINGLE_STEP 0x80000004
typedef struct EXCEPTION_POINTERS { EXCEPTION_RECORD* ExceptionRecord; CONTEXT* ContextRecord; } EXCEPTION_POINTERS;
typedef LONG (CALLBACK *PVECTORED_EXCEPTION_HANDLER)(EXCEPTION_POINTERS*);
typedef DWORD (WINAPI *LPTHREAD_START_ROUTINE)(LPVOID);
typedef LONG (WINAPI *LPTOP_LEVEL_EXCEPTION_FILTER)(EXCEPTION_POINTERS*);
typedef struct { pthread_mutex_t* m; } SRWLOCK;
#define SRWLOCK_INIT {nullptr}

DWORD WINAPI GetLastError(void);
void WINAPI SetLastError(DWORD);
BOOL WINAPI CloseHandle(HANDLE);
DWORD WINAPI GetFileAttributesW(LPCWSTR);
BOOL WINAPI GetFileAttributesExW(LPCWSTR, int, WIN32_FILE_ATTRIBUTE_DATA*);
BOOL WINAPI CreateDirectoryW(LPCWSTR, void*);
HANDLE WINAPI CreateFileW(LPCWSTR, DWORD, DWORD, void*, DWORD, DWORD, HANDLE);
BOOL WINAPI ReadFile(HANDLE, LPVOID, DWORD, LPDWORD, OVERLAPPED*);
BOOL WINAPI WriteFile(HANDLE, LPCVOID, DWORD, LPDWORD, OVERLAPPED*);
BOOL WINAPI FlushFileBuffers(HANDLE);
DWORD WINAPI GetFileSize(HANDLE, LPDWORD);
BOOL WINAPI SetFilePointerEx(HANDLE, LARGE_INTEGER, LARGE_INTEGER*, DWORD);
BOOL WINAPI SetEndOfFile(HANDLE);
HANDLE WINAPI FindFirstFileW(LPCWSTR, WIN32_FIND_DATAW*);
BOOL WINAPI FindNextFileW(HANDLE, WIN32_FIND_DATAW*);
BOOL WINAPI FindClose(HANDLE);

HANDLE WINAPI CreateFileMappingW(HANDLE, void*, DWORD, DWORD, DWORD, LPCWSTR);
LPVOID WINAPI MapViewOfFileEx(HANDLE, DWORD, DWORD, DWORD, SIZE_T, LPVOID);
BOOL WINAPI UnmapViewOfFile(LPCVOID);
LPVOID WINAPI VirtualAlloc(LPVOID, SIZE_T, DWORD, DWORD);
BOOL WINAPI VirtualFree(LPVOID, SIZE_T, DWORD);
BOOL WINAPI VirtualProtect(LPVOID, SIZE_T, DWORD, PDWORD);
SIZE_T WINAPI VirtualQuery(LPCVOID, MEMORY_BASIC_INFORMATION*, SIZE_T);

HANDLE WINAPI CreateThread(void*, SIZE_T, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD);
DWORD WINAPI WaitForSingleObject(HANDLE, DWORD);
DWORD WINAPI WaitForMultipleObjects(DWORD, const HANDLE*, BOOL, DWORD);
HANDLE WINAPI CreateEventW(void*, BOOL, BOOL, LPCWSTR);
BOOL WINAPI SetEvent(HANDLE);
BOOL WINAPI ResetEvent(HANDLE);
HANDLE WINAPI CreateSemaphoreW(void*, LONG, LONG, LPCWSTR);
BOOL WINAPI ReleaseSemaphore(HANDLE, LONG, LONG*);
BOOL WINAPI WaitOnAddress(volatile VOID*, PVOID, SIZE_T, DWORD);
void WINAPI WakeByAddressAll(PVOID);
void WINAPI Sleep(DWORD);
BOOL WINAPI SwitchToThread(void);
ULONGLONG WINAPI GetTickCount64(void);
DWORD WINAPI GetTickCount(void);
BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER*);
BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER*);
void WINAPI GetSystemTimeAsFileTime(FILETIME*);
typedef struct SYSTEMTIME {
  WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds;
} SYSTEMTIME;
BOOL WINAPI SystemTimeToFileTime(const SYSTEMTIME*, FILETIME*);
BOOL WINAPI FileTimeToSystemTime(const FILETIME*, SYSTEMTIME*);
DWORD WINAPI GetCurrentThreadId(void);
HANDLE WINAPI GetCurrentThread(void);
HANDLE WINAPI GetCurrentProcess(void);
HMODULE WINAPI GetModuleHandleW(LPCWSTR);
DWORD WINAPI GetModuleFileNameW(HMODULE, LPWSTR, DWORD);
DWORD WINAPI GetEnvironmentVariableW(LPCWSTR, LPWSTR, DWORD);
BOOL WINAPI ReadProcessMemory(HANDLE, LPCVOID, LPVOID, SIZE_T, SIZE_T*);
void WINAPI ExitProcess(UINT);
void WINAPI ExitThread(DWORD);
DWORD WINAPI SuspendThread(HANDLE);
DWORD WINAPI ResumeThread(HANDLE);
BOOL WINAPI GetThreadContext(HANDLE, CONTEXT*);
BOOL WINAPI QueryThreadCycleTime(HANDLE, ULONG64*);
HRESULT WINAPI SetThreadDescription(HANDLE, const wchar_t*);
int WINAPI WideCharToMultiByte(UINT, DWORD, LPCWCH, int, LPSTR, int, LPCSTR, BOOL*);
int WINAPI MessageBoxA(HWND, LPCSTR, LPCSTR, UINT);
void* WINAPI AddVectoredExceptionHandler(ULONG, PVECTORED_EXCEPTION_HANDLER);
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER);
BOOL WINAPI GetProcessInformation_stub(void);

HMODULE WINAPI LoadLibraryW(LPCWSTR);
void* WINAPI GetProcAddress(HMODULE, LPCSTR);
SHORT WINAPI GetAsyncKeyState(int);
HWND WINAPI GetForegroundWindow(void);
BOOL WINAPI GetClientRect(HWND, RECT*);
BOOL WINAPI ClientToScreen(HWND, POINT*);
BOOL WINAPI GetCursorPos(POINT*);
BOOL WINAPI ScreenToClient(HWND, POINT*);
BOOL WINAPI ClipCursor(const RECT*);
HCURSOR WINAPI SetCursor(HCURSOR);
HCURSOR WINAPI LoadCursor(LPCWSTR, LPCWSTR);
HINSTANCE WINAPI GetModuleHandleW_as_instance(void);
BOOL WINAPI RegisterClassW(const WNDCLASSW*);
HWND WINAPI CreateWindowW(LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HANDLE, HINSTANCE, LPVOID);
BOOL WINAPI ShowWindow(HWND, int);
BOOL WINAPI DestroyWindow(HWND);
BOOL WINAPI PeekMessageW(MSG*, HWND, UINT, UINT, UINT);
BOOL WINAPI TranslateMessage(const MSG*);
LRESULT WINAPI DispatchMessageW(const MSG*);
LRESULT WINAPI DefWindowProcW(HWND, UINT, WPARAM, LPARAM);
void* WINAPI RtlLookupFunctionEntry(DWORD64, DWORD64*, void*);
void WINAPI RtlVirtualUnwind(DWORD, DWORD64, DWORD64, void*, CONTEXT*, void**, DWORD64*, void*);
BOOL WINAPI SetWindowTextW(HWND, LPCWSTR);
LONG_PTR WINAPI GetWindowLongPtrW(HWND, int);
LONG_PTR WINAPI SetWindowLongPtrW(HWND, int, LONG_PTR);
BOOL WINAPI SetWindowPos(HWND, HWND, int, int, int, int, UINT);
BOOL WINAPI AdjustWindowRect(RECT*, DWORD, BOOL);
HMONITOR WINAPI MonitorFromWindow(HWND, DWORD);
BOOL WINAPI GetMonitorInfoW(HMONITOR, MONITORINFO*);
typedef struct DEVMODEW { DWORD dmSize; DWORD dmDisplayFrequency; } DEVMODEW;
BOOL WINAPI EnumDisplaySettingsW(LPCWSTR, DWORD, DEVMODEW*);
BOOL WINAPI RegisterRawInputDevices(const RAWINPUTDEVICE*, UINT, UINT);
UINT WINAPI GetRawInputData(HRAWINPUT, UINT, LPVOID, UINT*, UINT);

HDC WINAPI GetDC(HWND);
int WINAPI ReleaseDC(HWND, HDC);
HFONT WINAPI CreateFontW(int, int, int, int, int, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPCWSTR);
HGDIOBJ WINAPI SelectObject(HDC, HGDIOBJ);
int WINAPI SetBkMode(HDC, int);
COLORREF WINAPI SetTextColor(HDC, COLORREF);
int WINAPI DrawTextW(HDC, LPCWSTR, int, RECT*, UINT);
BOOL WINAPI DeleteObject(HGDIOBJ);
HBRUSH WINAPI CreateSolidBrush(COLORREF);
int WINAPI FillRect(HDC, const RECT*, HBRUSH);
HDC WINAPI CreateCompatibleDC(HDC);
HBITMAP WINAPI CreateDIBSection(HDC, const BITMAPINFO*, UINT, void**, HANDLE, DWORD);
BOOL WINAPI GdiFlush(void);
BOOL WINAPI DeleteDC(HDC);
#ifndef RGB
#define RGB(r, g, b) ((COLORREF)(((BYTE)(r) | ((WORD)((BYTE)(g)) << 8)) | (((DWORD)(BYTE)(b)) << 16)))
#endif

void WINAPI AcquireSRWLockExclusive(SRWLOCK*);
void WINAPI ReleaseSRWLockExclusive(SRWLOCK*);
void* _ReturnAddress(void);
wchar_t* _wgetenv(const wchar_t*);
#define _byteswap_ulong(x) __builtin_bswap32(x)
#define _stricmp strcasecmp
#include <strings.h>
#include <stdlib.h>
inline void* _aligned_malloc(size_t size, size_t align) {
  void* p = nullptr;
  return posix_memalign(&p, align, size) == 0 ? p : nullptr;
}
inline void _aligned_free(void* p) { free(p); }
#define LOWORD(l) ((WORD)((ULONG_PTR)(l) & 0xffff))

#ifdef __cplusplus
}
#ifndef _TRUNCATE
#define _TRUNCATE ((size_t)-1)
#endif
inline int wcsncpy_s(wchar_t* dst, size_t n, const wchar_t* src, size_t) {
  if (!dst || !n) return 22;
  wcsncpy(dst, src ? src : L"", n);
  dst[n - 1] = 0;
  return 0;
}
template <size_t N>
inline int wcsncpy_s(wchar_t (&dst)[N], const wchar_t* src, size_t) {
  return wcsncpy_s(dst, N, src, 0);
}
inline std::filesystem::path NxPath(const std::wstring& w) {
  std::string s;
  s.reserve(w.size());
  for (wchar_t c : w) s.push_back(c == L'\\' ? '/' : (char)c);
  return s;
}
#endif

#endif
