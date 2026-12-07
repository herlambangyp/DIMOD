# DIMOD — DEAD ISLAND DEFINITIVE EDITION
## Dokumentasi Progres Reverse Engineering dan Pengembangan Mod

**Repository:** https://github.com/herlambangyp/DIMOD  
**Game:** Dead Island Definitive Edition  
**Platform:** Windows x64  
**Target utama:** Membuat fitur Zombie Spawner melalui DIMOD  
**Status dokumentasi:** 7 Desember 2026

---

# 1. TUJUAN PROYEK

DIMOD adalah mod menu untuk Dead Island Definitive Edition.

Target pengembangan:
- Mod menu berbasis ImGui.
- Hook fungsi internal game menggunakan MinHook.
- Hook DirectX 11 untuk rendering menu.
- Fitur gameplay seperti God Mode, Infinite Stamina, Infinite Flashlight.
- Zombie Spawner yang dapat dipanggil langsung melalui menu.
- Nantinya mendukung pengaturan jumlah zombie, tipe zombie, dan kemungkinan konfigurasi lainnya.

Tujuan reverse engineering saat ini adalah menemukan jalur pembuatan zombie yang benar-benar digunakan oleh game, sehingga DIMOD dapat memanggilnya secara aman.

## 2. KONDISI DIMOD SAAT INI

### Infrastruktur

| Komponen | Status |
|---|---|
| Ultimate ASI Loader | Berhasil memuat DIMOD |
| DLL runtime initialization | Berhasil |
| Runtime thread | Berhasil |
| MinHook initialization | Berhasil |
| DirectX 11 Present hook | Berhasil |
| DirectX 11 ResizeBuffers hook | Berhasil |
| ImGui menu | Berhasil, F1 untuk membuka menu |

### Fitur gameplay

| Fitur | Status |
|---|---|
| God Mode | Berhasil |
| Infinite Stamina | Berhasil |
| Infinite Flashlight | Berhasil |
| Zombie Spawner | Belum selesai |

God Mode sudah diuji dan memblokir damage yang diterima pemain tanpa memblokir damage zombie.

Infinite Flashlight sudah diuji, termasuk ketika baterai senter berada dalam kondisi kritis dan mulai berkedip.

---

# 3. TOOLS DAN FILE ANALISIS

Tools utama:
- Ghidra: analisis binary dan decompilation.
- MinHook: pemasangan function hook.
- ImGui: antarmuka mod menu.
- Visual Studio / MSVC: kompilasi DIMOD.

Binary yang dianalisis:

- `gamedll_x64_rwdi.dll`
- `engine_x64_rwdi.dll`

Ghidra scripts disimpan di:

`C:\Users\Lenovo Ideapad\ghidra_scripts\`

Beberapa script investigasi yang sudah digunakan:
- `ExportSpawnerXrefs.java`
- `InspectSpawnerPointerSlot.java`
- `InspectSpawnerTableUsers.java`
- `InspectSpawnerConstructor.java`
- `InspectSpawnerAllocator.java`
- `InspectSpawnerRegistration.java`

Catatan kompatibilitas Ghidra:
- `Program.getFunctionAt()` tidak tersedia pada API yang digunakan. Gunakan `getFunctionManager().getFunctionAt()`.
- `FunctionManager.getFunctionBefore()` dan `getFunctionAfter()` tidak tersedia.
- `getFunctionContaining()` berhasil digunakan.
- `ReferenceManager.getReferencesFrom(Address)` mengembalikan `Reference[]`.
- Hindari `monitor.checkCancelled()` tanpa penanganan `CancelledException`.
- Gunakan `Instruction` dari `ghidra.program.model.listing.Instruction`.

---

# 4. TEMUAN UTAMA: SPAWNER FACTORY

## 4.1 Factory utama — FUN_18004C000

Alamat:

`gamedll_x64_rwdi.dll + 0x04C000`

Alamat absolut Ghidra:

`0x18004C000`

Fungsi ini merupakan kandidat kuat factory untuk membuat objek yang dihasilkan oleh spawner.

Temuan dari decompilation:

```cpp
IGSObject * FUN_18004c000(
    longlong *param_1,
    undefined8 param_2,
    undefined8 param_3,
    ushort param_4
)
```

Bagian penting:

```cpp
this = (IGSObject *)(param_1 + 2);

