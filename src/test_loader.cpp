
#include <Windows.h>
#include <iostream>

int main()
{
    const wchar_t* dllPath = L"C:\\DIMOD\\build\\DIMOD.dll";

    HMODULE dll = LoadLibraryW(dllPath);

    if (!dll)
    {
        std::cerr << "Gagal memuat DLL. Error: "
            << GetLastError() << '\n';
        return 1;
    }

    using GetVersionFunction = int (*)();

    auto getVersion = reinterpret_cast<GetVersionFunction>(
        GetProcAddress(dll, "DIMOD_GetVersion")
        );

    if (!getVersion)
    {
        std::cerr << "Fungsi DIMOD_GetVersion tidak ditemukan.\n";
        FreeLibrary(dll);
        return 1;
    }

    std::cout << "DIMOD berhasil dimuat!\n";
    std::cout << "Versi DLL: " << getVersion() << '\n';

    FreeLibrary(dll);

    return 0;
}
