
#include <Windows.h>
#include <atomic>

#include "hooks.h"
#include "logger.h"
#include "renderer.h"

#pragma comment(lib, "User32.lib")

namespace DIMOD
{
    std::atomic<bool> running{ true };
    std::atomic<bool> menuOpen{ false };

    // Mendeteksi input keyboard secara berkala.
    DWORD WINAPI RuntimeThread(LPVOID)
    {
        Log("Runtime thread started.");

        if (!InitializeHooks())
        {
            Log("WARNING: Runtime continuing without hooks.");
        }
        else
        {
            if (!InitializeDamageHook())
            {
                Log("WARNING: TakeDamage hook installation failed.");
            }

            if (!InitializeStaminaHook())
            {
                Log("WARNING: Stamina hook installation failed.");
            }

            if (!InitializeFlashlightHook())
            {
                Log("WARNING: Flashlight hook installation failed.");
            }

            if (!InitializeRendererDiscovery())
            {
                Log("WARNING: DirectX 11 discovery failed.");
            }

            if (!InitializeSpawnerQueryMonitor())
            {
                Log("WARNING: Spawner query monitor could not be started.");
            }
        }     

        bool previousF1State = false;

        while (running.load())
        {
            const bool currentF1State =
                (GetAsyncKeyState(VK_F1) & 0x8000) != 0;

            // Hanya merespons saat F1 baru ditekan.
            if (currentF1State && !previousF1State)
            {
                const bool newState = !menuOpen.load();

                menuOpen.store(newState);

                Log(
                    newState
                    ? "Mod menu state: OPEN"
                    : "Mod menu state: CLOSED"
                );
            }

            previousF1State = currentF1State;

            Sleep(10);
        }

        Log("Runtime thread stopped.");

        return 0;
    }
}

// Informasi versi DIMOD.
extern "C" __declspec(dllexport)
int DIMOD_GetVersion() noexcept
{
    return 1;
}

// Inisialisasi internal.
extern "C" __declspec(dllexport)
void DIMOD_Initialize()
{
    DIMOD::Log("DIMOD runtime initialized.");

    HANDLE thread = CreateThread(
        nullptr,
        0,
        DIMOD::RuntimeThread,
        nullptr,
        0,
        nullptr
    );

    if (thread)
    {
        CloseHandle(thread);
        DIMOD::Log("Runtime thread created successfully.");
    }
    else
    {
        DIMOD::Log("ERROR: Failed to create runtime thread.");
    }
}

// Entry point Ultimate ASI Loader.
extern "C" __declspec(dllexport)
void InitializeASI()
{
    DIMOD::Log("Ultimate ASI Loader detected DIMOD.");

    DIMOD_Initialize();
}

// DllMain harus tetap minimal.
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
    else if (reason == DLL_PROCESS_DETACH)
    {
        DIMOD::running.store(false);
    }

    return TRUE;
}