pIVar8 = IGSObject::GetLevel(this);

if (*(int *)(pIVar8 + 0xd78) == 0)
    return 0;
```

Factory memeriksa kondisi level sebelum melanjutkan.

Kemudian:

```cpp
cVar4 = (**(code **)(*param_1 + 0x538))(param_1);
```

Ada pemanggilan virtual function pada objek spawner.

Factory juga melakukan pemeriksaan batas atau kondisi spawn sebelum membuat objek.

Bagian paling penting:

```cpp
pIVar15 = IGSObject::ReplCreateObject(
    this,
    pCVar20,
    (uint)(param_4 & 0xff),
    uVar22,
    false,
    (string_base<char> *)&puStack_c8
);
```

Ini adalah pemanggilan `IGSObject::ReplCreateObject`.

Setelah objek dibuat, factory melakukan konfigurasi:

```cpp
*(longlong **)(pIVar15 + 0x830) = param_1;

(**(code **)(*(longlong *)pIVar15 + 0xbe8))(
    pIVar15,
    *(undefined1 *)((longlong)param_1 + 0x202)
);

*(ushort *)(pIVar15 + 0x838) = param_4;
```

**Kesimpulan:** `FUN_18004C000` bukan sekadar pemilih spawn point. Fungsi ini benar-benar menjalankan proses pembuatan objek melalui `IGSObject::ReplCreateObject`, kemudian menginisialisasi objek yang dihasilkan.

## 4.2 Adapter — FUN_180054860

Alamat:

`0x180054860`

Decompilation:

```cpp
void FUN_180054860(
    longlong param_1,
    undefined8 param_2,
    undefined8 param_3,
    ushort param_4
)
{
    *(undefined4 *)(param_1 + 700) =
        *(undefined4 *)(
            *(longlong *)(
                *(longlong *)(param_1 + 0x220)
                + (ulonglong)(param_4 >> 8) * 8
            ) + 0x20
        );

    FUN_18004c000();
}
```

Fungsi ini menyiapkan nilai pada offset `+700` atau `+0x2BC` dari objek spawner.

Parameter `param_4` dibagi menjadi dua bagian:

- High byte: `param_4 >> 8`, digunakan sebagai indeks spawn point.
- Low byte: `param_4 & 0xFF`, digunakan oleh factory sebagai salah satu parameter.

Adapter mengambil data dari array pada offset `+0x220`.

Kemudian meneruskan proses ke `FUN_18004C000`.

Adapter ini juga memiliki DATA xref:

`0x180CC2848`

Pointer pada alamat tersebut menunjuk ke `FUN_180054860`.

---

# 5. SPAWNER OBJECT DAN KONSTRUKTOR

## 5.1 Constructor — FUN_1800520A0

Alamat:

`0x1800520A0`

Decompilation:

```cpp
undefined8 * FUN_1800520a0(undefined8 *param_1)
{
    FUN_18004adb0();

    param_1[2] = &PTR_FUN_180cc2888;
    param_1[3] = &PTR_LAB_180cc3030;
    param_1[4] = &PTR_LAB_180cc3058;
    param_1[8] = &PTR_LAB_180cc3068;

    *param_1 = &PTR_LAB_180cc22b8;

    param_1[9] = &PTR_LAB_180cc3088;

    *(undefined4 *)((longlong)param_1 + 0x15c) = 1;

    param_1[0xc] = &PTR_LAB_180cc30a0;
    param_1[0xd] = &PTR_LAB_180cc30d8;
    param_1[0x17] = &PTR_LAB_180cc3120;
    param_1[0x20] = &PTR_LAB_180cc3148;
    param_1[0x21] = &PTR_LAB_180cc3188;

    param_1[0x57] = 0;

    FUN_180018240(param_1 + 0x11, "cube_spawner.MSH");

    *(undefined4 *)(param_1 + 0x50) = 0x44898000;

    return param_1;
}
```

Temuan:
- Memanggil `FUN_18004ADB0`.
- Mengatur beberapa pointer virtual table.
- Memasang identitas model `cube_spawner.MSH`.
- Menginisialisasi beberapa field objek.

Constructor ini tampaknya membangun objek turunan atau varian spawner berdasarkan implementasi dasar dari `FUN_18004ADB0`.

## 5.2 Allocator — FUN_1800548E0

Alamat:

`0x1800548E0`

Decompilation:

```cpp
longlong FUN_1800548e0(void)
{
    void *pvVar1;
    longlong lVar2;

    pvVar1 = malloc(0x2c0);

    if (pvVar1 != (void *)0x0) {
        lVar2 = FUN_1800520a0(pvVar1);

        if (lVar2 != 0) {
            return lVar2 + 0x10;
        }
    }

    return 0;
}
```

Ini merupakan allocator/constructor wrapper untuk objek yang diinisialisasi oleh `FUN_1800520A0`.

Urutan kerjanya:

1. Mengalokasikan memori `0x2C0` byte.
2. Memanggil constructor `FUN_1800520A0`.
3. Mengembalikan pointer dengan offset `+0x10`.

Ukuran class yang didaftarkan pada metadata RTTI juga ditemukan bernilai `0x2C0`.

**Penting:** belum terbukti bahwa allocator ini sudah dipanggil oleh sistem registry saat runtime. Kita baru menemukan referensi dan metadata yang menghubungkannya.

---

# 6. BASE SPAWNER IMPLEMENTATION

## 6.1 FUN_18004ADB0

Alamat:

`0x18004ADB0`

Fungsi ini dipanggil oleh constructor `FUN_1800520A0`.

Temuan:
- Memanggil `FUN_180019E30`.
- Mengatur pointer virtual table.
- Menginisialisasi model `dummybox_AI.MSH`.
- Menginisialisasi sejumlah field spawner.
- Memiliki field yang diduga berkaitan dengan spawn point array.

Field penting yang sudah ditemukan:

| Offset | Dugaan fungsi |
|---|---|
| `+0x220` | Pointer array spawn point |
| `+0x228` | Jumlah entry |
| `+0x22C` | Kapasitas array |
| `+0x2B8` | Konfigurasi internal |
| `+0x2BC` | Nilai yang disiapkan adapter |

Perlu diperhatikan bahwa `FUN_18004ADB0` adalah implementasi dasar yang digunakan constructor cube spawner. Identitas model dasarnya adalah `dummybox_AI.MSH`, lalu constructor turunan mengganti identitas menjadi `cube_spawner.MSH`.

## 6.2 Destructor — FUN_180052170

Alamat:

`0x180052170`

Decompilation:

```cpp
void * FUN_180052170(void *param_1, uint param_2)
{
    *(undefined4 *)((longlong)param_1 + 0x228) = 0;

    free(*(void **)((longlong)param_1 + 0x220));

    FUN_18001a240(param_1);

    if ((param_2 & 1) != 0)
        operator_delete(param_1);

    return param_1;
}
```

Fungsi ini membersihkan array spawn point dan objek spawner.

---

# 7. SPAWN POINT MANAGEMENT

## 7.1 FUN_1800545D0

Alamat:

`0x1800545D0`

Fungsi ini mempersiapkan array spawn point.

Temuan dari analisis sebelumnya:
- Mengambil objek yang terkait dengan level melalui virtual function pada `DAT_18127B388 + 0x90`.
- Memeriksa posisi menggunakan `FUN_180019130`.
- Membentuk array entry spawn point.
- Menyimpan pointer array ke `+0x220`.
- Menyimpan jumlah entry ke `+0x228`.
- Menyimpan kapasitas ke `+0x22C`.
- Menginisialisasi konfigurasi terkait pada `+0x2B8` dan `+0x2BC`.

## 7.2 FUN_180054890

Alamat:

`0x180054890`

Fungsi ini memeriksa nilai konfigurasi terhadap field `+0x2B8`, dan dapat memperbarui field entry `+0x1C`.

## 7.3 FUN_18004BC40

Alamat:

`0x18004BC40`

Fungsi ini memilih spawn point berdasarkan prioritas dan randomisasi.

## 7.4 FUN_18004B530

Alamat:

`0x18004B530`

Ini merupakan salah satu jalur pemanggilan otomatis yang menuju factory spawner.

---

# 8. CLASS REGISTRY DAN RTTI

Investigasi menemukan bahwa allocator dan constructor berhubungan dengan metadata RTTI.

## 8.1 AISpawnBoxDirectional

Fungsi:

`FUN_180BE19A0`

Decompilation:

```cpp
void FUN_180be19a0(void)
{
    if ((DAT_1813223fc & 1) == 0) {
        DAT_1813223fc = DAT_1813223fc | 1;
        FUN_1800010b0();
        DAT_181321490 = &PTR_FUN_180ca10a8;
        atexit(FUN_180c59ba0);
    }

    CRTTI::CRTTI(
        (CRTTI *)&DAT_18127fc00,
        "AISpawnBoxDirectional",
        0x283ec,
        FUN_180a5beb0,
        (CRTTI *)&DAT_18127f630,
        (CRTTI *)0x0,
        (IScriptManager *)&DAT_181321490,
        false,
        false,
        0x2c0,
        1
    );

    _DAT_18127fc00 = &PTR_FUN_180cc31b8;

    atexit((_func_5014 *)&LAB_180c5a7c0);

    return;
}
```

Temuan penting:
- Nama class: `AISpawnBoxDirectional`.
- Ukuran class: `0x2C0`.
- Metadata RTTI disimpan pada `DAT_18127FC00`.
- Menggunakan callback `FUN_180A5BEB0`.
- Pointer virtual table: `PTR_FUN_180CC31B8`.

## 8.2 AISpawnBoxNumber

Fungsi:

`FUN_180BE1A50`

Decompilation:

```cpp
void FUN_180be1a50(void)
{
    if ((DAT_1813223fc & 1) == 0) {
        DAT_1813223fc = DAT_1813223fc | 1;
        FUN_1800010b0();
        DAT_181321490 = &PTR_FUN_180ca10a8;
        atexit(FUN_180c59ba0);
    }

    CRTTI::CRTTI(
        (CRTTI *)&DAT_18127fdf0,
        "AISpawnBoxNumber",
        0x283e6,
        FUN_180054ba0,
        (CRTTI *)&DAT_18127ec80,
        (CRTTI *)0x0,
        (IScriptManager *)&DAT_181321490,
        false,
        false,
        0x330,
        1
    );

    _DAT_18127fdf0 = &PTR_FUN_180cc41f8;

    atexit((_func_5014 *)&LAB_180c5a7d0);

    return;
}
```

Class ini memiliki field `m_NumberOfZombies`, tetapi tidak boleh langsung disimpulkan bahwa ia adalah jalur yang sama dengan `cube_spawner`.

## 8.3 Field RTTI yang ditemukan

Fungsi:

`FUN_180055220`

Mendaftarkan field:

`m_NumberOfZombies`

dengan flag:

`f:EDIT|REPLICATE;`

Fungsi:

`FUN_180056230`

Mendaftarkan atau menyembunyikan beberapa field:
- `m_NumberOfWaves`
- `m_NumberOfZombies`
- `m_AIPresets`
- `m_AIType`

Ini menunjukkan bahwa sistem RTTI game memiliki konfigurasi yang berkaitan dengan jumlah zombie, wave, preset AI, dan tipe AI.

Namun, hubungan langsung field tersebut dengan factory `FUN_18004C000` belum dibuktikan.

---

# 9. POINTER TABLE DAN VTABLE

Pointer table di sekitar:

`0x180CC27C8` sampai `0x180CC28C8`

Temuan:
- `0x180CC2848` menunjuk ke `FUN_180054860`.
- `0x180CC2850` menunjuk ke `FUN_180054890`.
- `0x180CC2858` menunjuk ke `FUN_1800545D0`.
- `0x180CC2860` menunjuk ke `FUN_180052350`.
- `0x180CC2870` menunjuk ke `FUN_1800524A0`.
- `0x180CC2878` menunjuk ke `FUN_18004B460`.

Tabel lain:

`0x180CC2888`

Digunakan oleh constructor `FUN_1800520A0` sebagai pointer table pada `param_1[2]`.

Referensi yang ditemukan:
- `0x1800520AE`: LEA RAX ke `0x180CC2888`.
- `0x1800520B5`: menyimpan pointer tersebut pada `[RBX + 0x10]`.

Tabel tersebut diawali dengan `FUN_1809FDDB0`, yang merupakan fungsi serialisasi class, bukan factory spawn.

---

# 10. HASIL INVESTIGASI REGISTRATION TERBARU

Script terakhir: `InspectSpawnerRegistration.java`

Alamat penting yang diperiksa:

| Alamat | Isi / temuan |
|---|---|
| `0x18132F830` | Referensi DATA ke constructor `FUN_1800520A0` |
| `0x18132F908` | Referensi DATA ke allocator `FUN_1800548E0` |
| `0x180CC31D0` | QWORD berisi `0x1800548E0` |
| `0x180CC31D8` | QWORD berisi `0x1800548E0` |
| `0x180CC31E0` | Awal string metadata |
| `0x180CC31F8` | String metadata terkait konfigurasi |
| `0x180CC2888` | Pointer table milik cube spawner |

QWORD:

`0x180CC31D0 = 0x00000001800548E0`

QWORD:

`0x180CC31D8 = 0x00000001800548E0`

Ini mengonfirmasi bahwa allocator direferensikan oleh dua slot pada data terkait.

String di sekitar `0x180CC31E0` dan `0x180CC31F8` tampak merupakan metadata class atau field, tetapi interpretasi lengkapnya belum dipastikan.

**Catatan:** pembacaan DWORD dari script terakhir gagal karena format `printf("%u")` tidak kompatibel dengan runtime Java Ghidra yang digunakan. Hasil QWORD tetap berhasil. Script pengganti harus menggunakan `Integer.toUnsignedString(value)` atau format hexadecimal biasa.

---

# 11. FUNGSI ENGINE YANG BERKAITAN DENGAN PEMBUATAN OBJEK

Dari investigasi `engine_x64_rwdi.dll`, fungsi yang telah ditemukan:

| Fungsi | Alamat |
|---|---|
| `IGSObject::CreateObject` | `0x18024C590` |
| `IGSObject::CreateObjectWithID` | `0x18024C650` |
| `IGSObject::CreateObjectWithGuid` | `0x18024C6A0` |
| `IObject::CreateObject` | `0x180270080` |
| `IUIManager::CreateObject` | `0x1805590C0` |

Factory `FUN_18004C000` menggunakan:

`IGSObject::ReplCreateObject`

Alamat absolut fungsi `ReplCreateObject` belum tercatat dalam dokumentasi ini.

---

# 12. ALUR SPAWNER YANG SUDAH DIKETAHUI

Berdasarkan bukti yang tersedia, gambaran alurnya:

```text
CLASS REGISTRY / RTTI
        |
        v
