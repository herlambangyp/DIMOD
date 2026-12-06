
#include <Windows.h>

// Fungsi sederhana untuk menguji apakah DLL berhasil dimuat
extern "C" __declspec(dllexport)
int DIMOD_GetVersion() noexcept
{
    return 1;
}

// Entry point DLL
BOOL APIENTRY DllMain(
    HMODULE hModule,
    DWORD reason,
    LPVOID reserved
)
{
    switch (reason)
    {
    case DLL_PROCESS_ATTACH:
        DisableThreadLibraryCalls(hModule);
        break;

    case DLL_PROCESS_DETACH:
        break;
    }

    return TRUE;
}
