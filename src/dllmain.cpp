
#include <Windows.h>
#include "logger.h"

extern "C" __declspec(dllexport)
int DIMOD_GetVersion() noexcept
{
    return 1;
}

extern "C" __declspec(dllexport)
void DIMOD_Initialize()
{
    DIMOD::Log("DIMOD runtime initialized.");
}

BOOL APIENTRY DllMain(
    HMODULE hModule,
    DWORD reason,
    LPVOID reserved
)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        DisableThreadLibraryCalls(hModule);
    }

    return TRUE;
}
