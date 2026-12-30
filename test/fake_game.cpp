// Loads the DLLs given as arguments and waits. GPL-3.0.
#include <windows.h>
#include <cstdio>
#include <cstdlib>
int main(int c, char** v) {
    for (int i = 1; i < c; i++) {
        printf("loading %s\n", v[i]); fflush(stdout);
        if (!LoadLibraryA(v[i])) printf("can't load %s: %lu\n", v[i], GetLastError()), fflush(stdout);
    }
    const char* wait = getenv("FAKE_WAIT");
    Sleep(wait && *wait ? DWORD(atoi(wait)) : 10000);
    printf("fake game exiting\n"); fflush(stdout);
    return 0;
}
