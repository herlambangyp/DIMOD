#include <Windows.h>
#include <MinHook.h>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>

#include "hooks.h"
#include "logger.h"

namespace DIMOD
{
    using TakeDamageFn = void(__fastcall*)(
        void* self,
        const void* damageInfo
    );

    using StaminaDrainFn = void(__fastcall*)(
        void* self,
        float amount,
        char flags
    );

    using FlashlightUpdateFn = void(__fastcall*)(
        void* self,
        float deltaTime
    );

    static TakeDamageFn originalTakeDamage = nullptr;
    static StaminaDrainFn originalStaminaDrain = nullptr;
    static FlashlightUpdateFn originalFlashlightUpdate = nullptr;

    static std::atomic<unsigned int> resolverTraceStage{ 0 };
    static std::atomic<bool> godModeEnabled{ false };
    static std::atomic<bool> infiniteStaminaEnabled{ false };
    static std::atomic<bool> infiniteFlashlightEnabled{ false };
    static std::atomic<bool> flashlightMatchLogged{ false };

    void SetGodModeEnabled(bool enabled)
    {
        godModeEnabled.store(enabled, std::memory_order_relaxed);
        Log(enabled ? "God Mode enabled." : "God Mode disabled.");
    }

    bool IsGodModeEnabled()
    {
        return godModeEnabled.load(std::memory_order_relaxed);
    }

    void SetInfiniteStaminaEnabled(bool enabled)
    {
        infiniteStaminaEnabled.store(enabled, std::memory_order_relaxed);
        Log(enabled ? "Infinite Stamina enabled." : "Infinite Stamina disabled.");
    }

    bool IsInfiniteStaminaEnabled()
    {
        return infiniteStaminaEnabled.load(std::memory_order_relaxed);
    }

    void SetInfiniteFlashlightEnabled(bool enabled)
    {
        infiniteFlashlightEnabled.store(enabled, std::memory_order_relaxed);
        Log(enabled ? "Infinite Flashlight enabled." : "Infinite Flashlight disabled.");
    }

