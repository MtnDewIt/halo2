#pragma once
extern "C" {
int isalpha(int);
__declspec(dllimport) int isalnum(int);
__declspec(dllimport) int isdigit(int);
int isspace(int);
int isupper(int);
int islower(int);
int isxdigit(int);
__declspec(dllimport) int isprint(int);
int toupper(int);
int tolower(int);
}
