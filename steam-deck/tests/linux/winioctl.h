#pragma once
#define FSCTL_SET_SPARSE 0
inline BOOL DeviceIoControl(HANDLE, DWORD, void*, DWORD, void*, DWORD, DWORD*, void*) { return TRUE; }      // files on Linux have holes by themselves