AISpawnBoxDirectional
        |
        v
FUN_1800548E0
        |
        v
malloc(0x2C0)
        |
        v
FUN_1800520A0
        |
        v
FUN_18004ADB0
        |
        v
cube_spawner.MSH initialized
        |
        v
Spawn point preparation
FUN_1800545D0
        |
        v
Spawn point array at +0x220
        |
        v
Spawn point selection
FUN_18004BC40
        |
        v
Adapter
FUN_180054860
        |
        v
Factory
FUN_18004C000
        |
        v
IGSObject::ReplCreateObject
        |
        v
Created object configuration
```

Diagram ini adalah rekonstruksi berdasarkan fungsi-fungsi yang telah ditemukan. Tidak semua hubungan antarbagian sudah dibuktikan sebagai satu jalur eksekusi runtime.

---

# 13. YANG SUDAH TERBUKTI DAN YANG BELUM

## Sudah terbukti

- Factory `FUN_18004C000` memanggil `IGSObject::ReplCreateObject`.
- Factory mengonfigurasi objek hasil pembuatan.
- Adapter `FUN_180054860` menyiapkan field `+0x2BC` dan meneruskan ke factory.
- Adapter menggunakan spawn point array pada offset `+0x220`.
- Constructor `FUN_1800520A0` menginisialisasi `cube_spawner.MSH`.
- Allocator `FUN_1800548E0` mengalokasikan `0x2C0` byte dan memanggil constructor tersebut.
- `FUN_18004ADB0` merupakan constructor/base initialization yang dipanggil oleh constructor cube spawner.
- `FUN_1800545D0` mempersiapkan array spawn point.
- `FUN_18004BC40` merupakan kandidat jalur pemilihan spawn point.
- RTTI mendaftarkan class `AISpawnBoxDirectional` dengan ukuran `0x2C0`.
- Game mempunyai metadata field seperti `m_NumberOfZombies`, `m_NumberOfWaves`, `m_AIPresets`, dan `m_AIType`.

## Belum terbukti

- Bagaimana registry memanggil allocator `FUN_1800548E0`.
- Apakah `AISpawnBoxDirectional` dan objek `cube_spawner.MSH` merupakan class yang sama persis atau hubungan turunan/komposisi tertentu.
- Bagaimana sebuah instance spawner memperoleh seluruh konfigurasi level dan spawn point.
- Alamat dan signature lengkap `IGSObject::ReplCreateObject`.
- Parameter valid untuk memanggil factory dari luar jalur normal game.
- Apakah factory dapat dipanggil langsung tanpa membuat instance spawner yang valid.
- Bagaimana membersihkan zombie yang dihasilkan agar tidak menyebabkan crash atau memory leak.
- Apakah factory dapat digunakan untuk menghasilkan semua tipe zombie atau hanya tipe tertentu.

---

# 14. TARGET INVESTIGASI BERIKUTNYA

Prioritas teknis:

1. Mengurai struktur registration record di sekitar `0x18132F830` dan `0x18132F908` dengan pembacaan DWORD yang benar.
2. Menemukan fungsi registry yang menggunakan pointer allocator `0x180CC31D0` dan `0x180CC31D8`.
3. Menelusuri `FUN_180A5BEB0`, callback RTTI untuk `AISpawnBoxDirectional`.
4. Menemukan alamat dan signature `IGSObject::ReplCreateObject` di `engine_x64_rwdi.dll`.
5. Menelusuri jalur pembuatan instance spawner yang benar-benar dipakai oleh game.
6. Mengidentifikasi cara memperoleh objek level dan parameter spawn yang valid.
7. Membuat implementasi eksperimental di DIMOD.
8. Menguji spawn satu zombie terlebih dahulu.
9. Setelah berhasil, baru mengembangkan pengaturan jumlah dan tipe zombie.

Seluruh analisis reverse engineering, pembuatan script Ghidra, dan penulisan kode C++ menjadi tanggung jawab ChatGPT. Pengguna tidak melakukan analisis disassembly atau reverse engineering manual.

---

# 15. KONDISI TERAKHIR PROYEK

**Target saat ini: zombie pertama berhasil di-spawn melalui DIMOD.**

Status: sistem spawner internal sudah ditemukan sebagian besar, tetapi integrasi runtime belum selesai.

Jangan mengulang investigasi dari nol. Gunakan seluruh alamat, fungsi, dan decompilation yang tercantum di dokumen ini sebagai referensi awal.

Binary:
- `gamedll_x64_rwdi.dll`
- `engine_x64_rwdi.dll`

Repository:
https://github.com/herlambangyp/DIMOD

Prinsip pengerjaan:
- Berikan script Ghidra yang siap dijalankan.
- Jika script mengalami error, perbaiki seluruh script dan berikan versi lengkap.
- Jangan meminta pengguna menganalisis disassembly atau menulis kode reverse engineering sendiri.
- Jangan memberikan rencana konseptual tanpa tindakan konkret.
- Bedakan hasil yang sudah terbukti dengan hipotesis.
- Jangan mengklaim fitur berhasil sebelum pengujian runtime benar-benar berhasil.
