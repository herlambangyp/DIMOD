#pragma once

namespace DIMOD
{
    bool InitializeHooks();
    bool InitializeDamageHook();
    void ShutdownHooks();

    void SetGodModeEnabled(bool enabled);
    bool IsGodModeEnabled();
}
