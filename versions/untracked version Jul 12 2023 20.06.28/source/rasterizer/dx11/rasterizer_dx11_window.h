#pragma once

#include <windows.h>

// Windows declarations used by the window of the rasterizer.
typedef size_t WPARAM;
typedef ptrdiff_t LPARAM, LRESULT;
typedef struct HBRUSH__ *HBRUSH;
typedef struct HMENU__ *HMENU;
typedef WORD ATOM;
typedef LRESULT (CALLBACK *WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef struct tagPAINTSTRUCT { HDC hdc; BOOL fErase; RECT rcPaint; BOOL fRestore, fIncUpdate; BYTE rgbReserved[32]; } PAINTSTRUCT;
typedef struct tagWNDCLASSEXW
{
	UINT cbSize, style;
	WNDPROC lpfnWndProc;
	int cbClsExtra, cbWndExtra;
	HINSTANCE hInstance;
	HICON hIcon;
	HCURSOR hCursor;
	HBRUSH hbrBackground;
	LPCWSTR lpszMenuName, lpszClassName;
	HICON hIconSm;
} WNDCLASSEXW;
#define WS_OVERLAPPEDWINDOW 0x00CF0000L
#define WS_POPUP 0x80000000L
#define WS_CAPTION 0x00C00000L
#define WS_EX_TOPMOST 0x00000008L
#define CS_VREDRAW 0x0001
#define CS_HREDRAW 0x0002
#define CS_CLASSDC 0x0040
#define ENUM_CURRENT_SETTINGS ((DWORD)-1)
#define WM_CREATE 0x0001
#define WM_DESTROY 0x0002
#define WM_PAINT 0x000F
#define WM_ERASEBKGND 0x0014
#define GWL_STYLE (-16)
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define SWP_NOMOVE 0x0002
#define SWP_NOREDRAW 0x0008
#define SWP_NOACTIVATE 0x0010
#define SWP_SHOWWINDOW 0x0040
#define SWP_NOOWNERZORDER 0x0200
#define HWND_NOTOPMOST ((HWND)-2)
#define SW_RESTORE 9
#define FORMAT_MESSAGE_ALLOCATE_BUFFER 0x0100
#define FORMAT_MESSAGE_IGNORE_INSERTS 0x0200
#define FORMAT_MESSAGE_FROM_SYSTEM 0x1000
#define LANG_NEUTRAL 0x00
#define SUBLANG_DEFAULT 0x01
#define MAKELANGID(primary, sub) ((((WORD)(sub)) << 10) | (WORD)(primary))
#define MB_OK 0x0000L
#define MB_ICONINFORMATION 0x0040L
#define BLACKNESS ((DWORD)0x00000042)
#define MAKEINTRESOURCEA(id) ((LPSTR)(ULONG_PTR)(WORD)(id))
#define IDI_APPLICATION MAKEINTRESOURCEA(32512)
#define IDC_ARROW MAKEINTRESOURCEA(32512)
extern "C" {
__declspec(dllimport) HMODULE WINAPI GetModuleHandleA(LPCSTR);
__declspec(dllimport) HICON WINAPI LoadIconA(HINSTANCE, LPCSTR);
__declspec(dllimport) HCURSOR WINAPI LoadCursorA(HINSTANCE, LPCSTR);
__declspec(dllimport) ATOM WINAPI RegisterClassExW(const WNDCLASSEXW *);
__declspec(dllimport) HWND WINAPI CreateWindowExW(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
__declspec(dllimport) BOOL WINAPI DestroyWindow(HWND);
__declspec(dllimport) LRESULT WINAPI DefWindowProcW(HWND, UINT, WPARAM, LPARAM);
__declspec(dllimport) HWND WINAPI GetDesktopWindow();
__declspec(dllimport) int WINAPI GetSystemMetrics(int);
__declspec(dllimport) BOOL WINAPI SetWindowPos(HWND, HWND, int, int, int, int, UINT);
__declspec(dllimport) BOOL WINAPI ShowWindow(HWND, int);
__declspec(dllimport) LONG WINAPI GetWindowLongW(HWND, int);
__declspec(dllimport) LONG WINAPI SetWindowLongW(HWND, int, LONG);
__declspec(dllimport) HDC WINAPI BeginPaint(HWND, PAINTSTRUCT *);
__declspec(dllimport) BOOL WINAPI EndPaint(HWND, const PAINTSTRUCT *);
__declspec(dllimport) HDC WINAPI GetDC(HWND);
__declspec(dllimport) int WINAPI ReleaseDC(HWND, HDC);
__declspec(dllimport) BOOL WINAPI GetClientRect(HWND, RECT *);
__declspec(dllimport) BOOL WINAPI PatBlt(HDC, int, int, int, int, DWORD);
__declspec(dllimport) LRESULT WINAPI SendMessageA(HWND, UINT, WPARAM, LPARAM);
__declspec(dllimport) BOOL WINAPI PostMessageA(HWND, UINT, WPARAM, LPARAM);
__declspec(dllimport) BOOL WINAPI EnumDisplaySettingsA(LPCSTR, DWORD, DEVMODEA *);
__declspec(dllimport) BOOL WINAPI GetWindowRect(HWND, RECT *);
__declspec(dllimport) BOOL WINAPI SetForegroundWindow(HWND);
__declspec(dllimport) HWND WINAPI SetFocus(HWND);
__declspec(dllimport) DWORD WINAPI FormatMessageA(DWORD, const void *, DWORD, DWORD, LPSTR, DWORD, va_list *);
__declspec(dllimport) int WINAPI MessageBoxA(HWND, LPCSTR, LPCSTR, UINT);
__declspec(dllimport) HANDLE WINAPI LocalFree(HANDLE);
}