    bool IsInfiniteFlashlightEnabled()
    {
        return infiniteFlashlightEnabled.load(std::memory_order_relaxed);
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

    static bool SafeReadByte(uintptr_t address, uint8_t& value)
    {
        if (!IsReadableAddress(address, sizeof(uint8_t)))
            return false;

        __try
        {
            value = *reinterpret_cast<uint8_t*>(address);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    static bool SafeReadFloat(uintptr_t address, float& value)
    {
        if (!IsReadableAddress(address, sizeof(float)))
            return false;

        __try
        {
            value = *reinterpret_cast<float*>(address);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    static bool SafeWriteFloat(uintptr_t address, float value)
    {
        if (!IsReadableAddress(address, sizeof(float)))
            return false;

        __try
        {
            *reinterpret_cast<float*>(address) = value;
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }



    // --------------------------------------------------
    // Object Manager query monitor (read-only instrumentation)
    // --------------------------------------------------

    struct ObjectManagerQueryResult
    {
        uintptr_t* entries;
        uint64_t packedMetadata;
    };

    using ObjectManagerQueryFn = void(__fastcall*)(
        void* manager,
        ObjectManagerQueryResult* result,
        void* level,
        const void* rtti,
        uint64_t flags
    );

    static ObjectManagerQueryFn originalObjectManagerQuery = nullptr;
    static void* objectManagerQueryTarget = nullptr;
    static std::atomic<bool> spawnerQueryMonitorStarted{ false };
    static std::atomic<unsigned int> objectManagerQueryCount{ 0 };

    static bool SafeReadUInt64(uintptr_t address, uint64_t& value)
    {
        if (!IsReadableAddress(address, sizeof(uint64_t)))
            return false;

        __try
        {
            value = *reinterpret_cast<uint64_t*>(address);
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return false;
        }
    }

    static bool IsExecutableAddress(uintptr_t address)
    {
        if (!IsReadableAddress(address, 1))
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

        const DWORD protection = info.Protect & 0xff;
        return protection == PAGE_EXECUTE ||
            protection == PAGE_EXECUTE_READ ||
            protection == PAGE_EXECUTE_READWRITE ||
            protection == PAGE_EXECUTE_WRITECOPY;
    }

    static void TraceObjectManagerQuery(
        ObjectManagerQueryResult* result,
        void* level,
        const void* rtti,
        uint64_t flags)
    {
        if (!result)
            return;

        HMODULE gameDll = GetModuleHandleW(L"gamedll_x64_rwdi.dll");
        if (!gameDll)
            return;

        const uintptr_t moduleBase =
            reinterpret_cast<uintptr_t>(gameDll);

        const uintptr_t baseRtti =
            moduleBase + 0x127F630;

        const uintptr_t spawnPointRtti =
            moduleBase + 0x12803C0;

        const uintptr_t spawnerVtable =
            moduleBase + 0xCC22B8;

        const uintptr_t requestedRtti =
            reinterpret_cast<uintptr_t>(rtti);

        const bool isBaseQuery = requestedRtti == baseRtti;
        const bool isSpawnPointQuery = requestedRtti == spawnPointRtti;

        // Record all calls to this Object Manager query function, not only
        // the two RTTI types known from static analysis. Keep logging bounded.
        const unsigned int sequence =
            objectManagerQueryCount.fetch_add(1, std::memory_order_relaxed) + 1;

        if (sequence > 512)
            return;

        const uintptr_t descriptorAddress =
            reinterpret_cast<uintptr_t>(result);

        void* entriesPointer = SafeReadPointer(descriptorAddress);
        uint64_t packedMetadata = 0;

        if (!SafeReadUInt64(
            descriptorAddress + sizeof(uintptr_t),
            packedMetadata))
        {
            Log("Spawner monitor: query result metadata unreadable.");
            return;
        }

        const uint32_t count =
            static_cast<uint32_t>(packedMetadata & 0xffffffffULL);

        char line[512]{};
        sprintf_s(
            line,
            "ObjectManager query #%u | type=%s | manager-result=%p | level=%p | RTTI=%p | flags=0x%llX | entries=%p | count=%u | metadata-high=0x%08X",
            sequence,
            isBaseQuery ? "AISpawnBoxDirectional-base" :
                (isSpawnPointQuery ? "SpawnPoint" : "Other"),
            result,
            level,
            rtti,
            static_cast<unsigned long long>(flags),
            entriesPointer,
            count,
            static_cast<unsigned int>(packedMetadata >> 32)
        );
        Log(line);

        // Unknown RTTI queries are logged for discovery only. Their result
        // entries are not inspected until their type/layout is established.
        if (!isBaseQuery && !isSpawnPointQuery)
            return;

        if (count == 0)
            return;

        if (!entriesPointer || count > 4096)
        {
            Log("Spawner monitor: result count/pointer rejected; no entries inspected.");
            return;
        }

        const uintptr_t entriesAddress =
            reinterpret_cast<uintptr_t>(entriesPointer);

        unsigned int matchingSpawners = 0;
        const uint32_t inspectCount = count < 64 ? count : 64;

        for (uint32_t i = 0; i < inspectCount; ++i)
        {
            void* entryPointer = SafeReadPointer(
                entriesAddress + static_cast<uintptr_t>(i) * sizeof(uintptr_t)
            );

            const uintptr_t entry =
                reinterpret_cast<uintptr_t>(entryPointer);

            if (entry == 0 || entry < 0x10)
            {
                if (i < 8)
                {
                    sprintf_s(
                        line,
                        "  result[%u] = null/invalid (%p)",
                        i,
                        entryPointer
                    );
                    Log(line);
                }
                continue;
            }

            const uintptr_t objectAddress = entry - 0x10;
            void* vtable = SafeReadPointer(objectAddress);
            const uintptr_t vtableAddress =
                reinterpret_cast<uintptr_t>(vtable);

            if (vtableAddress == spawnerVtable)
            {
                ++matchingSpawners;
                sprintf_s(
                    line,
                    "  *** AISpawnBoxDirectional MATCH *** result[%u] entry=%p object=%p vtable=%p",
                    i,
                    entryPointer,
                    reinterpret_cast<void*>(objectAddress),
                    vtable
                );
                Log(line);
            }
            else if (i < 8)
            {
                sprintf_s(
                    line,
                    "  result[%u] entry=%p object=%p vtable=%p",
                    i,
                    entryPointer,
                    reinterpret_cast<void*>(objectAddress),
                    vtable
                );
                Log(line);
            }
        }

        if (count > inspectCount)
        {
            sprintf_s(
                line,
                "  Additional entries omitted: %u",
                count - inspectCount
            );
            Log(line);
        }

        sprintf_s(
            line,
            "  Spawner vtable matches in inspected entries: %u",
            matchingSpawners
        );
        Log(line);
    }

    static void __fastcall HookedObjectManagerQuery(
        void* manager,
        ObjectManagerQueryResult* result,
        void* level,
        const void* rtti,
        uint64_t flags)
    {
        // Preserve the game's original query and let the caller retain
        // responsibility for freeing the returned array.
        originalObjectManagerQuery(
            manager,
            result,
            level,
            rtti,
            flags
        );

        TraceObjectManagerQuery(
            result,
            level,
            rtti,
            flags
        );
    }

    static DWORD WINAPI SpawnerQueryMonitorThread(LPVOID)
    {
        Log("Spawner query monitor: waiting for Object Manager.");

        for (unsigned int attempt = 0; attempt < 1200; ++attempt)
        {
            HMODULE gameDll =
                GetModuleHandleW(L"gamedll_x64_rwdi.dll");

            if (gameDll)
            {
                const uintptr_t moduleBase =
                    reinterpret_cast<uintptr_t>(gameDll);

                void* manager = SafeReadPointer(
                    moduleBase + 0x127B388
                );

                if (manager)
                {
                    void* managerVtable = SafeReadPointer(
                        reinterpret_cast<uintptr_t>(manager)
                    );

                    if (managerVtable)
                    {
                        void* queryTarget = SafeReadPointer(
                            reinterpret_cast<uintptr_t>(managerVtable) + 0x90
                        );

                        const uintptr_t targetAddress =
                            reinterpret_cast<uintptr_t>(queryTarget);

                        if (queryTarget && IsExecutableAddress(targetAddress))
                        {
                            char line[256]{};
                            sprintf_s(
                                line,
                                "Spawner query monitor: manager=%p vtable=%p query(+0x90)=%p",
                                manager,
                                managerVtable,
                                queryTarget
                            );
                            Log(line);

                            MH_STATUS status = MH_CreateHook(
                                queryTarget,
                                &HookedObjectManagerQuery,
                                reinterpret_cast<void**>(
                                    &originalObjectManagerQuery
                                )
                            );

                            if (status != MH_OK)
                            {
                                Log(
                                    "ERROR: Object Manager query hook creation failed. Status: " +
                                    std::to_string(static_cast<int>(status))
                                );
                                return 0;
                            }

                            objectManagerQueryTarget = queryTarget;

                            status = MH_EnableHook(queryTarget);
                            if (status != MH_OK)
                            {
                                Log(
                                    "ERROR: Object Manager query hook enabling failed. Status: " +
                                    std::to_string(static_cast<int>(status))
                                );
                                MH_RemoveHook(queryTarget);
                                objectManagerQueryTarget = nullptr;
                                originalObjectManagerQuery = nullptr;
                                return 0;
                            }

                            Log("Spawner query monitor installed. Original query calls will be forwarded.");
                            return 0;
                        }
                    }
                }
            }

            Sleep(100);
        }

        Log("WARNING: Spawner query monitor timed out; Object Manager was not ready.");
        return 0;
    }

    bool InitializeSpawnerQueryMonitor()
    {
        bool expected = false;
        if (!spawnerQueryMonitorStarted.compare_exchange_strong(
            expected,
            true,
            std::memory_order_relaxed))
        {
            Log("Spawner query monitor was already started.");
            return true;
        }

        HANDLE thread = CreateThread(
            nullptr,
            0,
            SpawnerQueryMonitorThread,
            nullptr,
            0,
            nullptr
        );

        if (!thread)
        {
            spawnerQueryMonitorStarted.store(false, std::memory_order_relaxed);
            Log("ERROR: Failed to create spawner query monitor thread.");
            return false;
        }

        CloseHandle(thread);
        Log("Spawner query monitor thread created.");
        return true;
    }

    static void TraceResolverFailure(unsigned int stage, const char* message)
    {
        unsigned int expected = 0;
        if (resolverTraceStage.compare_exchange_strong(expected, stage))
            Log(std::string("Player lookup failed: ") + message);
    }

    // Returns the base player object. The pointer chain was validated
    // across game restarts and player respawns in the current game build.
    static void* GetLocalPlayerObject()
    {
        HMODULE gameDll = GetModuleHandleW(L"gamedll_x64_rwdi.dll");

        if (!gameDll)
        {
            TraceResolverFailure(1, "game DLL not loaded");
            return nullptr;
        }

        constexpr uintptr_t GAME_SINGLETON_RVA = 0x127C2A8;
        constexpr uintptr_t PLAYER_MANAGER_OFFSET = 0x4A0;
        constexpr uintptr_t PLAYER_CONTEXT_OFFSET = 0xC0;
        constexpr uintptr_t PLAYER_CONTEXT_READY_OFFSET = 0x60;
        constexpr uintptr_t PLAYER_OBJECT_OFFSET = 0x68;

        const uintptr_t gameSingletonAddress =
            reinterpret_cast<uintptr_t>(gameDll) +
            GAME_SINGLETON_RVA;

        void* game = SafeReadPointer(gameSingletonAddress);
        if (!game)
        {
            TraceResolverFailure(2, "global game pointer is null/unreadable");
            return nullptr;
        }

        void* playerManager = SafeReadPointer(
            reinterpret_cast<uintptr_t>(game) +
            PLAYER_MANAGER_OFFSET
        );

        if (!playerManager)
        {
            TraceResolverFailure(3, "player manager is null");
            return nullptr;
        }

        void* playerContext = SafeReadPointer(
            reinterpret_cast<uintptr_t>(playerManager) +
            PLAYER_CONTEXT_OFFSET
        );

        if (!playerContext)
        {
            TraceResolverFailure(4, "player context is null");
            return nullptr;
        }

        void* contextReady = SafeReadPointer(
            reinterpret_cast<uintptr_t>(playerContext) +
            PLAYER_CONTEXT_READY_OFFSET
        );

        if (!contextReady)
        {
            TraceResolverFailure(5, "player context is not ready");
            return nullptr;
        }

        void* playerObject = SafeReadPointer(
            reinterpret_cast<uintptr_t>(playerContext) +
            PLAYER_OBJECT_OFFSET
        );

        if (!playerObject)
        {
            TraceResolverFailure(6, "player object is null");
            return nullptr;
        }

        return playerObject;
    }

    static void* GetLocalPlayerControlObject()
    {
        void* playerObject = GetLocalPlayerObject();
        if (!playerObject)
            return nullptr;

        // Runtime-validated subobject offset: TakeDamage's player target
        // matches playerObject + 0x18; zombie targets do not.
        return reinterpret_cast<void*>(
            reinterpret_cast<uintptr_t>(playerObject) + 0x18
        );
    }

    // --------------------------------------------------
    // Gameplay hooks
    // --------------------------------------------------

    static void __fastcall HookedTakeDamage(
        void* self,
        const void* damageInfo
    )
    {
        if (godModeEnabled.load(std::memory_order_relaxed))
        {
            void* localPlayer = GetLocalPlayerControlObject();

            if (localPlayer && self == localPlayer)
                return;
        }

        originalTakeDamage(self, damageInfo);
    }

    static void __fastcall HookedStaminaDrain(
        void* self,
        float amount,
        char flags
    )
    {
        if (infiniteStaminaEnabled.load(std::memory_order_relaxed))
        {
            void* localPlayer = GetLocalPlayerObject();

            if (localPlayer && self == localPlayer && amount > 0.0f)
            {
                // Ignore stamina consumption, but allow zero/negative
                // amounts through so the game's recovery and bookkeeping
                // paths continue to run normally.
                return;
            }
        }

        originalStaminaDrain(self, amount, flags);
    }

    static void __fastcall HookedFlashlightUpdate(
        void* self,
        float deltaTime
    )
    {
        if (infiniteFlashlightEnabled.load(std::memory_order_relaxed) && self)
        {
            const uintptr_t flashlight = reinterpret_cast<uintptr_t>(self);

            // The flashlight component stores its owning character object at +0x58.
            void* owner = SafeReadPointer(flashlight + 0x58);
            void* localPlayer = GetLocalPlayerObject();

            uint8_t flashlightActive = 0;
            float maximumCharge = 0.0f;

            if (owner && localPlayer && owner == localPlayer &&
                SafeReadByte(flashlight + 0x61, flashlightActive) &&
                flashlightActive != 0 &&
                SafeReadFloat(flashlight + 0x64, maximumCharge) &&
                std::isfinite(maximumCharge) &&
                maximumCharge > 0.0f)
            {
                // Restore charge before and after the normal update. The original
                // delta time is preserved so the flashlight's light/visual logic
                // continues to run normally.
                const uintptr_t chargeAddress = flashlight + 0x68;

                if (SafeWriteFloat(chargeAddress, maximumCharge))
                {
                    bool expected = false;
                    if (flashlightMatchLogged.compare_exchange_strong(expected, true))
                        Log("Infinite Flashlight matched the local player component.");

                    originalFlashlightUpdate(self, deltaTime);
                    SafeWriteFloat(chargeAddress, maximumCharge);
                    return;
                }
            }
        }

        originalFlashlightUpdate(self, deltaTime);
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
    // Stamina hook installation
    // --------------------------------------------------

    bool InitializeStaminaHook()
    {
        Log("Starting stamina hook discovery.");

        HMODULE gameDll = nullptr;

        for (int i = 0; i < 50; ++i)
        {
            gameDll = GetModuleHandleW(L"gamedll_x64_rwdi.dll");

            if (gameDll)
                break;

            Sleep(100);
        }

        if (!gameDll)
        {
            Log("ERROR: gamedll_x64_rwdi.dll not found for stamina hook.");
            return false;
        }

        // FUN_180656870: subtracts the supplied amount from the
        // character's stamina field at +0xDBC.
        constexpr uintptr_t STAMINA_DRAIN_RVA = 0x656870;

        void* target = reinterpret_cast<void*>(
            reinterpret_cast<uintptr_t>(gameDll) +
            STAMINA_DRAIN_RVA
        );

        MH_STATUS status = MH_CreateHook(
            target,
            &HookedStaminaDrain,
            reinterpret_cast<void**>(&originalStaminaDrain)
        );

        if (status != MH_OK)
        {
            Log("ERROR: Stamina hook creation failed. Status: " +
                std::to_string(static_cast<int>(status)));
            return false;
        }

        status = MH_EnableHook(target);

        if (status != MH_OK)
        {
            Log("ERROR: Stamina hook enabling failed. Status: " +
                std::to_string(static_cast<int>(status)));

            MH_RemoveHook(target);
            originalStaminaDrain = nullptr;
            return false;
        }

        Log("Stamina drain hook installed successfully.");
        return true;
    }

    // --------------------------------------------------
    // Flashlight hook installation
    // --------------------------------------------------

    bool InitializeFlashlightHook()
    {
        Log("Starting flashlight hook discovery.");

        HMODULE gameDll = nullptr;

        for (int i = 0; i < 50; ++i)
        {
            gameDll = GetModuleHandleW(L"gamedll_x64_rwdi.dll");

            if (gameDll)
                break;

            Sleep(100);
        }

        if (!gameDll)
        {
            Log("ERROR: gamedll_x64_rwdi.dll not found for flashlight hook.");
            return false;
        }

        // FUN_180733f80 drains torch charge and disables its light at zero.
        constexpr uintptr_t FLASHLIGHT_UPDATE_RVA = 0x733F80;

        void* target = reinterpret_cast<void*>(
            reinterpret_cast<uintptr_t>(gameDll) +
            FLASHLIGHT_UPDATE_RVA
        );

        MH_STATUS status = MH_CreateHook(
            target,
            &HookedFlashlightUpdate,
            reinterpret_cast<void**>(&originalFlashlightUpdate)
        );

        if (status != MH_OK)
        {
            Log("ERROR: Flashlight hook creation failed. Status: " +
                std::to_string(static_cast<int>(status)));
            return false;
        }

        status = MH_EnableHook(target);

        if (status != MH_OK)
        {
            Log("ERROR: Flashlight hook enabling failed. Status: " +
                std::to_string(static_cast<int>(status)));

            MH_RemoveHook(target);
            originalFlashlightUpdate = nullptr;
            return false;
        }

        Log("Flashlight update hook installed successfully.");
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
