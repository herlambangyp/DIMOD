
#include <Windows.h>
#include <iostream>

int main()
{
    const wchar_t* dllPath = L"build\\DIMOD.dll";

    HMODULE dll = LoadLibraryW(dllPath);

    if (!dll)
    {
        std::cerr << "Gagal memuat DLL. Error: "
                  << GetLastError() << '\n';
        return 1;
    }

    using GetVersionFunction = int (*)();
    using InitializeFunction = void (*)();

    auto getVersion = reinterpret_cast<GetVersionFunction>(
        GetProcAddress(dll, "DIMOD_GetVersion")
    );

    auto initialize = reinterpret_cast<InitializeFunction>(
        GetProcAddress(dll, "DIMOD_Initialize")
    );

    if (!getVersion || !initialize)
    {
        std::cerr << "Export function tidak ditemukan.\n";
        FreeLibrary(dll);
        return 1;
    }

    std::cout << "DIMOD berhasil dimuat!\n";
    std::cout << "Versi DLL: " << getVersion() << '\n';

    initialize();

    std::cout << "DIMOD berhasil diinisialisasi!\n";

    FreeLibrary(dll);
    return 0;
}
