#pragma once

enum class Language
{
    Indonesian,
    English
};

struct Translation
{
    const char* language;
    const char* player;
    const char* godMode;
    const char* infiniteStamina;
    const char* infiniteFlashlight;
    const char* closeMenu;
    const char* pressF1;
};

inline const Translation& GetTranslation(Language language)
{
    static const Translation indonesia =
    {
        "Bahasa",
        "Pemain",
        "Tidak Bisa Mati",
        "Stamina Tak Terbatas (Eksperimental)",
        "Senter Tak Terbatas (Eksperimental)",
        "Tutup Menu",
        "Tekan F1 untuk membuka/menutup menu"
    };

    static const Translation english =
    {
        "Language",
        "Player",
        "God Mode",
        "Infinite Stamina (Experimental)",
        "Infinite Flashlight (Experimental)",
        "Close Menu",
        "Press F1 to open/close menu"
    };

    switch (language)
    {
        case Language::Indonesian:
            return indonesia;

        case Language::English:
            return english;

        default:
            return english;
    }
}