#pragma once

#include <windows.h>

/* only the part of the registry that the game uses */

typedef struct HKEY__ *HKEY;
typedef DWORD REGSAM;

#define HKEY_CURRENT_USER ((HKEY)(ULONG_PTR)((LONG)0x80000001))
#define KEY_READ 0x20019
#define KEY_WRITE 0x20006
#define REG_SZ 1
#define RRF_RT_REG_SZ 0x00000002
#define RRF_RT_REG_DWORD 0x00000010

extern "C"
{
	__declspec(dllimport) LONG WINAPI RegCloseKey(HKEY);
	__declspec(dllimport) LONG WINAPI RegCreateKeyExA(HKEY, LPCSTR, DWORD, LPSTR, DWORD, REGSAM, _SECURITY_ATTRIBUTES *, HKEY *, DWORD *);
	__declspec(dllimport) LONG WINAPI RegDeleteValueA(HKEY, LPCSTR);
	__declspec(dllimport) LONG WINAPI RegGetValueA(HKEY, LPCSTR, LPCSTR, DWORD, DWORD *, void *, DWORD *);
	__declspec(dllimport) LONG WINAPI RegOpenKeyExA(HKEY, LPCSTR, DWORD, REGSAM, HKEY *);
	__declspec(dllimport) LONG WINAPI RegSetValueExA(HKEY, LPCSTR, DWORD, DWORD, BYTE const *, DWORD);
}
