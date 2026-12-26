#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#include "PluginInterface.h"
#include <iostream>
#include <windows.h>
int wmain(int argc, wchar_t **argv) {
    if (argc != 2) {
        std::cerr << "Usage: dll_smoke.exe path-to-dll\n";
        return 2;
    }
    auto dll = LoadLibraryW(argv[1]);
    if (!dll) {
        std::cerr << "LoadLibrary failed: " << GetLastError() << '\n';
        return 1;
    }
    const char *names[] = {"setInfo", "getName", "getFuncsArray", "beNotified", "messageProc", "isUnicode"};
    for (auto name : names)
        if (!GetProcAddress(dll, name)) {
            std::cerr << "Missing export " << name << '\n';
            return 1;
        }
    auto getName = reinterpret_cast<PFUNCGETNAME>(GetProcAddress(dll, "getName"));
    auto getFuncs = reinterpret_cast<PFUNCGETFUNCSARRAY>(GetProcAddress(dll, "getFuncsArray"));
    auto isUnicode = reinterpret_cast<BOOL(__cdecl *)()>(GetProcAddress(dll, "isUnicode"));
    int count = 0;
    auto commands = getFuncs(&count);
    if (count != 9 || !commands || !isUnicode() || lstrcmpW(getName(), L"Dictionary Search")) {
        std::cerr << "ABI checks failed\n";
        return 1;
    }
    for (int i = 0; i < count; i++)
        if (!commands[i]._pFunc || !commands[i]._itemName[0]) {
            std::cerr << "Command layout invalid\n";
            return 1;
        }
    FreeLibrary(dll);
    std::cout << "PASS Windows DLL load/unload, 6 exports, Unicode ABI, 9 command records\n";
    return 0;
}
