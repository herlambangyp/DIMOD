
#include <Windows.h>
#include "logger.h"

extern "C" __declspec(dllexport)
int DIMOD_GetVersion() noexcept
{
    return 1;
}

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
        DIMOD::Log("DIMOD DLL attached.");
        break;

    case DLL_PROCESS_DETACH:
        break;
    }

    return TRUE;
}
