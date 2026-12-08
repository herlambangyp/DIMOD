#pragma once

namespace DIMOD
{
    bool InitializeHooks();
    bool InitializeDamageHook();
    bool InitializeStaminaHook();
    bool InitializeFlashlightHook();
    bool InitializeSpawnerQueryMonitor();
    void ShutdownHooks();

    void SetGodModeEnabled(bool enabled);
    bool IsGodModeEnabled();

    void SetInfiniteStaminaEnabled(bool enabled);
    bool IsInfiniteStaminaEnabled();

    void SetInfiniteFlashlightEnabled(bool enabled);
    bool IsInfiniteFlashlightEnabled();
}
