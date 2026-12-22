#pragma once
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif
HRESULT WINAPI SHGetFolderPathW(HWND, int, HANDLE, DWORD, LPWSTR);
#ifdef __cplusplus
}
#endif
#define S_OK_SH 0
#ifndef FAILED
#define FAILED(hr) ((HRESULT)(hr) < 0)
#endif
