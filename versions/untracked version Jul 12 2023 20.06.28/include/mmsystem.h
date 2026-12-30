#pragma once
#include <windows.h>
extern "C" __declspec(dllimport) DWORD WINAPI timeGetTime();
extern "C" __declspec(dllimport) unsigned int WINAPI timeBeginPeriod(unsigned int period);
extern "C" __declspec(dllimport) unsigned int WINAPI timeEndPeriod(unsigned int period);
