#pragma once

namespace DIMOD
{
    bool InitializeHooks();
    bool InitializeDamageHook();
    bool InitializeStaminaHook();
    void ShutdownHooks();

    void SetGodModeEnabled(bool enabled);
    bool IsGodModeEnabled();

    void SetInfiniteStaminaEnabled(bool enabled);
    bool IsInfiniteStaminaEnabled();
}
