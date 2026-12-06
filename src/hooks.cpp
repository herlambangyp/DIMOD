
#include <Windows.h>
#include <MinHook.h>

#include "hooks.h"
#include "logger.h"

namespace DIMOD
{
    bool InitializeHooks()
    {
        MH_STATUS status = MH_Initialize();

        if (status == MH_OK)
        {
            Log("MinHook initialized successfully.");
            return true;
        }

        if (status == MH_ERROR_ALREADY_INITIALIZED)
        {
            Log("MinHook was already initialized.");
            return true;
        }

        Log(
            "ERROR: MinHook initialization failed. Status: " +
            std::to_string(static_cast<int>(status))
        );

        return false;
    }

    void ShutdownHooks()
    {
        MH_STATUS status = MH_Uninitialize();

        if (status == MH_OK)
        {
            Log("MinHook uninitialized successfully.");
        }
        else
        {
            Log(
                "WARNING: MinHook shutdown status: " +
                std::to_string(static_cast<int>(status))
            );
        }
    }
}
