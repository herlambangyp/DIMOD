
#include <Windows.h>
#include <MinHook.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <intrin.h>

#include "hooks.h"
#include "logger.h"

namespace DIMOD
{
    using TakeDamageFn = void(__fastcall*)(
        void* self,
        const void* damageInfo
    );

    static TakeDamageFn originalTakeDamage = nullptr;
    static std::atomic<unsigned int> damageCallCount{ 0 };

    // --------------------------------------------------
    // Caller module lookup
    // --------------------------------------------------

    static bool GetCallerModuleInfo(
        uintptr_t address,
        char* moduleName,
        size_t moduleNameSize,
        uintptr_t& moduleBase
    )
    {
        HMODULE module = nullptr;

        if (!GetModuleHandleExA(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCSTR>(address),
            &module
        ))
        {
            return false;
        }

        char path[MAX_PATH]{};

        if (!GetModuleFileNameA(module, path, MAX_PATH))
            return false;

        const char* name = strrchr(path, '\\\\');

        name = name ? name + 1 : path;

        if (strcpy_s(moduleName, moduleNameSize, name) != 0)
            return false;

        moduleBase = reinterpret_cast<uintptr_t>(module);

        return true;
    }

    // --------------------------------------------------
    // TakeDamage observation hook
    // --------------------------------------------------

    static void __fastcall HookedTakeDamage(
        void* self,
        const void* damageInfo
    )
    {
        const unsigned int count =
            damageCallCount.fetch_add(1) + 1;

        // Batasi log agar tidak membanjiri file.
        if (count <= 30)
        {
            const uintptr_t returnAddress =
                reinterpret_cast<uintptr_t>(_ReturnAddress());

            char moduleName[MAX_PATH] = "Unknown";
            uintptr_t moduleBase = 0;

            char message[512]{};

            if (GetCallerModuleInfo(
                returnAddress,
                moduleName,
                sizeof(moduleName),
                moduleBase
            ))
            {
                const uintptr_t callerRVA =
                    returnAddress - moduleBase;

                sprintf_s(
                    message,
                    "TakeDamage #%u | this: %p | damageInfo: %p | caller: %p | module: %s | RVA: %llX",
                    count,
                    self,
                    damageInfo,
                    reinterpret_cast<void*>(returnAddress),
                    moduleName,
                    static_cast<unsigned long long>(callerRVA)
                );
            }
            else
            {
                sprintf_s(
                    message,
                    "TakeDamage #%u | this: %p | damageInfo: %p | caller: %p | module: Unknown",
                    count,
                    self,
                    damageInfo,
                    reinterpret_cast<void*>(returnAddress)
                );
            }

            Log(message);
        }

        // Selalu teruskan damage ke fungsi asli.
        originalTakeDamage(self, damageInfo);
    }

    // --------------------------------------------------
    // MinHook initialization
    // --------------------------------------------------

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

    // --------------------------------------------------
    // TakeDamage hook installation
    // --------------------------------------------------

    bool InitializeDamageHook()
    {
        Log("Starting TakeDamage hook discovery.");

        HMODULE engine = nullptr;

        // Beri waktu engine DLL untuk dimuat.
        for (int i = 0; i < 50; ++i)
        {
            engine = GetModuleHandleW(
                L"engine_x64_rwdi.dll"
            );

            if (engine)
                break;

            Sleep(100);
        }

        if (!engine)
        {
            Log("ERROR: engine_x64_rwdi.dll not found.");
            return false;
        }

        constexpr uintptr_t TAKE_DAMAGE_RVA = 0x131890;

        void* rvaAddress = reinterpret_cast<void*>(
            reinterpret_cast<uintptr_t>(engine) +
            TAKE_DAMAGE_RVA
        );

        constexpr char EXPORT_NAME[] =
            "?TakeDamage@IControlObject@@UEAAXAEBUSDamageInfo@@@Z";

        FARPROC exportedAddress = GetProcAddress(
            engine,
            EXPORT_NAME
        );

        if (!exportedAddress)
        {
            Log("ERROR: TakeDamage export not found.");
            return false;
        }

        char message[256]{};

        sprintf_s(
            message,
            "TakeDamage RVA address: %p | Export address: %p",
            rvaAddress,
            reinterpret_cast<void*>(exportedAddress)
        );

        Log(message);

        // Pastikan RVA dan export menunjuk fungsi yang sama.
        if (reinterpret_cast<void*>(exportedAddress) != rvaAddress)
        {
            Log("ERROR: TakeDamage address validation failed.");
            return false;
        }

        MH_STATUS status = MH_CreateHook(
            rvaAddress,
            &HookedTakeDamage,
            reinterpret_cast<void**>(&originalTakeDamage)
        );

        if (status != MH_OK)
        {
            Log(
                "ERROR: TakeDamage hook creation failed. Status: " +
                std::to_string(static_cast<int>(status))
            );

            return false;
        }

        status = MH_EnableHook(rvaAddress);

        if (status != MH_OK)
        {
            Log(
                "ERROR: TakeDamage hook enabling failed. Status: " +
                std::to_string(static_cast<int>(status))
            );

            MH_RemoveHook(rvaAddress);
            originalTakeDamage = nullptr;

            return false;
        }

        Log("TakeDamage observation hook installed successfully.");

        return true;
    }

    // --------------------------------------------------
    // Shutdown
    // --------------------------------------------------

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
