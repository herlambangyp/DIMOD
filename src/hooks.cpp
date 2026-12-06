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

    using GetPlayerControlObjectFn = void*(__fastcall*)(void* self);

    static TakeDamageFn originalTakeDamage = nullptr;
    static std::atomic<unsigned int> damageCallCount{ 0 };
    static std::atomic<unsigned int> blockedDamageCount{ 0 };
    static std::atomic<unsigned int> resolverTraceStage{ 0 };
    static std::atomic<unsigned int> resolverCompareCount{ 0 };
    static std::atomic<bool> playerCandidateLogged{ false };

    static std::atomic<bool> godModeEnabled{ false };

    void SetGodModeEnabled(bool enabled)
    {
        godModeEnabled.store(enabled, std::memory_order_relaxed);
        Log(enabled ? "God Mode enabled." : "God Mode disabled.");
    }

    bool IsGodModeEnabled()
    {
        return godModeEnabled.load(std::memory_order_relaxed);
    }

    // --------------------------------------------------
    // Safe memory access helpers
    // --------------------------------------------------

    static bool IsReadableAddress(uintptr_t address, size_t size)
    {
        if (address == 0 || size == 0)
            return false;

        MEMORY_BASIC_INFORMATION info{};

        if (VirtualQuery(
            reinterpret_cast<const void*>(address),
            &info,
            sizeof(info)
        ) != sizeof(info))
        {
            return false;
        }

        if (info.State != MEM_COMMIT ||
            (info.Protect & PAGE_GUARD) != 0 ||
            (info.Protect & 0xff) == PAGE_NOACCESS)
        {
            return false;
        }

        const uintptr_t regionStart =
            reinterpret_cast<uintptr_t>(info.BaseAddress);

        const uintptr_t regionEnd =
            regionStart + info.RegionSize;

        return address >= regionStart &&
            address <= regionEnd &&
            size <= regionEnd - address;
    }

    static void* SafeReadPointer(uintptr_t address)
    {
        if (!IsReadableAddress(address, sizeof(void*)))
            return nullptr;

        __try
        {
            return *reinterpret_cast<void**>(address);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return nullptr;
        }
    }

    static bool IsExecutableAddress(const void* address)
    {
        if (!address)
            return false;

        MEMORY_BASIC_INFORMATION info{};

        if (VirtualQuery(address, &info, sizeof(info)) != sizeof(info))
            return false;

        if (info.State != MEM_COMMIT ||
            (info.Protect & PAGE_GUARD) != 0)
        {
            return false;
        }

        const DWORD protection = info.Protect & 0xff;

        return protection == PAGE_EXECUTE ||
            protection == PAGE_EXECUTE_READ ||
            protection == PAGE_EXECUTE_READWRITE ||
            protection == PAGE_EXECUTE_WRITECOPY;
    }

    // Keep SEH in a small function without C++ objects that need unwinding.
    static void* SafeCallGetControlObject(
        GetPlayerControlObjectFn function,
        void* playerObject,
        bool* exceptionOccurred
    )
    {
        __try
        {
            return function(playerObject);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            *exceptionOccurred = true;
            return nullptr;
        }
    }

    // --------------------------------------------------
    // Resolve the local player's IControlObject.
    //
    // The pointer chain and virtual method offset are based
    // on the exported gamedll_x64_rwdi.dll analysis.
    // --------------------------------------------------

    static void TraceResolverFailure(unsigned int stage, const char* message)
    {
        unsigned int expected = 0;
        if (resolverTraceStage.compare_exchange_strong(expected, stage))
            Log(std::string("God Mode player lookup: ") + message);
    }

    static void* GetLocalPlayerControlObject()
    {
        HMODULE gameDll = GetModuleHandleW(
            L"gamedll_x64_rwdi.dll"
        );

        if (!gameDll) { TraceResolverFailure(1, "game DLL not loaded"); return nullptr; }

        constexpr uintptr_t GAME_SINGLETON_RVA = 0x127C2A8;
        constexpr uintptr_t PLAYER_MANAGER_OFFSET = 0x4A0;
        constexpr uintptr_t PLAYER_CONTEXT_OFFSET = 0xC0;
        constexpr uintptr_t PLAYER_CONTEXT_READY_OFFSET = 0x60;
        constexpr uintptr_t PLAYER_OBJECT_OFFSET = 0x68;
        constexpr size_t GET_CONTROL_OBJECT_VTABLE_OFFSET = 0x5C0;

        const uintptr_t gameSingletonAddress =
            reinterpret_cast<uintptr_t>(gameDll) +
            GAME_SINGLETON_RVA;

        void* game = SafeReadPointer(gameSingletonAddress);
        if (!game) { TraceResolverFailure(2, "global game pointer is null/unreadable"); return nullptr; }

        void* playerManager = SafeReadPointer(
            reinterpret_cast<uintptr_t>(game) +
            PLAYER_MANAGER_OFFSET
        );

        if (!playerManager) { TraceResolverFailure(3, "player manager at +0x4A0 is null"); return nullptr; }

        void* playerContext = SafeReadPointer(
            reinterpret_cast<uintptr_t>(playerManager) +
            PLAYER_CONTEXT_OFFSET
        );

        if (!playerContext) { TraceResolverFailure(4, "player context at +0xC0 is null"); return nullptr; }

        // The game checks both fields before using the player object.
        void* contextReady = SafeReadPointer(
            reinterpret_cast<uintptr_t>(playerContext) +
            PLAYER_CONTEXT_READY_OFFSET
        );

        if (!contextReady) { TraceResolverFailure(5, "player context +0x60 is null"); return nullptr; }

        void* playerObject = SafeReadPointer(
            reinterpret_cast<uintptr_t>(playerContext) +
            PLAYER_OBJECT_OFFSET
        );

        if (!playerObject) { TraceResolverFailure(6, "player object at context +0x68 is null"); return nullptr; }

        void* vtable = SafeReadPointer(
            reinterpret_cast<uintptr_t>(playerObject)
        );

        if (!vtable) { TraceResolverFailure(7, "player object vtable is null"); return nullptr; }

        void* method = SafeReadPointer(
            reinterpret_cast<uintptr_t>(vtable) +
            GET_CONTROL_OBJECT_VTABLE_OFFSET
        );

        if (!IsExecutableAddress(method)) { TraceResolverFailure(8, "virtual method at vtable +0x5C0 is not executable"); return nullptr; }

        auto getControlObject =
            reinterpret_cast<GetPlayerControlObjectFn>(method);

        {
            char message[512]{};
            sprintf_s(
                message,
                "God Mode resolver trace | game: %p | manager: %p | context: %p | ready: %p | player object: %p | vtable: %p | method: %p",
                game,
                playerManager,
                playerContext,
                contextReady,
                playerObject,
                vtable,
                method
            );
            Log(message);
        }

        bool callException = false;
        void* controlObject = SafeCallGetControlObject(
            getControlObject,
            playerObject,
            &callException
        );

        if (callException)
        {
            TraceResolverFailure(11, "exception while calling player virtual method");
            return nullptr;
        }

        if (!controlObject)
        {
            TraceResolverFailure(9, "virtual method +0x5C0 returned null");

            // The game's own Player1Health check compares TakeDamage's
            // target against the +0x5C0 method result. In the observed
            // runtime trace, the player target was exactly playerObject+0x18.
            // Use this as an experimental fallback while validating in-game.
            void* candidate = reinterpret_cast<void*>(
                reinterpret_cast<uintptr_t>(playerObject) + 0x18
            );

            bool expected = false;
            if (playerCandidateLogged.compare_exchange_strong(expected, true))
            {
                char message[192]{};
                sprintf_s(
                    message,
                    "God Mode experimental player candidate | player object: %p | candidate (+0x18): %p",
                    playerObject,
                    candidate
                );
                Log(message);
            }

            return candidate;
        }

        unsigned int expected = 0;
        if (resolverTraceStage.compare_exchange_strong(expected, 10))
        {
            char message[192]{};
            sprintf_s(message, "God Mode player lookup succeeded | player object: %p | control object: %p", playerObject, controlObject);
            Log(message);
        }

        return controlObject;
    }

    // --------------------------------------------------
    // TakeDamage hook
    // --------------------------------------------------

    static void __fastcall HookedTakeDamage(
        void* self,
        const void* damageInfo
    )
    {
        // Experimental selective mode: resolve the local player's
        // control object and block only matching TakeDamage targets.
        if (godModeEnabled.load(std::memory_order_relaxed))
        {
            void* localPlayer = GetLocalPlayerControlObject();
            const unsigned int compare = resolverCompareCount.fetch_add(1);

            if (compare < 20)
            {
                char message[192]{};
                sprintf_s(
                    message,
                    "God Mode compare #%u | damage target: %p | resolved player: %p",
                    compare + 1,
                    self,
                    localPlayer
                );
                Log(message);
            }

            if (localPlayer && self == localPlayer)
            {
                const unsigned int blocked =
                    blockedDamageCount.fetch_add(1) + 1;

                if (blocked <= 20)
                {
                    char message[192]{};
                    sprintf_s(
                        message,
                        "God Mode blocked player damage #%u | player: %p",
                        blocked,
                        self
                    );
                    Log(message);
                }

                return;
            }
        }

        const unsigned int count =
            damageCallCount.fetch_add(1) + 1;

        // Keep the existing observation log for initial diagnostics.
        if (count <= 30)
        {
            const uintptr_t returnAddress =
                reinterpret_cast<uintptr_t>(_ReturnAddress());

            HMODULE callerModule = nullptr;
            char moduleName[MAX_PATH] = "Unknown";
            uintptr_t moduleBase = 0;

            if (GetModuleHandleExA(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCSTR>(returnAddress),
                &callerModule
            ))
            {
                char path[MAX_PATH]{};

                if (GetModuleFileNameA(callerModule, path, MAX_PATH))
                {
                    const char* name = strrchr(path, '\\');
                    name = name ? name + 1 : path;

                    strcpy_s(moduleName, MAX_PATH, name);
                    moduleBase = reinterpret_cast<uintptr_t>(callerModule);
                }
            }

            char message[512]{};

            if (moduleBase != 0)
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

        for (int i = 0; i < 50; ++i)
        {
            engine = GetModuleHandleW(L"engine_x64_rwdi.dll");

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

        Log("TakeDamage hook installed successfully.");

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
