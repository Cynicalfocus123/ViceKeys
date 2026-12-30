// Loads the DLLs given as arguments and waits 10 seconds. GPL-3.0.
#include <windows.h>
#include <cstdio>
int main(int c, char** v) { for (int i = 1; i < c; i++) if (!LoadLibraryA(v[i])) printf("can't load %s: %lu\n", v[i], GetLastError()); Sleep(10000); }
