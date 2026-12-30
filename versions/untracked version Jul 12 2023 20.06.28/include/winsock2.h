#pragma once
#include <windows.h>
typedef size_t SOCKET;
struct in_addr
{
	union
	{
		unsigned char bytes[4];
		unsigned long S_addr;
	} S_un;
};
#define s_addr S_un.S_addr
struct sockaddr { unsigned short sa_family; char sa_data[14]; };
struct sockaddr_in { short sin_family; unsigned short sin_port; in_addr sin_addr; char sin_zero[8]; };
