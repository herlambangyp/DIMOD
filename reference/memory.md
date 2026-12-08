# DIMOD — DOKUMEN PROGRES REVERSE ENGINEERING
**Game:** Dead Island Definitive Edition  
**Target:** Zombie Spawner melalui DIMOD  
**Repository:** https://github.com/herlambangyp/DIMOD  
**Branch aktif:** `feature/zombie-spawner`  
**Game DLL:** `gamedll_x64_rwdi.dll`  
**Engine DLL:** `engine_x64_rwdi.dll`  
**Ghidra scripts:** `C:\Users\Lenovo Ideapad\ghidra_scripts\`

---

# 1. TUJUAN UTAMA

Membuat fitur Zombie Spawner di DIMOD.

Target akhirnya:
- Spawn zombie melalui menu ImGui DIMOD.
- Pemain bisa menentukan jumlah zombie.
- Zombie benar-benar dibuat oleh sistem engine game, bukan sekadar objek visual.
- Spawn bisa dilakukan berulang kali.
- Tidak merusak sistem AI, level, atau lifecycle objek game.
- Jika memungkinkan, menyediakan kontrol cleanup untuk zombie yang dibuat DIMOD.

**Target teknis terdekat:** menemukan jalur pembuatan objek `AISpawnBoxDirectional` yang benar melalui sistem object factory/registry engine.

Belum ada implementasi pemanggilan factory dari DIMOD.

---

# 2. PREFERENSI KERJA

Pengguna sepenuhnya menggunakan vibe coding dan tidak memahami:
- Reverse engineering manual.
- Assembly/disassembly.
- C++.
- Analisis struktur internal game.

Karena itu:

1. Seluruh analisis binary, Ghidra, struktur fungsi, dan reverse engineering adalah tugas ChatGPT.
2. Jangan meminta pengguna menganalisis assembly, pseudocode, atau struktur memory secara manual.
3. Jika membutuhkan pemeriksaan Ghidra, buatkan script Java lengkap yang siap dijalankan.
4. Jika script mengalami error, berikan versi lengkap yang sudah diperbaiki. Jangan hanya menyuruh pengguna mengganti beberapa baris.
5. Jangan memberikan rencana konseptual sebagai pengganti tindakan.
6. Selalu berikan tindakan konkret berikutnya.
7. Jangan mengulang investigasi yang sudah selesai.
8. Bedakan fakta terkonfirmasi dengan hipotesis.
9. Jangan mengarang persentase progres.

Pengguna bersedia menjalankan script Ghidra, menguji mod, mengunggah laporan, dan melakukan tindakan teknis lainnya selama tidak membutuhkan analisis reverse engineering manual.

---

# 3. STATUS DIMOD SAAT INI

## Fitur yang sudah bekerja

| Komponen/Fitur | Status |
|---|---|
| Ultimate ASI Loader mendeteksi DIMOD | Berhasil |
| DLL runtime initialization | Berhasil |
| Runtime thread | Berhasil |
| MinHook initialization | Berhasil |
| DirectX 11 discovery | Berhasil |
| DirectX Present hook | Berhasil |
| ResizeBuffers hook | Berhasil |
| ImGui menu dengan F1 | Berhasil |
| God Mode | Berhasil |
| Infinite Stamina | Berhasil |
| Infinite Flashlight | Berhasil |

Infinite Flashlight sudah diuji bahkan ketika baterai berada pada kondisi kritis dan senter mulai berkedip.

God Mode memblokir damage kepada pemain, tetapi tidak menghalangi zombie menerima damage.

## Fitur yang masih dikerjakan

**Zombie Spawner**

Belum berhasil memanggil sistem spawn dari DIMOD.

Belum ada:
- Pemanggilan factory yang aman.
- Integrasi ImGui untuk spawn zombie.
- Pengujian spawn berulang.
- Pengelolaan zombie hasil spawn.
- Cleanup zombie hasil spawn.

---

# 4. HASIL INVESTIGASI SPAWNER

## 4.1 Fungsi factory utama

Alamat:

`0x18004C000`

Nama Ghidra:

`FUN_18004C000`

Fungsi ini merupakan factory yang membuat objek AI melalui:

`IGSObject::ReplCreateObject(...)`

Bagian penting pseudocode:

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

Setelah objek dibuat, fungsi mengonfigurasi objek tersebut:
- Menghubungkan objek dengan spawner.
- Mengatur konfigurasi AI.
- Mengatur posisi dan arah.
- Mengatur level.
- Mengatur ownership.
- Mengatur informasi spawn lainnya.

Fungsi ini bukan entry point yang aman untuk langsung dipanggil dari DIMOD. Ia mengharapkan objek spawner valid dan argumen yang sesuai dengan kondisi engine.

## 4.2 Adapter spawn

Alamat:

`0x180054860`

Nama:

`FUN_180054860`

Pseudocode:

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
                *(longlong *)(param_1 + 0x220) +
                (ulonglong)(param_4 >> 8) * 8
            ) + 0x20
        );

    FUN_18004c000();
}
```

Temuan:
- `param_4 >> 8` digunakan sebagai indeks spawn point.
- `param_4 & 0xff` digunakan sebagai slot/index zombie oleh factory.
- Spawner menyimpan array spawn point di offset `+0x220`.
- Adapter menulis nilai spawn point ke offset `+0x2BC`.
- Adapter kemudian meneruskan proses ke factory utama.

## 4.3 Jalur spawn otomatis

Alamat:

`0x18004B530`

Nama:

`FUN_18004B530`

Fungsi ini merupakan bagian dari jalur automatic spawning.

Alur yang sudah teridentifikasi:

1. Memperbarui dan memvalidasi state spawner.
2. Memeriksa timer dan jumlah zombie.
3. Memanggil virtual function pada offset `+0x5A8` untuk memperbarui spawn point.
4. Memilih spawn point melalui `FUN_18004BC40`.
5. Menggunakan virtual function `+0x5C0` (`FUN_18004B460`) sebagai filter jarak.
6. Mendapatkan posisi world spawn point.
7. Memanggil virtual function `+0x380` untuk memeriksa kelayakan spawn.
8. Memanggil virtual function `+0x590` dengan parameter:

```cpp
spawnPointIndex << 8 | zombieSlotIndex
```

9. Virtual function `+0x590` mengarah ke adapter `FUN_180054860`.
10. Jika objek berhasil dibuat, timer spawn diperbarui.

**Kesimpulan:** jalur spawn otomatis sudah berhasil dipetakan secara struktural. Jalur tersebut bergantung pada objek spawner hidup, spawn point valid, state level, dan konfigurasi engine.

## 4.4 Fungsi pendukung

| Alamat | Fungsi | Keterangan |
|---|---|---|
| `0x18004B530` | `FUN_18004B530` | Automatic spawn caller |
| `0x18004BC40` | `FUN_18004BC40` | Memilih spawn point |
| `0x18004C000` | `FUN_18004C000` | Factory utama |
| `0x1800545D0` | `FUN_1800545D0` | Menyiapkan spawn point |
| `0x180054860` | `FUN_180054860` | Adapter menuju factory |
| `0x180054890` | `FUN_180054890` | Memeriksa/memperbarui spawn point |
| `0x18004B460` | `FUN_18004B460` | Filter jarak |
| `0x180052350` | `FUN_180052350` | Memanggil update/prepare spawn |
| `0x1800548E0` | `FUN_1800548E0` | Allocator wrapper |
| `0x1800520A0` | `FUN_1800520A0` | Constructor cube spawner |
| `0x180052170` | `FUN_180052170` | Kandidat destructor/cleanup |

---

# 5. STRUKTUR OBJEK SPAWNER

## 5.1 Constructor

Alamat:

`0x1800520A0`

Fungsi:

`FUN_1800520A0`

Pseudocode penting:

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

Constructor mengatur primary vtable:

`0x180CC22B8`

dan secondary table:

`0x180CC2888`.

Model identifier:

`cube_spawner.MSH`

## 5.2 Allocator

Alamat:

`0x1800548E0`

Pseudocode:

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

Temuan:
- Mengalokasikan `0x2C0` byte.
- Memanggil constructor `FUN_1800520A0`.
- Mengembalikan pointer constructor ditambah `0x10`.

Jangan mengasumsikan pointer hasil allocator bisa langsung digunakan sebagai objek engine tanpa memahami mekanisme object factory dan lifecycle.

## 5.3 Destructor/cleanup

Alamat:

`0x180052170`

Pseudocode:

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

Fungsi ini membersihkan array spawn point dan melakukan cleanup object.

---

# 6. VTABLE SPAWNER

Primary vtable:

`0x180CC22B8`

Slot penting:

| Offset vtable | Alamat fungsi | Fungsi |
|---|---|---|
| `+0x590` | `0x180054860` | Spawn adapter |
| `+0x598` | `0x180054890` | Spawn point update/check |
| `+0x5A0` | `0x1800545D0` | Prepare spawn points |
| `+0x5A8` | `0x180052350` | Update/prepare |
| `+0x5B0` | `0x18004AA60` | Fungsi terkait spawner |
| `+0x5B8` | `0x1800524A0` | Fungsi terkait spawner |
| `+0x5C0` | `0x18004B460` | Filter jarak |

Secondary table:

`0x180CC2888`

Secondary table ini bukan primary spawn vtable.

Primary vtable diatur oleh constructor `FUN_1800520A0`.

---

# 7. RTTI DAN REGISTRY

## 7.1 RTTI class

Alamat:

`0x18127FC00`

Nama class:

`AISpawnBoxDirectional`

Ukuran:

`0x2C0`

Fungsi registrasi:

`0x180BE19A0`

Pseudocode hasil dekompilasi:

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

Temuan:
- Nama RTTI: `AISpawnBoxDirectional`.
- Ukuran class: `0x2C0`.
- Base RTTI: `DAT_18127F630`.
- Callback registrasi: `FUN_180A5BEB0`.
- RTTI vtable: `0x180CC31B8`.

`FUN_180A5BEB0` adalah callback generik yang digunakan banyak class, bukan callback khusus spawner.

## 7.2 Fungsi pengembalian RTTI

Alamat:

`0x180052080`

Pseudocode:

```cpp
undefined * FUN_180052080(void)
{
    return &DAT_18127fc00;
}
```

Fungsi ini mengembalikan pointer RTTI `AISpawnBoxDirectional`.

## 7.3 Allocator dan constructor registry

Ditemukan referensi DATA berikut:

| Lokasi registry | Nilai target |
|---|---|
| `0x18132F830` | `0x1800520A0` — constructor |
| `0x18132F908` | `0x1800548E0` — allocator |

Hasil `ReferenceManager.getReferencesTo()`:
- `0x1800520A0` memiliki referensi dari `0x18132F830` dan call dari allocator.
- `0x1800548E0` memiliki referensi dari `0x18132F908`, `0x180CC31D0`, dan `0x180CC31D8`.

Kedua alamat registry tidak memiliki referensi Ghidra yang terdaftar ketika diperiksa sebagai alamat target. Namun memory dump menunjukkan pointer yang tersimpan di sana.

Ini merupakan petunjuk kuat adanya tabel registrasi fungsi, tetapi mekanisme konsumsi registry belum ditemukan.

**Penting:** belum terbukti bahwa `AISpawnBoxDirectional` dan objek `cube_spawner.MSH` menggunakan jalur runtime yang identik, meskipun ukuran class dan allocator sama-sama `0x2C0`.

---

# 8. HASIL SCRIPT TERBARU: InspectSpawnerRTTIRegistry

Script berhasil dijalankan setelah memperbaiki import dan pemanggilan `disassemble()`.

Output penting:

```text
ADDRESS: CONSTRUCTOR REGISTRY SLOT
LOCATION: 18132f830
TOTAL REFERENCES: 0

ADDRESS: ALLOCATOR REGISTRY SLOT
LOCATION: 18132f908
TOTAL REFERENCES: 0
```

Namun pemeriksaan target menunjukkan:

```text
ADDRESS: SPAWNER CONSTRUCTOR
LOCATION: 1800520a0

REFERENCE FROM: 18132f830
TYPE: DATA

REFERENCE FROM: 1800548f7
TYPE: UNCONDITIONAL_CALL
FUNCTION: FUN_1800548e0
```

Dan:

```text
ADDRESS: SPAWNER ALLOCATOR
LOCATION: 1800548e0

REFERENCE FROM: 18132f908
TYPE: DATA

REFERENCE FROM: 180cc31d0
TYPE: DATA

REFERENCE FROM: 180cc31d8
TYPE: DATA
```

RTTI:

```text
ADDRESS: SPAWNER RTTI
LOCATION: 18127fc00

REFERENCE FROM: 180be1a40
TYPE: WRITE
FUNCTION: FUN_180be19a0

REFERENCE FROM: 180be1a11
TYPE: DATA
FUNCTION: FUN_180be19a0

REFERENCE FROM: 180c5a7c0
TYPE: DATA

REFERENCE FROM: 180052080
TYPE: DATA
FUNCTION: FUN_180052080

REFERENCE FROM: 18000384c
TYPE: DATA
```

Fungsi `0x180003840` belum didefinisikan sebagai function oleh Ghidra. Script hanya melaporkan `FUNCTION NOT DEFINED`.

## Catatan penting memory dump

Memory dump dari `0x18132F7D0` sampai `0x18132F948` memperlihatkan nilai pointer yang terlihat tidak sejajar dengan pembacaan 64-bit sederhana.

Contoh:

```text
18132f830 -> 52168000520a0
18132f908 -> 54911000548e0
```

Nilai tersebut tampak seperti dua alamat 32-bit yang berdekatan, bukan satu pointer 64-bit yang valid.

Ini kemungkinan menunjukkan bahwa registry menggunakan struktur pasangan field 32-bit atau layout lain. Jangan menganggap hasil `getLong()` sebagai pointer tunggal yang benar.

Investigasi berikutnya harus membaca registry sebagai data 32-bit dan memetakan struktur record-nya.

---

# 9. KETERBATASAN DAN HAL YANG BELUM TERBUKTI

Belum diketahui:
- Siapa yang membaca registry constructor/allocator.
- Struktur record registry secara pasti.
- Apakah registry tersebut merupakan bagian dari RTTI, object factory, atau sistem registrasi lain.
- Bagaimana engine meminta object `AISpawnBoxDirectional` dibuat.
- Bagaimana engine menginisialisasi object tersebut dengan level dan lifecycle yang benar.
- Apakah `cube_spawner.MSH` dibuat melalui registry RTTI yang sama.
- Bagaimana mendapatkan instance spawner yang sedang aktif dalam level.

Jangan langsung memanggil `FUN_18004C000` dari DIMOD. Pemanggilan langsung berisiko karena factory mengakses state engine, level, object registry, spawn point, dan virtual function dari instance spawner.

---

# 10. KOMPATIBILITAS SCRIPT GHIDRA

Beberapa masalah kompatibilitas Ghidra yang sudah ditemukan:

1. `Program.getFunctionAt()` tidak tersedia. Gunakan:

```java
currentProgram.getFunctionManager().getFunctionAt(address);
```

2. `FunctionManager.getFunctionBefore()` dan `getFunctionAfter()` tidak tersedia.

3. `FunctionManager.getFunctionContaining()` tersedia.

4. `ReferenceManager.getReferencesFrom()` menghasilkan `Reference[]`.

5. `ReferenceManager.getReferencesTo()` menghasilkan `ReferenceIterator`.

6. Import `Instruction` yang benar:

```java
import ghidra.program.model.listing.Instruction;
```

7. Import decompiler:

```java
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
```

8. `disassemble(address)` mengembalikan boolean. Setelah memanggilnya, ambil instruction melalui:

```java
Instruction instruction =
    currentProgram.getListing().getInstructionAt(address);
```

9. Hindari `monitor.checkCancelled()` tanpa menangani `CancelledException`.

10. Hindari `String.format("%u", value)` karena runtime Java Ghidra dapat menghasilkan error `Conversion = 'u'`. Gunakan `Integer.toUnsignedString(value)` atau format hexadecimal.

---

# 11. LANGKAH INVESTIGASI TERAKHIR

**Status: belum dikerjakan.**

Buat script Ghidra berikutnya untuk menyelidiki registry pada rentang:

`0x18132F7D0` sampai `0x18132F948`

Fokus utama:
1. Baca isi memory sebagai nilai 32-bit, bukan hanya 64-bit.
2. Dump setiap DWORD dengan alamat dan nilai hexadecimal.
3. Kelompokkan pasangan DWORD yang tampak berisi alamat fungsi.
4. Cocokkan nilai DWORD dengan fungsi yang sudah diketahui.
5. Periksa xref ke alamat sekitar `0x18132F7D0`.
6. Cari fungsi yang membaca tabel registry tersebut.
7. Decompile fungsi pengguna registry yang ditemukan.
8. Cari hubungan antara registry constructor, allocator, RTTI, dan object factory.

Target konkret: menemukan fungsi engine yang mengonsumsi pasangan registry constructor/allocator, sehingga kita dapat mengetahui cara engine membuat instance spawner secara sah.

Jangan berhenti pada dump tabel. Otomatisasi pencarian fungsi pembaca tabel melalui Ghidra jika memungkinkan.

Setelah script selesai, pengguna akan menjalankannya dan mengunggah report ke GitHub branch `feature/zombie-spawner`.

---

# 12. SUMBER DAN FILE REFERENSI

Repository:

https://github.com/herlambangyp/DIMOD

Branch:

`feature/zombie-spawner`

File referensi yang sudah tersedia:
- `reference/gamedll_x64_rwdi/gamedll_x64_rwdi_Inspect_spawner_creation_path.txt`
- `reference/gamedll_x64_rwdi/gamedll_x64_rwdi_xref_report.txt`
- `reference/gamedll_x64_rwdi/gamedll_x64_rwdi_spawner_vtable_context.txt`
- `reference/engine_x64_rwdi/engine_x64_rwdi_xref_report.txt`

Binary:
- `gamedll_x64_rwdi.dll`
- `engine_x64_rwdi.dll`

---

# 13. INSTRUKSI UNTUK CHATGPT BERIKUTNYA

Ketika melanjutkan proyek ini:

1. Baca dokumen ini sebagai konteks progres.
2. Jangan mengulang penemuan factory, adapter, vtable, allocator, dan RTTI yang sudah dicatat.
3. Jangan meminta pengguna menganalisis pseudocode atau assembly.
4. Langsung buat script Ghidra lengkap untuk investigasi registry DWORD dan pencarian fungsi pembacanya.
5. Perhatikan kompatibilitas API Ghidra yang sudah dicatat.
6. Setelah laporan diunggah, baca file dari GitHub branch `feature/zombie-spawner`.
7. Analisis hasilnya dan lanjutkan ke investigasi konkret berikutnya.
8. Jangan implementasikan pemanggilan factory dari DIMOD sebelum mekanisme pembuatan instance spawner dan lifecycle engine terbukti.
9. Pertahankan fokus pada target akhir: **spawn zombie pertama melalui DIMOD**.

**Titik terakhir investigasi:** `InspectSpawnerRTTIRegistry.java` berhasil dijalankan. Registry constructor berada di `0x18132F830`, allocator di `0x18132F908`, tetapi layout tabel belum dipahami karena pembacaan 64-bit menghasilkan gabungan nilai yang tampak seperti dua DWORD. Langkah berikutnya adalah membuat script pemeriksaan registry 32-bit dan menemukan fungsi engine yang membaca tabel tersebut.

---

# 14. ADDENDUM PROGRES — 7 DESEMBER 2026

Bagian ini memperbarui status berdasarkan analisis file:

`reference/gamedll_x64_rwdi/DIMOD_SpawnerVtableMethods.txt`

**Catatan:** addendum ini memperjelas jalur automatic spawning. Ini belum berarti DIMOD sudah dapat membuat zombie secara manual. Belum ada pemanggilan factory dari mod yang berhasil diuji.

## 14.1 Jalur automatic spawning kini lebih jelas

Fungsi `FUN_18004B530` adalah routine update yang mengatur proses automatic spawn. Dari hasil dekompilasi, fungsi ini memanggil beberapa virtual method pada instance spawner:

1. Virtual offset `+0x5A8`: update/prepare spawn point.
2. `FUN_18004BC40`: memilih spawn point.
3. Virtual offset `+0x5C0`: pemeriksaan/filter posisi terhadap objek level.
4. Virtual offset `+0x380`: pemeriksaan kelayakan posisi.
5. Virtual offset `+0x590`: menjalankan spawn melalui adapter.

Parameter gabungan untuk virtual method `+0x590` adalah:

```cpp
(spawnPointIndex << 8) | zombieSlotIndex
```

Virtual method `+0x590` pada primary vtable mengarah ke `FUN_180054860`, yang kemudian meneruskan proses ke `FUN_18004C000`.

Ini memperkuat pemetaan jalur spawn otomatis yang telah dicatat pada bagian sebelumnya.

## 14.2 Pemrosesan spawn point dan eligibility

### `FUN_18004CD20` — spawn point processing

Fungsi ini:
- Mengambil daftar objek dari struktur level pada offset `+0xA18` dan `+0xD70`.
- Memeriksa flag objek melalui `IControlObject::IsFlagSet(..., 8)`.
- Mengumpulkan objek yang memenuhi flag tersebut dan membersihkan flag dengan `ClearFlag(..., 8)`.
- Memeriksa jarak dan visibilitas, termasuk penggunaan `IGSObject::Raytest`.
- Memanggil virtual method `+0x598` pada instance spawner untuk memproses data terkait spawn point.

Caller yang tercatat: `FUN_180052350`.

### `FUN_18004D3C0` — proximity/eligibility check

Fungsi ini memeriksa objek level terhadap area spawn box dan jarak yang relevan. Ia menggunakan posisi objek serta transformasi/inverse transform untuk menentukan kelayakan.

Caller yang tercatat: `FUN_18004B530`.

### `FUN_1800545D0` — registry query dan pengumpulan spawn point

Fungsi ini mengambil level dari spawner, lalu melakukan query melalui global registry manager `DAT_18127B388`, menggunakan virtual method pada offset `+0x90` dan RTTI pointer `DAT_1812803C0`.

Hasil query kemudian diiterasi, posisi objek diperiksa, record disusun, dan hasilnya disimpan pada instance spawner di offset `+0x220`.

Interpretasi: ini merupakan jalur pengumpulan/penyiapan kandidat spawn point melalui registry. Belum diketahui implementasi internal registry manager atau apakah registry ini berhubungan langsung dengan tabel constructor/allocator pada bagian 7.3.

## 14.3 Fungsi tambahan dari laporan vtable

| Alamat | Fungsi | Temuan |
|---|---|---|
| `0x18004C8C0` | `FUN_18004C8C0` | Meminta ownership, memperbarui jumlah slot pada `+0x214`, dan memperbarui data array pada `+0x240` |
| `0x18004CD20` | `FUN_18004CD20` | Pemrosesan objek/flag level, visibility, dan spawn point |
| `0x18004D3C0` | `FUN_18004D3C0` | Pemeriksaan proximity/eligibility terhadap spawn box |
| `0x18004B530` | `FUN_18004B530` | Automatic spawning update routine |
| `0x18004D7B0` | `FUN_18004D7B0` | Pemeriksaan objek dalam radius dan perbandingan network ID; tujuan pastinya belum dipastikan |
| `0x1800545D0` | `FUN_1800545D0` | Query registry manager berdasarkan level dan RTTI, lalu menyimpan hasil pada `+0x220` |
| `0x180054500` | `FUN_180054500` | Pemeriksaan objek level dan posisi; dipanggil oleh `FUN_180052350` |

Fungsi virtual tidak selalu memiliki direct caller yang terdeteksi. Ketiadaan direct xref/caller bukan bukti bahwa method tersebut tidak digunakan.

## 14.4 Status investigasi yang diperbarui

| Area | Status |
|---|---|
| Class `AISpawnBoxDirectional`, RTTI dan constructor | Teridentifikasi |
| Allocator dan primary vtable | Teridentifikasi |
| Factory `IGSObject::ReplCreateObject` | Teridentifikasi |
| Adapter spawn `FUN_180054860` | Teridentifikasi |
| Jalur automatic spawning | Terpetakan secara struktural |
| Pemilihan spawn point dan eligibility | Lebih jelas; fungsi utama teridentifikasi |
| Query registry untuk spawn point | Teridentifikasi pada level pemanggilan, struktur registry belum dipahami |
| Registry constructor/allocator pada `0x18132F7D0–0x18132F948` | Layout dan consumer belum diketahui |
| Cara membuat instance spawner valid dari luar sistem engine | Belum diketahui |
| Spawn zombie manual dari DIMOD | Belum diimplementasikan dan belum diuji |

## 14.5 Langkah investigasi berikutnya

Jangan kembali mencari factory atau mengulang pemetaan automatic spawn. Langkah berikutnya tetap investigasi registry DWORD, tetapi sekarang harus membedakan dua hal yang mungkin merupakan sistem berbeda:

1. Tabel constructor/allocator pada rentang `0x18132F7D0–0x18132F948`, termasuk slot `0x18132F830` dan `0x18132F908`.
2. Registry manager global `DAT_18127B388` yang dipanggil oleh `FUN_1800545D0` melalui virtual offset `+0x90`.

Buat script Ghidra yang:
- Mendump seluruh DWORD pada rentang tabel constructor/allocator.
- Memeriksa nilai DWORD yang cocok dengan alamat fungsi yang telah diketahui.
- Memeriksa xref ke rentang tersebut.
- Mengidentifikasi instruksi/fungsi yang membaca alamat tabel atau membaca nilai dari tabel.
- Jika ditemukan kandidat pembaca, decompile fungsi tersebut dan ekspor caller serta konteksnya.
- Menyelidiki virtual method registry manager `+0x90` yang digunakan `FUN_1800545D0`, tanpa menganggapnya otomatis sama dengan tabel constructor/allocator.

Setelah consumer registry dipahami, lanjutkan mencari cara engine membuat dan menginisialisasi instance `AISpawnBoxDirectional` dengan level/lifecycle yang benar. Baru setelah itu evaluasi jalur pemanggilan manual yang aman dari DIMOD.

**Prioritas tetap: spawn zombie pertama melalui DIMOD, bukan sekadar memanggil factory secara langsung.**



---

# 15. ADDENDUM PROGRES — 8 DESEMBER 2026

Berdasarkan dua laporan terbaru:
- `reference/gamedll_x64_rwdi/DIMOD_SpawnerRegistryManager.txt`
- `reference/gamedll_x64_rwdi/DIMOD_SpawnerRegistryTable.txt`

Addendum ini memisahkan dua struktur yang sebelumnya berpotensi tercampur: registry manager runtime dan tabel data/fungsi yang memuat entry terkait spawner.

## 15.1 Registry manager runtime — pemanggilan +0x90 terkonfirmasi

Fungsi `FUN_1800545D0` menggunakan global singleton `DAT_18127B388`. Instruksi penting:

```asm
18005461B : MOV RCX,qword ptr [0x18127b388]
180054622 : LEA R9,[0x1812803c0]
18005462E : MOV R10,qword ptr [RCX]
180054639 : CALL qword ptr [R10 + 0x90]
```

Parameter yang diberikan ke virtual method `+0x90`:
- Output array berada di stack (`plStack_48`).
- Level diperoleh melalui `IGSObject::GetLevel` dari object spawner.
- RTTI/filter class adalah `DAT_1812803C0`.
- Argumen terakhir bernilai `false/0`.

Setelah query, fungsi mengiterasi hasil:
1. Mengubah pointer hasil menjadi object pointer dengan pengurangan `0x10` jika tidak null.
2. Mengambil world position.
3. Memeriksa apakah posisi berada dalam area spawner melalui `FUN_180019130`.
4. Mengubah posisi ke local space.
5. Membuat record berukuran `0x28` byte untuk kandidat spawn point.
6. Menyimpan record ke array spawner pada offset `+0x220`; jumlah berada di `+0x228`, kapasitas di `+0x22C`.
7. Menginisialisasi nilai pada offset `+0x2B8` dan `+0x2BC` dari record pertama jika ada.

**Kesimpulan terkonfirmasi:** virtual method `+0x90` adalah query registry berdasarkan level dan RTTI yang mengembalikan kumpulan object kandidat. Ini merupakan jalur pengumpulan spawn point, bukan fungsi pembuatan zombie itu sendiri.

## 15.2 Batasan hasil pembacaan global

Script membaca QWORD statis pada `0x18127B388` sebagai nol. Itu hanya menggambarkan isi image saat dianalisis di Ghidra; tidak membuktikan bahwa singleton tersebut null saat game berjalan. Kode mengakses `[DAT_18127B388]` dan melakukan virtual dispatch melalui vtable object yang ditunjuknya. Nilai runtime harus diperiksa saat proses game berjalan sebelum membuat klaim lebih jauh.

Laporan juga menemukan ribuan referensi ke global ini dari banyak subsistem. Itu mengonfirmasi bahwa global tersebut merupakan manager tingkat engine yang dipakai luas, bukan registry khusus zombie spawner.

## 15.3 Tabel sekitar 0x18132F8C0

Laporan `DIMOD_SpawnerRegistryTable.txt` menunjukkan:
- Entry `0x18132F8C0` menyimpan dua nilai 32-bit yang tampak sebagai RVA fungsi `0x1800545D0` dan `0x1800545DF`.
- Slot yang sama muncul pada area data `0x1811CBAB8` dan `0x1811CBA74`.
- Ada data reference dari `0x180CC2858` ke fungsi `FUN_1800545D0`.
- Area `0x18132F7D0–0x18132F948` memuat banyak pasangan nilai 32-bit yang cocok dengan offset fungsi di sekitar modul, termasuk constructor `FUN_1800520A0` dan allocator `FUN_1800548E0`.

Interpretasi sementara: area ini berisi data terstruktur yang mengemas nilai-nilai 32-bit terkait fungsi/metadata. Dump QWORD yang terlihat seperti alamat gabungan tidak boleh diperlakukan sebagai pointer 64-bit tunggal. Walau beberapa entry cocok dengan fungsi spawner, **consumer dan format record tabel belum teridentifikasi**. Belum terbukti bahwa tabel ini adalah registry manager yang sama dengan `DAT_18127B388`.

## 15.4 Temuan penting dan koreksi arah investigasi

Dua hal sekarang harus diperlakukan sebagai sistem terpisah sampai ada bukti penghubung:

1. **Manager runtime `DAT_18127B388`:** singleton manager dengan banyak virtual method. `FUN_1800545D0` memanggil slot `+0x90` untuk query object berdasarkan level dan RTTI.
2. **Data table `0x18132F7D0–0x18132F948`:** area data berisi pasangan nilai DWORD/RVA yang mencakup entry fungsi spawner. Consumer/format record belum ditemukan.

Laporan registry manager yang dihasilkan sangat besar karena xref global mengembalikan 5.488 referensi dan script mengekspor konteks instruksi berulang. Angka tersebut adalah referensi ke singleton global, bukan bukti 5.488 pembaca tabel constructor/allocator. Jangan mengulang ekspor masif seperti itu; investigasi berikutnya harus difilter ke instruksi pembacaan global, virtual slot, dan fungsi yang relevan.

## 15.5 Status setelah laporan 8 Desember

| Area | Status |
|---|---|
| Jalur automatic spawning dan adapter ke factory | Terpetakan secara struktural |
| Factory `FUN_18004C000` | Teridentifikasi; prasyarat instance valid belum terpenuhi |
| Query spawn-point melalui manager `DAT_18127B388 + 0x90` | Pemanggilan, parameter, dan pemrosesan hasil teridentifikasi |
| Peran `DAT_18127B388` | Singleton manager engine yang digunakan luas; isi runtime belum diperiksa |
| Tabel `0x18132F7D0–0x18132F948` | Data pasangan DWORD/RVA teramati; format dan consumer belum diketahui |
| Hubungan tabel tersebut dengan manager `DAT_18127B388` | Belum terbukti |
| Cara membuat instance spawner valid dari DIMOD | Belum diketahui |
| Spawn zombie manual dari DIMOD | Belum diimplementasikan dan belum diuji |

## 15.6 Tindakan investigasi berikutnya

Jangan dump ulang seluruh xref global. Buat script Ghidra terarah untuk:
1. Memeriksa fungsi `0x180CC2850` atau data/vtable di sekitar `0x180CC2858` yang mereferensikan `FUN_1800545D0`, lalu mengekspor konteks struktur pemiliknya.
2. Memeriksa entry data `0x18132F8C0`, `0x1811CBAB8`, dan `0x1811CBA74` sebagai DWORD/RVA, bukan QWORD pointer.
3. Menemukan dan mengekspor fungsi yang membaca tabel `0x18132F7D0–0x18132F948` secara langsung, tanpa menganggap seluruh xref ke `DAT_18127B388` sebagai pembaca tabel.
4. Jika belum ada consumer statis yang dapat ditemukan, prioritaskan pemetaan object factory/RTTI registration path melalui referensi allocator `FUN_1800548E0` dan constructor `FUN_1800520A0`.

Belum waktunya memanggil factory langsung dari DIMOD. Target tetap memperoleh instance spawner valid melalui lifecycle engine, lalu menguji spawn zombie pertama secara terkendali.


---

# 15. ADDENDUM PROGRES — 8 DESEMBER 2026

Berdasarkan laporan:
- `reference/gamedll_x64_rwdi/DIMOD_SpawnerRegistryManager.txt`
- `reference/gamedll_x64_rwdi/DIMOD_SpawnerRegistryTable.txt`

Bagian ini juga mengoreksi interpretasi awal terhadap tabel pada rentang `0x18132F7D0–0x18132F948`.

## 15.1 Koreksi penting: tabel DWORD bukan pasangan constructor/allocator

Dump tabel memperlihatkan pola nilai seperti:

| Lokasi | QWORD dump | Dua DWORD |
|---|---:|---|
| `0x18132F830` | `0x00052168000520A0` | `0x000520A0`, `0x00052168` |
| `0x18132F8C0` | `0x000545DF000545D0` | `0x000545D0`, `0x000545DF` |
| `0x18132F908` | `0x00054911000548E0` | `0x000548E0`, `0x00054911` |

Nilai DWORD tersebut cocok dengan RVA awal dan akhir fungsi di dalam `gamedll_x64_rwdi.dll`:
- `0x520A0` cocok dengan RVA constructor `FUN_1800520A0`.
- `0x548E0` cocok dengan RVA allocator `FUN_1800548E0`.
- `0x545D0` cocok dengan RVA `FUN_1800545D0`.

Pola ini menunjukkan bahwa setiap entri kemungkinan menyimpan pasangan batas rentang kode (start RVA dan end RVA), bukan pasangan pointer constructor/allocator yang dikonsumsi object factory.

**Koreksi terhadap bagian 7.3 dan 8:** alamat `0x18132F830` dan `0x18132F908` memang berisi nilai yang cocok dengan awal fungsi constructor dan allocator, tetapi bukti terbaru tidak mendukung interpretasi bahwa keduanya adalah slot registrasi constructor/allocator. Jangan lagi menyebut tabel tersebut sebagai registry constructor/allocator atau menganggapnya bukti mekanisme instansiasi spawner. Fungsi yang memakai tabel ini belum ditemukan.

## 15.2 Referensi fungsi query spawn point

Laporan tabel menemukan empat referensi data ke fungsi `FUN_1800545D0`:
- `0x18132F8C0`
- `0x1811CBAB8`
- `0x1811CBA74`
- `0x180CC2858`

Entri `0x18132F8C0` berisi dua DWORD yang cocok dengan RVA awal dan akhir fungsi `FUN_1800545D0`. Ini memperkuat bahwa tabel tersebut berkaitan dengan rentang fungsi/kode, tetapi belum menjelaskan tujuan konsumennya.

## 15.3 Registry manager global — hasil baru

Alamat global:

`DAT_18127B388`

Dalam dump statis, QWORD pada alamat ini bernilai nol. Ini **tidak** membuktikan manager tidak ada: kemungkinan pointer global tersebut diisi saat runtime melalui inisialisasi engine. Karena itu, nilai nol pada file DLL statis tidak boleh dipakai untuk menyimpulkan bahwa registry manager tidak valid saat game berjalan.

Fungsi `FUN_1800545D0` menjalankan urutan berikut:
1. Mengambil level dari spawner melalui `IGSObject::GetLevel`.
2. Memuat pointer global `DAT_18127B388`.
3. Mengambil vtable dari object manager.
4. Memanggil virtual method pada offset `+0x90`.
5. Memberikan output container, level, RTTI pointer `DAT_1812803C0`, dan flag bernilai false.
6. Mengiterasi hasil query, mengambil world position tiap object, lalu memeriksa apakah object berada pada area yang relevan terhadap spawner.
7. Membuat record kandidat spawn point berukuran `0x28` byte.
8. Menyimpan pointer record ke array pada spawner `+0x220`, dengan jumlah/capacity di `+0x228` dan `+0x22C`.
9. Jika ada hasil, nilai float dari record pertama pada offset `+0x20` disalin ke spawner `+0x2B8` dan `+0x2BC`.

Dengan demikian, virtual method `+0x90` adalah titik query registry yang nyata dan dipakai untuk memperoleh object berdasarkan level dan RTTI. Implementasi internal method tersebut dan tipe pasti manager masih belum diketahui.

## 15.4 Penggunaan lain registry manager

Laporan manager menemukan banyak referensi ke `DAT_18127B388`: total 5.488 referensi data dan 2.069 fungsi pemanggil/pengguna yang unik menurut script.

Beberapa contoh:
- `FUN_180A0F740` memanggil virtual method manager pada `+0x3E8).
- `FUN_18082E7D0` mengakses virtual method manager pada `+0x3A8), `+0x170), lalu `+0xB0) pada object hasil.
- `FUN_180361000`, `FUN_1803610D0`, dan `FUN_180361190` juga memakai manager untuk mengambil informasi string/konfigurasi melalui method `+0x3E8).

Ini menunjukkan `DAT_18127B388` merupakan manager/interface engine yang dipakai lintas subsistem, bukan registry kecil yang khusus untuk zombie spawner. Jumlah referensi yang besar juga membuat dump seluruh xref tidak efisien; investigasi berikutnya harus memfilter tipe referensi dan fokus pada inisialisasi pointer serta method `+0x90).

## 15.5 Status terbaru

| Area | Status |
|---|---|
| Jalur automatic spawn dan adapter ke factory | Terpetakan secara struktural |
| Factory `FUN_18004C000` | Teridentifikasi, prasyarat instance spawner belum dipenuhi |
| `FUN_1800545D0` mengambil kandidat spawn point dari manager | Terbukti dari dekompilasi |
| Manager global `DAT_18127B388` | Ditemukan; nilainya nol pada image statis, runtime initialization belum dilacak |
| Virtual query manager `+0x90` | Call site dan argumen diketahui; implementasi belum ditemukan |
| Tabel `0x18132F7D0–0x18132F948` | Pola pasangan RVA start/end fungsi terlihat; fungsi pembaca/tujannya belum diketahui |
| Registrasi constructor/allocator melalui tabel tersebut | **Tidak terbukti; interpretasi sebelumnya dikoreksi** |
| Pembuatan instance spawner valid dan lifecycle level | Belum diketahui |
| Spawn manual dari DIMOD | Belum diimplementasikan atau diuji |

## 15.6 Tindakan investigasi berikutnya

Fokus berikutnya bukan lagi menganggap tabel RVA sebagai registry object. Buat script Ghidra yang secara terarah:
1. Mengambil seluruh referensi ke `DAT_18127B388`, tetapi memisahkan READ, WRITE, dan jenis referensi lainnya.
2. Mengekspor seluruh lokasi WRITE beserta fungsi pemilik dan konteks instruksi untuk menemukan inisialisasi manager global.
3. Mengambil dekompilasi fungsi yang menulis ke global tersebut serta caller-nya.
4. Menginspeksi referensi ke `0x180CC2858` dan entri vtable terkait untuk memahami apakah `FUN_1800545D0` tercatat sebagai method/callback di metadata.
5. Mempertahankan `FUN_1800545D0` sebagai call site utama untuk analisis virtual method `+0x90`; jangan menganggap manager ini sama dengan tabel pasangan RVA.

Report harus dibatasi pada referensi WRITE dan kandidat inisialisasi agar tidak kembali menghasilkan file multi-megabyte berisi ribuan konteks yang tidak relevan. Semua output script Ghidra berikutnya ditempatkan di Desktop.

**Titik terakhir:** jalur query spawn point kini terbukti memanggil manager global melalui virtual method `+0x90`, dan struktur data hasil query sudah lebih jelas. Namun cara manager diinisialisasi dan implementasi method `+0x90` masih menjadi hambatan investigasi utama sebelum kita bisa membuat instance spawner yang valid.


---

# 16. ADDENDUM PROGRES — 8 DESEMBER 2026 (Manager global writer ditemukan)

Berdasarkan laporan terbaru:
- `reference/gamedll_x64_rwdi/DIMOD_ManagerInit_Investigation.txt`

## 16.1 Temuan utama: satu lokasi WRITE ke DAT_18127B388 ditemukan

Laporan mencatat:
- READ: 5.487
- WRITE: 1
- OTHER: 0
- UNIQUE WRITER FUNCTIONS: 1

Satu-satunya instruksi WRITE berada di:
- Fungsi: `FUN_1809F4430`
- Instruksi: `1809F44A2 : MOV qword ptr [0x18127b388], RBX`

Pseudocode fungsi:

```cpp
void FUN_1809f4430(longlong *param_1, undefined8 param_2,
                   undefined8 param_3, undefined8 param_4,
                   char param_5, undefined1 param_6)
{
  (**(code **)(*param_1 + 0x58))();
  (**(code **)(*param_1 + 0x60))(param_1);
  (**(code **)(*param_1 + 0x68))(param_1);
  (**(code **)(*param_1 + 0x70))(param_1);
  (**(code **)(*param_1 + 0x78))(param_1);
  (**(code **)(*param_1 + 0x80))(param_1);
  (**(code **)(*param_1 + 0x88))(param_1);
  DAT_18127b388 = param_2;
  DAT_18127b390 = param_4;
  DAT_18127b398 = param_3;
  FUN_1808d8d70(param_1 + 2);
  if (param_5 == '\\0') {
    (**(code **)(*param_1 + 0x90))(param_1,param_6);
  }
  return;
}
```

Interpretasi:
- `FUN_1809F4430` adalah kandidat kuat routine setup/initialization yang mengisi global manager `DAT_18127B388`.
- Fungsi tersebut juga mengisi dua global berdekatan: `DAT_18127B390` dan `DAT_18127B398`.
- Sebelum assignment global, fungsi memanggil virtual method `+0x58` sampai `+0x88` pada object `param_1).
- Setelah assignment, fungsi memanggil `FUN_1808D8D70(param_1 + 2)`, lalu secara kondisional memanggil virtual method `+0x90) pada object yang sama.
- Ini membuat `FUN_1809F4430` kandidat penting untuk ditelusuri lebih lanjut, tetapi belum membuktikan bahwa ia adalah constructor atau satu-satunya initializer manager.

Bagian CALLERS OF pada laporan kosong. Jadi direct caller belum ditemukan oleh analisis reference ke entry point fungsi. Jangan menyimpulkan fungsi ini tidak pernah dipanggil; pemanggilannya mungkin melalui function pointer, vtable, callback, atau mekanisme indirect lain. Mekanisme tersebut belum dibuktikan.

## 16.2 Konfirmasi pointer table spawner di sekitar 0x180CC2858

Pointer scan dalam laporan membaca isi slot sebagai berikut:

| Slot | Nilai pointer |
|---|---|
| `0x180CC2848` | `FUN_180054860` |
| `0x180CC2850` | `FUN_180054890` |
| `0x180CC2858` | `FUN_1800545D0` |
| `0x180CC2860` | `FUN_180052350` |

Slot `0x180CC2858` berisi nilai `0x1800545D0`. XREF data ke target yang tercatat antara lain `0x18132F8C0`, `0x1811CBAB8`, dan `0x1811CBA74`.

Ini memperkuat identifikasi `0x180CC2858` sebagai slot pointer fungsi dalam struktur/vtable terkait spawner. Slot ini menunjuk ke `FUN_1800545D0`, bukan implementasi virtual manager global `+0x90`.

Bagian "3. REFERENCES TO 180CC2858" kosong karena script mencari referensi yang menunjuk ke alamat slot tersebut. Pointer scan justru membaca nilai yang tersimpan pada slot dan menemukan targetnya. Kedua jenis pemeriksaan itu berbeda.

## 16.3 Catatan kualitas laporan

Laporan berukuran sekitar 9,28 MB dan 227.898 baris. Penyebab utamanya adalah bagian pointer context yang mengekspor xref untuk banyak target di sekitar rentang metadata, sehingga menghasilkan banyak baris UNKNOWN FUNCTION.

Temuan WRITE tetap jelas dan berguna, tetapi jangan mengulang dump pointer context masif seperti ini. Script berikutnya harus dibatasi pada:
- `FUN_1809F4430` dan seluruh referensi ke alamat entry point-nya.
- Referensi data/pointer yang menunjuk ke `FUN_1809F4430`.
- Fungsi dan struktur yang menginisialisasi atau menyimpan function pointer tersebut.
- Pembacaan dan penggunaan global `DAT_18127B390` serta `DAT_18127B398`, untuk memahami kelompok global manager.
- Pemanggilan tidak langsung yang mungkin mencapai `FUN_1809F4430`.

## 16.4 Status investigasi terbaru

| Area | Status |
|---|---|
| Jalur automatic spawning dan adapter ke factory | Terpetakan secara struktural |
| Factory `FUN_18004C000` | Teridentifikasi; prasyarat instance valid belum dipenuhi |
| Query spawn point melalui `DAT_18127B388 + 0x90` | Call site, parameter, dan pemrosesan hasil diketahui |
| Penulis global `DAT_18127B388` | Ditemukan: `FUN_1809F4430` |
| Peran `FUN_1809F4430` | Kandidat kuat setup/initialization routine; pemanggil belum ditemukan |
| Global berdekatan `DAT_18127B390` dan `DAT_18127B398` | Diisi oleh fungsi yang sama; kegunaannya belum diketahui |
| Slot `0x180CC2858` | Terbukti berisi pointer ke `FUN_1800545D0` |
| Implementasi virtual method manager `+0x90` | Belum ditemukan |
| Hubungan manager runtime dengan tabel pasangan RVA | Belum terbukti |
| Pembuatan instance spawner valid dan lifecycle level | Belum diketahui |
| Spawn zombie manual dari DIMOD | Belum diimplementasikan atau diuji |

## 16.5 Tindakan investigasi berikutnya

Prioritas baru adalah menelusuri `FUN_1809F4430`, bukan mengulang ekspor seluruh xref global.

Buat script Ghidra terarah untuk:
1. Mengambil semua referensi ke entry point `FUN_1809F4430`, termasuk referensi data yang menunjuk ke fungsi tersebut.
2. Memeriksa data/vtable di sekitar setiap referensi yang ditemukan.
3. Mencari instruksi indirect CALL/JMP yang memakai pointer ke `FUN_1809F4430`, jika referensi statis biasa tidak tersedia.
4. Mengekspor fungsi yang mengisi atau mendaftarkan pointer tersebut, pseudocode, assembly sekitar call site, serta caller-nya.
5. Memeriksa xref READ/WRITE ke `DAT_18127B390` dan `DAT_18127B398` secara terpisah.
6. Tidak menganggap `FUN_1809F4430` sebagai constructor sampai pola pemanggilan dan lifecycle object terbukti.

Jangan memanggil factory langsung dari DIMOD. Target tetap menemukan jalur lifecycle engine yang menghasilkan instance spawner valid, lalu melakukan spawn zombie pertama secara terkendali.


---

# 17. ADDENDUM PROGRES — 8 DESEMBER 2026 (Query kelas induk untuk menemukan spawner aktif)

Berdasarkan laporan:
- `reference/gamedll_x64_rwdi/DIMOD_LiveSpawnerQuery_Investigation.txt`

## 17.1 Temuan utama: query manager dapat menggunakan RTTI kelas induk

Inisialisasi RTTI `FUN_180BE19A0` untuk `AISpawnBoxDirectional` secara eksplisit memberikan:
- RTTI class: `DAT_18127FC00` (`0x18127FC00`)
- Base RTTI: `DAT_18127F630` (`0x18127F630`)
- Ukuran: `0x2C0`
- Primary vtable instance: `0x180CC22B8` (ditetapkan constructor `FUN_1800520A0`)

Laporan menemukan fungsi `FUN_180059410` yang memanggil manager global `DAT_18127B388` melalui virtual method `+0x90`, dengan argumen RTTI `&DAT_18127F630` dan level dari `IGSObject::GetLevel(param_1)`.

Pola query tersebut secara struktural sama dengan query spawn point yang digunakan `FUN_1800545D0`, tetapi filter class-nya adalah base RTTI `DAT_18127F630`.

Pseudocode call site:
```cpp
pIVar2 = IGSObject::GetLevel(param_1);
(**(code **)(*DAT_18127b388 + 0x90))(
    DAT_18127b388,
    &plStack_b8,
    pIVar2,
    &DAT_18127f630,
    flags
);
```

Ini memberi jalur kandidat untuk meminta object manager mengembalikan objek-objek dari kelas induk yang juga mencakup `AISpawnBoxDirectional`. Namun belum diuji saat runtime dan belum dibuktikan apakah query tersebut mengembalikan seluruh instance turunan yang diinginkan pada level aktif.

## 17.2 RTTI query khusus AISpawnBoxDirectional tidak ditemukan

Dari fungsi query manager yang berhasil diekspor dalam laporan:
- Tidak ditemukan call site yang menggunakan RTTI spesifik `0x18127FC00`.
- Referensi ke RTTI spesifik tersebut pada laporan hanya berada pada inisialisasi RTTI `FUN_180BE19A0` (DATA/WRITE).
- Query menggunakan RTTI base `0x18127F630` ditemukan di `FUN_180059410`.

Ketiadaan query spesifik bukan bukti bahwa tidak ada objek spawner di level. Ini hanya menunjukkan bahwa call site query khusus tersebut tidak ditemukan pada hasil statis yang dikumpulkan.

## 17.3 Kandidat mekanisme enumerasi runtime

Arah eksperimen yang dipilih:
1. Gunakan object manager global `DAT_18127B388`.
2. Panggil virtual query `+0x90` menggunakan level aktif dan RTTI base `DAT_18127F630`.
3. Iterasi pointer hasil query dengan memperhatikan pola pointer hasil yang disesuaikan `-0x10` pada kode game.
4. Saring kandidat berdasarkan primary vtable `0x180CC22B8`.
5. Jika ditemukan instance valid, evaluasi pemanggilan virtual spawn method pada offset `+0x590` dengan encoded parameter yang sudah dipetakan sebelumnya.

Ini adalah rencana eksperimen, bukan implementasi runtime yang sudah berhasil. Jangan menganggap instance aktif telah ditemukan.

## 17.4 Catatan kualitas script

Script `FindLiveSpawnerQuery.java` menghasilkan 144 fungsi kandidat dan 1.928 fungsi yang difilter. Heuristik pencarian teks `+0x90` dapat menghasilkan false positive, sehingga jumlah 144 bukan jumlah query manager yang tervalidasi.

Fungsi yang dapat dipastikan relevan dari isi pseudocode:
- `FUN_180059410`: query menggunakan base RTTI `DAT_18127F630`.
- `FUN_1800545D0`: query spawn point dengan RTTI `DAT_1812803C0`.
- `FUN_18004BE60`: query spawn point dengan RTTI `DAT_1812803C0`.
- `FUN_18004F5B0`: query spawn point dengan RTTI `DAT_1812803C0`.

## 17.5 Status terbaru

| Area | Status |
|---|---|
| Base RTTI AISpawnBoxDirectional | Teridentifikasi: `0x18127F630` |
| Query manager `+0x90` dengan base RTTI | Call site ditemukan di `FUN_180059410` |
| Query khusus RTTI spawner | Tidak ditemukan pada call site laporan |
| Enumerasi instance spawner dari base RTTI | Belum diuji saat runtime |
| Penyaringan berdasarkan primary vtable spawner | Strategi ditetapkan, belum diimplementasikan |
| Pemanggilan spawn virtual `+0x590` dari instance hasil query | Belum diuji |
| Zombie spawn pertama melalui DIMOD | Belum berhasil |

## 17.6 Keputusan arah kerja

Prioritas berpindah dari investigasi registry constructor/allocator ke eksperimen enumerasi object manager menggunakan base RTTI. Jangan mengulang investigasi writer `DAT_18127B388` atau dump besar seluruh xref global.

Target eksperimen berikutnya adalah membuktikan apakah query base RTTI menghasilkan pointer ke instance dengan primary vtable `0x180CC22B8`. Jika berhasil, lanjutkan ke uji satu kali pemanggilan spawn virtual `+0x590`. Jika tidak ada instance, pivot ke mekanisme enumerasi level/object manager lain, bukan mengulang pencarian query khusus yang sama.


---

# 18. ADDENDUM PROGRES — 8 DESEMBER 2026 (Base RTTI query caller investigation)

Berdasarkan hasil laporan DIMOD_BaseRttiQuery_Callers.txt dari Ghidra.

## 18.1 Hasil xref ke FUN_180059410

Laporan menemukan empat referensi DATA ke alamat fungsi FUN_180059410:

| Lokasi referensi | Jenis |
|---|---|
| 0x18132FE6C | DATA |
| 0x1811CBA10 | DATA |
| 0x1811CB9F8 | DATA |
| 0x180CC6CB8 | DATA |

Tidak ada direct CALL reference dan script melaporkan TOTAL UNIQUE CALLER FUNCTIONS: 0.

Interpretasi yang benar: fungsi ini direferensikan sebagai data/function pointer. Hasil ini tidak membuktikan bahwa fungsi tidak pernah dipanggil; pemanggilan bisa terjadi secara tidak langsung melalui vtable, callback, atau tabel pointer. Pemilik empat lokasi data dan mekanisme pemanggilannya belum diketahui.

Alamat 0x180CC6CB8 berada di area data/vtable yang perlu diperiksa lebih lanjut. Belum boleh disimpulkan bahwa itu vtable spawner atau bahwa fungsi tersebut dipanggil rutin.

## 18.2 Referensi base RTTI

Base RTTI 0x18127F630 memiliki 21 referensi yang dilaporkan. Referensi relevan meliputi:
- FUN_180BE19A0: inisialisasi RTTI AISpawnBoxDirectional.
- FUN_180059410: memberikan base RTTI ke manager query virtual +0x90.
- FUN_1800500D0, FUN_1800501C0, FUN_18004AAE0, dan FUN_18004FFE0: memakai alamat base RTTI, tetapi laporan ini belum membuktikan bahwa semuanya melakukan manager query yang sama.
- Beberapa referensi berada di alamat yang belum didefinisikan sebagai fungsi oleh Ghidra.

RTTI spesifik spawner 0x18127FC00 memiliki lima referensi, termasuk initializer FUN_180BE19A0, getter FUN_180052080, serta dua alamat yang belum didefinisikan sebagai fungsi. Tidak ada bukti baru tentang query manager yang menggunakan RTTI spesifik spawner.

## 18.3 Koreksi keputusan teknis

Rencana sebelumnya untuk langsung meng-hook FUN_180059410 atau menganggapnya sebagai jalur query yang rutin dipanggil belum memiliki dasar yang cukup. Tidak ditemukan direct caller, dan empat referensi data belum diidentifikasi pemiliknya.

Jangan implementasikan hook runtime ke FUN_180059410 dulu.

Langkah investigasi berikutnya adalah menginspeksi empat lokasi data yang menunjuk ke fungsi tersebut, terutama:
1. Mengidentifikasi struktur/section dan data owner dari 0x18132FE6C, 0x1811CBA10, 0x1811CB9F8, dan 0x180CC6CB8.
2. Membaca rentang data di sekitar setiap lokasi dan mengidentifikasi apakah lokasi tersebut merupakan entri vtable, callback table, atau metadata function pointer.
3. Mencari xref ke alamat slot/lokasi tersebut, bukan hanya xref ke target fungsi.
4. Jika salah satunya adalah vtable slot, identifikasi class/vtable pemiliknya dan cari cara engine memanggil slot itu.
5. Periksa fungsi FUN_180059410 dan call site yang mungkin tidak langsung hanya setelah struktur pemilik pointer diketahui.

Hasil ini tidak membatalkan kemungkinan query base RTTI. Ia hanya menunjukkan bahwa jalur pemanggilan FUN_180059410 belum ditemukan. Strategi enumerasi base RTTI tetap hipotesis yang belum diuji runtime.

## 18.4 Status terbaru

| Area | Status |
|---|---|
| Base RTTI 0x18127F630 | Teridentifikasi |
| Query manager +0x90 di FUN_180059410 | Call expression dan argumen teridentifikasi |
| Direct caller FUN_180059410 | Tidak ditemukan |
| Empat referensi DATA ke FUN_180059410 | Ditemukan; pemilik data belum diidentifikasi |
| Apakah salah satu referensi merupakan vtable/callback | Belum terbukti |
| Query base RTTI mengembalikan instance spawner hidup | Belum diuji |
| Hook runtime ke FUN_180059410 | Ditunda sampai mekanisme indirect call dipahami |
| Spawn zombie pertama melalui DIMOD | Belum berhasil |


---

# 19. ADDENDUM PROGRES — 8 DESEMBER 2026 (Pemilik pointer FUN_180059410)

Berdasarkan laporan Ghidra:
- `DIMOD_SPAWNER_VTABLE_OWNER_REPORT.txt`

## 19.1 Empat referensi DATA sebelumnya telah diklasifikasikan

Referensi ke `FUN_180059410`:

| Lokasi | Klasifikasi dari laporan |
|---|---|
| `0x18132FE6C` | Berada di `.pdata`, di dalam `_IMAGE_RUNTIME_FUNCTION_ENTRY`; bukan slot function pointer biasa |
| `0x1811CBA10` | Berada di `.rdata`, di dalam `UNWIND_INFO`; qword yang terbaca bukan bukti pointer table |
| `0x1811CB9F8` | Berada di `.rdata`, di dalam `UNWIND_INFO`; qword yang terbaca bukan bukti pointer table |
| `0x180CC6CB8` | Data 8 byte di `.rdata`, nilainya benar-benar menunjuk ke `FUN_180059410` |

Dengan demikian, hanya `0x180CC6CB8` yang tersisa sebagai lokasi function pointer valid dari empat kandidat awal.

## 19.2 Struktur sekitar 0x180CC6CB8 belum teridentifikasi

Rentang yang diperiksa adalah `0x180CC6B38–0x180CC6E38`.

Sebagian besar entri menunjuk ke alamat berurutan di rentang `0x180BDD26E–0x180BDD496`, umumnya dengan selisih 6 byte. Beberapa entri menunjuk ke fungsi Ghidra yang telah dikenali, misalnya:
- `0x180CC6C98 -> FUN_180A5BEB0`
- `0x180CC6CB8 -> FUN_180059410`
- `0x180CC6D10 -> FUN_180812D60`
- `0x180CC6D20 -> FUN_180A03110`
- `0x180CC6D30 -> FUN_180A1BD90`
- `0x180CC6D48 -> FUN_180A1BFE0`
- `0x180CC6DC0 -> FUN_18002D410`
- `0x180CC6DC8 -> FUN_180628940`

Tidak ditemukan referensi yang menunjuk ke slot `0x180CC6CB8` itu sendiri. Tidak ditemukan pula kandidat awal tabel melalui metode pemeriksaan xref slot yang dipakai script.

**Kesimpulan:** `0x180CC6CB8` adalah pointer ke `FUN_180059410`, tetapi struktur besar di sekitarnya belum terbukti sebagai vtable. Pola alamat berurutan yang bukan fungsi terdefinisi membuat klasifikasi sebagai vtable biasa tidak aman. Bisa jadi Ghidra belum mendefinisikan target-target tersebut sebagai fungsi atau tabel tersebut merupakan struktur pointer lain. Belum ada class owner yang dapat ditetapkan.

## 19.3 Koreksi status investigasi

- Tiga referensi yang berada dalam metadata unwind dikeluarkan dari kandidat pemilik function pointer.
- `FUN_180059410` belum terbukti merupakan virtual method yang dipanggil pada runtime.
- Tidak ada dasar untuk meng-hook atau memanggil `FUN_180059410` secara langsung.
- Strategi query base RTTI melalui manager `+0x90` tetap hipotesis statis yang belum diuji runtime.
- Jangan kembali mengulang dump empat lokasi yang sama.

## 19.4 Tindakan investigasi selanjutnya

Buat script Ghidra terarah untuk:
1. Memeriksa memory block dan tipe isi untuk setiap target `0x180BDDxxx` yang ditunjuk oleh rentang tabel.
2. Memastikan apakah target-target tersebut berada di `.text`, `.rdata`, atau block lain.
3. Disassemble target-target tersebut dan cari apakah alamat-alamat berjarak 6 byte merupakan awal instruksi, tengah instruksi, thunk, atau label di dalam fungsi yang lebih besar.
4. Memeriksa batas dan pola rentang tabel lebih luas hanya setelah jenis target dipahami.
5. Menelusuri semua referensi ke nilai target `FUN_180059410` dan mencari data structure owner melalui referensi ke awal/sekitar tabel, bukan menganggap slot itu pasti vtable.
6. Menyimpan laporan ringkas ke Desktop.

Prioritas proyek tetap menemukan instance spawner hidup atau jalur object manager yang valid, kemudian menguji spawn pertama melalui adapter virtual `+0x590`. Jangan mengimplementasikan hook ke `FUN_180059410` sebelum call path dan ABI terbukti.


---

# 20. ADDENDUM PROGRES — 8 DESEMBER 2026 (Klasifikasi target 0x180BDDxxx)

Berdasarkan laporan:
- `reference/gamedll_x64_rwdi/DIMOD_BDD_TARGET_CLASSIFICATION.txt`

## 20.1 Target 0x180BDDxxx adalah indirect-jump thunks

Script memeriksa 89 pointer dari rentang `0x180CC6B38–0x180CC6E38` yang menunjuk ke rentang `0x180BDD000–0x180BDE000`.

Seluruh target yang diperiksa:
- Berada di memory block `.text`.
- Tidak dikenali sebagai entry point fungsi oleh Ghidra.
- Memiliki instruksi pada alamat target berbentuk `JMP qword ptr [alamat]`.
- Byte awalnya `FF 25 disp32`, yaitu indirect near jump melalui alamat memori relatif RIP.

Contoh:
```asm
180BDD26E: JMP qword ptr [0x180C7B5E8]
180BDD274: JMP qword ptr [0x180C7B5E0]
180BDD27A: JMP qword ptr [0x180C7B5D8]
```

Setiap stub berjarak 6 byte dan meneruskan eksekusi melalui slot pointer pada area sekitar `0x180C7Bxxx`. Ini konsisten dengan bentuk import/jump thunk, bukan implementasi method spawner biasa.

**Koreksi:** pola jarak enam byte yang sebelumnya belum terklasifikasi kini terjelaskan sebagai deretan indirect-jump thunks. Jangan menganggap alamat `0x180BDDxxx` sebagai fungsi implementasi atau method kelas spawner.

## 20.2 Referensi target tersebar di banyak lokasi data

Jumlah referensi ke target thunk yang dilaporkan berkisar ratusan hingga lebih dari seribu untuk tiap alamat. Banyak referensi berada di lokasi-lokasi data berbeda di dalam `.rdata`. Hal ini menunjukkan target thunk dipakai oleh banyak entri pointer/data, tetapi laporan ini belum mengidentifikasi struktur pemilik masing-masing entri.

## 20.3 Scan pointer ke rentang 0x180CC6B38–0x180CC6E38

Script memindai seluruh block readable non-executable:
- Headers
- .rdata
- .data
- .pdata
- .tls
- .rsrc
- .reloc

Hasil:
- SCANNED BLOCKS: 7
- TOTAL TABLE POINTER HITS: 0

Artinya, scan qword sederhana tidak menemukan pointer yang menunjuk ke rentang tersebut dari block non-executable. Ini bukan bukti bahwa rentang tersebut bukan tabel atau tidak digunakan: referensi kode langsung, relocations, atau bentuk referensi lain tidak dicakup oleh pemeriksaan pointer qword tersebut.

## 20.4 Status khusus FUN_180059410

Referensi DATA ke `FUN_180059410` tetap berjumlah empat:
- `0x18132FE6C`
- `0x1811CBA10`
- `0x1811CB9F8`
- `0x180CC6CB8`

Klasifikasi tiga lokasi pertama tetap sebagaimana bagian 19: metadata `.pdata`/unwind, bukan bukti slot function pointer biasa.

`0x180CC6CB8` tetap merupakan pointer data yang menunjuk ke `FUN_180059410`. Alamat tersebut berada di dalam rentang data yang diperiksa, tetapi laporan ini tidak membuktikan identitas class owner atau bahwa struktur keseluruhan adalah vtable. Tidak ada xref yang menunjuk ke slot `0x180CC6CB8` itu sendiri.

## 20.5 Status dan tindakan investigasi berikutnya

| Area | Status |
|---|---|
| Target 0x180BDDxxx | Terklasifikasi sebagai indirect-jump thunks |
| Entri data yang menunjuk ke thunk | Banyak; pemilik struktur belum diidentifikasi |
| Rentang 0x180CC6B38–0x180CC6E38 | Struktur data berisi campuran pointer; jenis/owner belum terbukti |
| Qword pointer dari block non-executable ke rentang tersebut | Tidak ditemukan oleh scan |
| Pointer 0x180CC6CB8 ke FUN_180059410 | Terkonfirmasi; owner dan mekanisme pemanggilan belum diketahui |
| FUN_180059410 sebagai virtual method aktif | Belum terbukti |

Tindakan berikutnya: klasifikasikan **lokasi-lokasi referensi ke thunk** sebagai kelompok pointer table. Script Ghidra perlu mengumpulkan alamat source untuk setiap target thunk, mengelompokkan source yang berdekatan dalam rentang data, lalu menampilkan isi qword di sekitar setiap kelompok dan mengidentifikasi fungsi yang menulis/mengambil alamat awal kelompok tersebut. Fokus khusus pada kelompok yang mencakup slot `0x180CC6CB8` dan pointer ke `FUN_180059410`. Jangan kembali mendisassemble stub `0x180BDDxxx`; jenis instruksinya sudah teridentifikasi.


---

# 21. ADDENDUM PROGRES — 8 DESEMBER 2026 (Hasil query Object Manager)

Berdasarkan laporan Ghidra:
- `reference/gamedll_x64_rwdi/DIMOD_SPAWNER_MANAGER_QUERY.txt`
- Analisis tersimpan di `reference/gamedll_x64_rwdi/DIMOD_SPAWNER_MANAGER_QUERY_ANALYSIS.txt`

## 21.1 Pola pemanggilan query terkonfirmasi

Empat fungsi yang diperiksa memperlihatkan pemanggilan virtual yang sama:
```cpp
(**(code **)(*DAT_18127B388 + 0x90))(
    DAT_18127B388,
    &result,
    level,
    rtti,
    flags
);
```

Fungsi yang diperiksa:
- `FUN_180059410`: query dengan base RTTI `DAT_18127F630`.
- `FUN_1800545D0`: query SpawnPoint RTTI `DAT_1812803C0`.
- `FUN_18004BE60`: query SpawnPoint RTTI `DAT_1812803C0`.
- `FUN_18004F5B0`: query SpawnPoint RTTI `DAT_1812803C0`.

Ini mengonfirmasi bentuk pemanggilan manager query pada call site: manager, output descriptor, level, RTTI, flags.

## 21.2 Layout hasil query

Decompiler menunjukkan dua local bersebelahan:
- pointer array `longlong* resultData`
- metadata `ulonglong packedMetadata`

Loop menggunakan jumlah elemen:
```cpp
resultData + (packedMetadata & 0xffffffff)
```

Array dibebaskan dengan `free(resultData)`.

Layout yang konsisten dengan bukti tersebut adalah descriptor 16 byte:
- `+0x00`: pointer ke array entry 64-bit.
- `+0x08`: metadata packed; 32 bit terbawah adalah jumlah elemen.

Arti 32 bit teratas belum diketahui. Jangan menganggapnya capacity tanpa bukti tambahan.

## 21.3 Penyesuaian pointer entry

Keempat caller mengubah entry menjadi pointer object/control dengan pola:
```cpp
object = entry - 0x10;
```
Jika entry null, hasil tetap null.

Ini merupakan pola eksplisit di pseudocode, bukan asumsi baru.

## 21.4 Jalur enumerasi spawner yang dapat diuji

`FUN_180059410` menggunakan base RTTI `0x18127F630`, yang sudah diidentifikasi sebagai base RTTI pada registrasi `AISpawnBoxDirectional`.

Hipotesis enumerasi:
1. Query manager menggunakan RTTI base `0x18127F630`.
2. Iterasi array hasil menggunakan count 32-bit terbawah.
3. Konversi entry menjadi object base dengan `entry - 0x10`.
4. Baca primary vtable pada object base.
5. Filter vtable sama dengan `0x180CC22B8`.

Belum ada pengujian runtime yang membuktikan query tersebut mengembalikan instance spawner hidup.

## 21.5 Batasan dan keputusan keselamatan

- Layout descriptor 16 byte sangat didukung pseudocode, tetapi tipe C++ formal belum terbukti.
- Implementasi fungsi manager query dan ABI runtime belum diidentifikasi secara independen.
- `FUN_180059410` belum terbukti memiliki runtime call path; jangan hook atau panggil fungsi itu langsung.
- Jangan memanggil query manager dari DIMOD sebelum ABI divalidasi.

Eksperimen runtime berikutnya sebaiknya mengamati pemanggilan manager vtable `+0x90` yang dilakukan game sendiri, terutama query SpawnPoint yang sudah diketahui. Instrumentasi harus meneruskan pemanggilan original, mencatat RTTI/output/count/entry/vtable, dan tidak mengambil alih kepemilikan buffer hasil query.

## 21.6 Status terbaru

| Area | Status |
|---|---|
| Global Object Manager `0x18127B388` | Teridentifikasi |
| Query virtual manager `+0x90` | Terkonfirmasi pada beberapa caller |
| Query base RTTI di `FUN_180059410` | Terkonfirmasi secara statis |
| Output pointer dan count 32-bit terbawah | Terkonfirmasi dari pola caller |
| Penyesuaian entry `-0x10` | Terkonfirmasi |
| ABI query runtime | Belum divalidasi |
| Enumerasi instance spawner hidup | Belum diuji |
| Zombie spawn melalui DIMOD | Belum berhasil |

Laporan analisis: `reference/gamedll_x64_rwdi/DIMOD_SPAWNER_MANAGER_QUERY_ANALYSIS.txt`.


---

# 22. ADDENDUM PROGRES — 8 DESEMBER 2026 (Implementasi runtime query monitor DIMOD)

Implementasi awal runtime diagnostic untuk Object Manager query telah ditambahkan ke branch `feature/zombie-spawner`.

## 22.1 File yang diubah

- `src/hooks.cpp`
- `src/hooks.h`
- `src/dllmain.cpp`

Laporan implementasi:
- `reference/gamedll_x64_rwdi/DIMOD_RUNTIME_OBJECT_MANAGER_QUERY_MONITOR.txt`

## 22.2 Perilaku implementasi

- Membaca pointer Object Manager dari `gamedll_x64_rwdi.dll + 0x127B388`.
- Membaca target fungsi dari virtual slot `manager vtable + 0x90`.
- Memastikan target berada pada memory page executable.
- Memasang MinHook pada target tersebut.
- Worker thread menunggu Object Manager hingga 120 detik tanpa memblokir runtime/menu utama.
- Hook selalu meneruskan pemanggilan ke original function terlebih dahulu.
- Setelah original selesai, hook hanya menginspeksi query dengan RTTI:
  - `gameDll + 0x127F630` (base RTTI AISpawnBoxDirectional).
  - `gameDll + 0x12803C0` (SpawnPoint RTTI).
- Descriptor hasil query dibaca sebagai pointer array di `+0x00` dan metadata di `+0x08`; count diambil dari 32 bit terbawah.
- Maksimal 64 entry per query diperiksa; count di atas 4096 ditolak.
- Setiap entry non-null dikonversi menjadi kandidat object melalui `entry - 0x10`.
- Vtable kandidat dibandingkan dengan `gameDll + 0xCC22B8`.
- Tidak ada pemanggilan query buatan, spawn, perubahan isi buffer, penyimpanan pointer hasil, atau pembebasan buffer oleh DIMOD.

## 22.3 Batasan yang harus diuji

Implementasi ini adalah instrumentation diagnostik, belum fitur spawn final.
ABI query, signature return void, descriptor 16 byte, dan interpretasi count masih perlu divalidasi pada runtime.
Tidak ada zombie yang akan di-spawn pada tahap ini.

## 22.4 Instruksi pengujian

Build DIMOD seperti biasa dan jalankan game. Masuk ke level gameplay, lalu bermain beberapa menit agar sistem level/spawner dan SpawnPoint menjalankan query normal. Tutup game dan kirim file `DIMOD.log`.

Baris yang dicari:
- `Spawner query monitor: manager=...`
- `Spawner query monitor installed`
- `ObjectManager query #...`
- `AISpawnBoxDirectional MATCH`
- `Spawner query monitor timed out`
- `Object Manager query hook ... failed`

Jika game crash, jangan jalankan ulang dengan DLL ini; kirim log terakhir dan jelaskan kapan crash terjadi.



# 23. ADDENDUM — HASIL PENGUJIAN QUERY MONITOR DAN PERLUASAN LOGGING (8 DESEMBER 2026)

Pengguna telah menguji build monitor dalam gameplay aktif selama sekitar 3–5 menit. Selama pengujian, pengguna membunuh beberapa zombie dan menggunakan kendaraan.

Log yang diterima menunjukkan:
- Object Manager ditemukan.
- Hook pada fungsi virtual query `+0x90` berhasil dipasang.
- Fungsi query dipanggil setidaknya satu kali.
- Hanya satu query `SpawnPoint` tercatat, dengan `count=0`.
- Tidak ada query `AISpawnBoxDirectional-base` yang tercatat.

**Koreksi interpretasi:** monitor versi sebelumnya hanya mencatat dua alamat RTTI yang sudah diketahui. Semua query dengan RTTI lain langsung diabaikan. Karena itu, log tersebut tidak membuktikan bahwa sistem spawner tidak melakukan query; jenis query lain belum terlihat.

## 23.1 Perubahan kode monitor

`src/hooks.cpp` diperbarui:
- Mencatat hingga 512 panggilan pertama ke fungsi query Object Manager, termasuk RTTI yang belum dikenal.
- Setiap catatan mencakup urutan global, tipe (`AISpawnBoxDirectional-base`, `SpawnPoint`, atau `Other`), alamat RTTI, level, flags, pointer hasil, count, dan metadata-high.
- Untuk RTTI yang belum dikenal, monitor hanya membaca descriptor hasil dan metadata count. Isi array tidak ditelusuri karena layout hasil untuk tipe tersebut belum dikonfirmasi.
- Pemeriksaan entri/vtable tetap dilakukan hanya untuk dua tipe yang layout-nya sudah menjadi target investigasi.

Pengujian gameplay 3–5 menit yang sudah dilakukan cukup untuk versi monitor lama. Tidak perlu mengulang pengujian menggunakan build lama.

**Build baru diperlukan** untuk menguji pencatatan semua tipe RTTI.

## 8. Hasil logging semua query Object Manager — 8 Desember 2026

Pengguna menguji build perluasan logging selama sekitar 2–3 menit dalam gameplay aktif dan membunuh beberapa zombie. Hook tetap terpasang dan game menghasilkan 38 baris query pada log yang dikirim.

### Hasil penting

Query yang tercatat mencakup banyak RTTI selain `SpawnPoint`. Contoh jumlah hasil terbesar:
- Query #10 — RTTI runtime `0x7FF89E534DB0`, count 247, metadata-high `0x100`.
- Query #14 — RTTI runtime `0x7FF89E503350`, count 242, metadata-high `0x100`.
- Query #1 — RTTI runtime `0x7FF89E4FEA70`, count 151, metadata-high `0x100`.
- Query #4 — RTTI runtime `0x7FF89E4BE6B0`, count 122, metadata-high `0x100`.
- Query #29 — RTTI runtime `0x7FF89E4BD5D0`, count 876, metadata-high `0x440`.
- Query #28 memiliki RTTI null, count 8500, metadata-high `0x2930`; jangan perlakukan sebagai RTTI kelas sampai dipahami.
- Query #38 menunjuk alamat RTTI `0x7FF8B282AD30`, yang berada di luar rentang base `gamedll_x64_rwdi.dll` yang dihitung dari RTTI SpawnPoint; jangan konversi dengan base GameDLL.

### Konversi runtime address ke RVA

Query #17 mengonfirmasi RTTI SpawnPoint `0x7FF89E4C03C0`, yang diketahui berada pada GameDLL RVA `0x12803C0`. Maka base modul runtime untuk log ini adalah `0x7FF89D240000`. Dengan mengurangkan base tersebut, kandidat RVA unik GameDLL adalah:

| Runtime RTTI | GameDLL RVA | Query |
|---|---:|---:|
| `0x7FF89E4FEA70` | `0x12BEA70` | #1 |
| `0x7FF89E4FF680` | `0x12BF680` | #2 |
| `0x7FF89E4C1480` | `0x1281480` | #3 |
| `0x7FF89E4BE6B0` | `0x127E6B0` | #4 |
| `0x7FF89E4F8580` | `0x12B8580` | #5 |
| `0x7FF89E4F8320` | `0x12B8320` | #6 |
| `0x7FF89E547490` | `0x1307490` | #7 |
| `0x7FF89E505B80` | `0x12C5B80` | #8, #22, #25, #31, #34 |
| `0x7FF89E52A220` | `0x12EA220` | #9 |
| `0x7FF89E534DB0` | `0x12F4DB0` | #10 |
| `0x7FF89E544B80` | `0x1304B80` | #11 |
| `0x7FF89E52B170` | `0x12EB170` | #12, #13 |
| `0x7FF89E503350` | `0x12C3350` | #14 |
| `0x7FF89E503160` | `0x12C3160` | #15 |
| `0x7FF89E4BDCD0` | `0x127DCD0` | #16 |
| `0x7FF89E4C03C0` | `0x12803C0` | #17 — SpawnPoint yang sudah dikenal |
| `0x7FF89E4E8190` | `0x12A8190` | #18, #21, #24, #26, #30, #33, #35 |
| `0x7FF89E4CB810` | `0x128B810` | #19 |
| `0x7FF89E4FC640` | `0x12BC640` | #20 |
| `0x7FF89E51FE50` | `0x12DFE50` | #27 |
| `0x7FF89E4BD5D0` | `0x127D5D0` | #29 |
| `0x7FF89E534FA0` | `0x12F4FA0` | #23, #32 |
| `0x7FF89E4FD200` | `0x12BD200` | #37 |

Semua kandidat di atas masih perlu dicocokkan dengan struktur RTTI/symbol di Ghidra; alamat dan jumlah objek saja belum mengidentifikasi kelas sebagai zombie atau spawner.

### Script Ghidra

Ditambahkan `ghidra_scripts/ExportLiveObjectManagerRTTI.java` (commit `51cb573a2cf101376e327107fc20916110f947fd`). Script memeriksa 22 RVA kandidat GameDLL, mencetak symbol/data/function/xrefs serta byte dan qword di sekitarnya, lalu menyimpan `DIMOD_LIVE_RTTI_REPORT.txt` ke Desktop (fallback ke home directory). Script hanya membaca database Ghidra; tidak memodifikasi program atau game.

**Kehati-hatian:** hasil query dengan RTTI tak dikenal tetap tidak diiterasi oleh hook runtime. Count/metadata dicatat saja. Query #28 dan #38 ditandai khusus karena RTTI null atau alamat di luar GameDLL.


## 24. RTTI initializer resolution — ActorDI candidate — 8 Desember 2026

Laporan `DIMOD_RTTI_INITIALIZERS.txt` berhasil dihasilkan dan diperiksa. Dari 22 RTTI runtime kandidat, sebagian besar teridentifikasi sebagai kelas lingkungan/gameplay umum (DoorDI, FakeAITarget, MoveMovingMarker, AINode, SpawnPoint, CarDI, VehicleDI, ActorDI, dan lain-lain).

**Kandidat paling relevan untuk investigasi aktor adalah `ActorDI`:**
- RTTI: `0x1812DFE50` (RVA `0x12DFE50`), runtime query #27.
- Runtime query count: 95.
- Constructor yang dicantumkan RTTI: `FUN_180824670`.
- Parent RTTI: `0x1812E0EA0`.
- Object size: `0x6E0`.
- Vtable: `0x180F142E0`.

Ini belum membuktikan bahwa 95 objek adalah zombie; ActorDI hanya kandidat kelas aktor yang nyata-nyata muncul dalam query selama gameplay. Kandidat lain yang sudah dikenali termasuk SpawnPoint (query #17, count 0 pada sesi tersebut), DoorDI, CarDI, VehicleDI, dan kelas marker/area.

Langkah analisis berikutnya: ekspor vtable ActorDI, xrefs RTTI/vtable, dan dekompilasi constructor serta fungsi pemanggil Object Manager query yang merujuk ActorDI. Jangan lakukan spawn langsung sebelum ABI/ownership objek dipahami.


# 25. ADDENDUM PROGRES — ActorDI REPORT DAN SISTEM SPAWNER OBJEK DUNIA (8 DESEMBER 2026)

Laporan Ghidra `reference/gamedll_x64_rwdi/DIMOD_ACTORDI_REPORT.txt` telah dibaca.

## 25.1 Koreksi alamat vtable ActorDI

Initializer `FUN_180c233f0` secara eksplisit menetapkan vtable ActorDI ke alamat absolut `0x180F142E0`. Dengan image base `0x180000000`, RVA yang benar adalah:

- Absolute: `0x180F142E0`
- RVA: `0x00F142E0`

Header laporan/script sebelumnya menulis `0x190F142E0`, akibat kesalahan RVA `0x10F142E0`. Karena alamat itu berada di luar mapped GameDLL, ekspor vtable sebelumnya kosong. Jangan gunakan nilai lama. Script lanjutan harus memakai `VTABLE_RVA = 0x00F142E0`.

## 25.2 Bukti ActorDI merupakan kelas aktor gameplay

Initializer ActorDI:
- RTTI `0x1812DFE50`, nama `ActorDI`.
- Parent RTTI `0x1812E0EA0`, yaitu `TriggerObjectDI`.
- Constructor/RTTI initializer `FUN_180824670`.
- Ukuran `0x6E0`.
- Vtable absolut `0x180F142E0`.

Constructor RTTI `FUN_180824670` mendaftarkan banyak field ActorDI, termasuk `m_Buyer`, `m_Listener`, `m_RepItems`, `m_HeroCharacterType`, `m_DialogSpeakerName`, dan `m_ForceNoCollision`. Ini menunjukkan ActorDI adalah tipe aktor/objek gameplay yang cukup umum; tidak membuktikan bahwa semua instance-nya adalah zombie.

Salah satu fungsi yang merujuk ActorDI, `FUN_180837E70`, menggunakan `ILevel::FindObjectsInRadius(..., ActorDI RTTI, ...)`. Pada salah satu cabang ia membentuk string `"zombie"` dan memanggil `FUN_180359FF0` untuk pencarian/filter terkait. Ini bukti bahwa ActorDI dipakai pada logika yang berhubungan dengan zombie, tetapi bukan bukti bahwa ActorDI sendiri adalah class zombie eksklusif atau fungsi tersebut adalah spawner.

## 25.3 Bukti adanya keluarga spawner objek non-zombie

Laporan yang sama memuat initializer RTTI berikut, semuanya ber-parent `TriggerObjectDI` (`0x1812E0EA0`):
- `ItemSpawner`: RTTI `0x1812A56B0`, constructor `FUN_1803728E0`, size `0x360`, vtable `0x180D97670`.
- `DirtyItemSpawner`: RTTI `0x1812A4E60`, constructor `FUN_18034BC10`, size `0x2C0`, vtable `0x180D91AA8`.
- `DroppedItem`: RTTI `0x1812A5090`, constructor `FUN_18034D080`, size `0x520`, vtable `0x180D931E0`.
- `CollectableObject`: RTTI `0x1812BD200`, constructor `FUN_1805A2A50`, size `0x280`, vtable `0x180E4DE88`.
- `ObjectsSpawner`: RTTI `0x1812C8D40`, constructor/callback `FUN_180A5BEB0`, size `0x270`; initializer `FUN_180C09D60` tidak menetapkan vtable secara eksplisit di pseudocode.
- `VehicleDI`: RTTI `0x1812EB170`, constructor `FUN_180953B90`, size `0x760`, vtable `0x180F6F4B0`.
- `CarDI`: RTTI `0x1812EA220`, constructor `FUN_18091D770`, size `0xC60`, vtable `0x180F66C28`.

Ini mengonfirmasi adanya class terpisah untuk item, dropped item, collectable, object spawner, dan kendaraan. Belum terbukti bahwa semuanya memakai jalur factory atau routine automatic spawn milik `AISpawnBoxDirectional`. Hipotesis yang lebih tepat saat ini: game memiliki beberapa sistem pembuatan/spawning sesuai kategori objek, dengan kemungkinan berbagi infrastruktur object manager/RTTI.

## 25.4 Fungsi ActorDI yang relevan

`FUN_180837E70` memanggil `ILevel::FindObjectsInRadius` dengan RTTI ActorDI. Pada cabang tertentu, fungsi menyiapkan nama kategori `"zombie"`, mengambil nilai dari virtual method `+0x1E8`, lalu memanggil `FUN_180359FF0`. Fungsi ini tampak melakukan pencarian aktor/zombie di sekitar objek, bukan membuat aktor. Jangan menggunakannya sebagai spawn entry point.

## 25.5 Arah investigasi yang diperbarui

Jangan lagi memperlakukan istilah `Zombie Spawner` sebagai bukti bahwa semua spawner hanya menangani zombie. Pertahankan target fitur DIMOD tetap spawn zombie, tetapi petakan class spawner secara terpisah.

Script Ghidra berikutnya harus:
1. Memperbaiki vtable ActorDI ke RVA `0x00F142E0`.
2. Mengekspor vtable dan fungsi virtual ActorDI dengan alamat yang benar.
3. Memeriksa RTTI, constructor, vtable, dan xrefs untuk `ItemSpawner`, `DirtyItemSpawner`, `DroppedItem`, `CollectableObject`, dan `ObjectsSpawner`.
4. Mengdecompile constructor dan fungsi-fungsi yang secara langsung merujuk RTTI masing-masing, serta fungsi virtual yang terlihat relevan.
5. Membandingkan apakah keluarga spawner item memakai pola `ReplCreateObject`, object manager query, atau factory terpisah.
6. Tidak memanggil fungsi internal apa pun dari DIMOD pada tahap ini.

Kesimpulan yang boleh dipakai: sistem objek dunia Dead Island memiliki class khusus untuk beberapa kategori non-zombie. Kesimpulan bahwa semua kategori memakai satu mekanisme spawn yang sama belum didukung bukti.


# 26. ADDENDUM PROGRES — HASIL WORLD OBJECT SPAWNER REPORT (8 DESEMBER 2026)

Laporan Ghidra `reference/gamedll_x64_rwdi/DIMOD_WORLD_OBJECT_SPAWNER_REPORT.txt` telah dibaca dari branch `feature/zombie-spawner`.

## 26.1 Jalur pembuatan DroppedItem terkonfirmasi

RTTI `DroppedItem` adalah `0x1812A5090`. Dua fungsi berikut secara langsung memanggil `IGSObject::ReplCreateObject()` dengan RTTI tersebut:

- `FUN_180826D60`: membuat DroppedItem dari konteks objek pada `param_1 + 5`, memakai `param_4` dan `param_5` sebagai argumen replication/create, menerapkan transformasi berdasarkan `param_3` atau basis/orientasi objek pemanggil, menyalin struktur konfigurasi dari `param_2`, memanggil `FUN_18034E120`, menginisialisasi objek dengan level, lalu mengatur mass translation dan properti physics.
- `FUN_1803655B0`: membuat DroppedItem dari `param_2`; memilih `CreateObject` bila `param_6` atau `param_7` bernilai negatif, selain itu memakai `ReplCreateObject`. Fungsi ini menetapkan transformasi dari tiga vektor, mengisi konfigurasi melalui `FUN_18034E120`, mengatur flag tertentu, menginisialisasi objek, dan mengatur properti pada model/control object.

Ini bukti statis bahwa game memiliki jalur pembuatan DroppedItem yang nyata. Namun, belum diketahui apakah salah satu fungsi tersebut dipakai untuk zombie atau hanya loot/item drop. Jangan menyamakan DroppedItem dengan ActorDI.

## 26.2 Catatan kualitas ekspor vtable

Script `ExportWorldObjectSpawnerFamilies.java` membaca 80 qword dari setiap alamat vtable. Pada beberapa kelas, data fungsi virtual yang valid hanya berada di bagian awal tabel; setelah itu laporan jelas menampilkan string RTTI/field seperti `m_ShopName`, `m_BuyPrice`, dan nama field lain sebagai qword. Karena batas tabel belum ditentukan, entri setelah area fungsi yang tervalidasi harus dianggap data, bukan fungsi virtual. Jangan memakai seluruh 80 entri untuk menentukan ABI atau slot virtual.

## 26.3 Referensi yang perlu diperiksa berikutnya

Dari xrefs RTTI yang diekspor:

- `ItemSpawner` (`0x1812A56B0`): fungsi terkait antara lain `FUN_180376830`, `FUN_1803764B0`, `FUN_1803765A0`, `FUN_180376730`, `FUN_180BF4BB0`, `FUN_18035A7B0`, dan `FUN_18083C8D0`.
- `DirtyItemSpawner` (`0x1812A4E60`): xrefs termasuk `FUN_18034CB50`, `FUN_18034CC40`, `FUN_18034CD40` serta fungsi-fungsi RTTI/constructor terkait.
- `ObjectsSpawner` (`0x1812C8D40`): xrefs termasuk `FUN_1806217C0`, `FUN_180C09A10`, `FUN_180C08B00`, dan `FUN_18032C530`.

Laporan saat ini belum mendekompilasi seluruh fungsi-fungsi tersebut secara terarah. Mereka menjadi target ekspor berikutnya. Jangan simpulkan fungsi-fungsi ini sebagai entry point spawn sebelum isi pseudocode membuktikannya.

## 26.4 Arah kerja

Buat ekspor Ghidra terarah untuk dekompilasi fungsi-fungsi xref di atas dan fungsi `FUN_180826D60` / `FUN_1803655B0`. Jangan membaca 80 slot vtable. Tujuan langsungnya adalah mengidentifikasi fungsi pemilih konfigurasi/objek dan membuktikan jalur pembuatan item, bukan memanggil fungsi internal dari DIMOD.


# 27. ADDENDUM PROGRES — FOCUSED SPAWNER CREATION REPORT (8 DESEMBER 2026)

Laporan Ghidra `reference/gamedll_x64_rwdi/DIMOD_FOCUSED_SPAWNER_CREATION_REPORT.txt` telah dibaca secara penuh. Laporan berisi xref RTTI dan dekompilasi terarah untuk ItemSpawner, DirtyItemSpawner, DroppedItem, CollectableObject, ObjectsSpawner, serta jalur AISpawnBoxDirectional.

## 27.1 Hubungan ItemSpawner dan DroppedItem terkonfirmasi melalui metadata creator

RTTI `DroppedItem` (`0x1812A5090`) mendaftarkan dua field pointer replikasi yang berbeda:
- `m_SpawnerCreator`, offset `0x240`, bertipe RTTI `ItemSpawner` (`0x1812A56B0`), dibuat oleh `FUN_18035A7B0`.
- `m_Creator`, offset `0x360`, bertipe RTTI `ActorDI` (`0x1812DFE50`), dibuat oleh `FUN_18035A6A0`.

Ini membuktikan bahwa DroppedItem dapat menyimpan identitas spawner item dan actor creator secara terpisah. Ini tidak membuktikan bahwa ItemSpawner menciptakan zombie; konteksnya tetap sistem item/drop.

Fungsi `FUN_1809538F0`, `FUN_180931320`, dan `FUN_180959900` melakukan query Object Manager dengan RTTI DroppedItem, lalu memeriksa virtual method `+0x3F0` terhadap pointer creator yang sedang diproses sebelum memanggil `FUN_180354780`. Ini adalah jalur pencarian/pembersihan DroppedItem terkait creator, bukan jalur pembuatan zombie.

## 27.2 ItemSpawner: metadata dan callback, belum ada bukti jalur zombie

Initializer `FUN_1803728E0` mendaftarkan field ItemSpawner seperti:
- `ID` (combo/callback),
- `m_IsVisibleOnStart`,
- `m_Automat`,
- `m_SpawnOnDamage`,
- `m_ConditionMin/Max`,
- `m_CountMin/Max`,
- `m_UpgradeLevel`,
- `m_ItemColor`,
- `m_ItemReqLevel`,
- `m_RespawnInterval`,
- `m_RespawnRangeAfterTake`,
- `m_IsTaken`, `m_Count`, dan `m_StaticObjectId`.

RTTI juga mendaftarkan method `DelayedCreateCollectable` yang diarahkan ke callback `LAB_180372C80` (terlihat pada `FUN_180BF49E0`). Callback ini belum didekompilasi dalam laporan. Fungsi xref lain yang tampak sebagai pembantu RTTI hanya membangun descriptor field; tidak boleh dianggap sebagai spawn entry point.

## 27.3 DirtyItemSpawner adalah keluarga sistem item

RTTI `DirtyItemSpawner` (`0x1812A4E60`) mendaftarkan field `m_Type` (nama item definition), `m_State`, dan `m_Thief`. `FUN_180BF4200` mendaftarkan subclass `DirtyItemProxySpawner`, parent `DirtyItemSpawner`, dengan constructor/callback `FUN_180A5BEB0`. `FUN_180BF4410` mendaftarkan method `SetTaken` ke callback `LAB_18034BD60`. Fungsi yang diekspor untuk field DirtyItemSpawner adalah pembentuk metadata RTTI, bukan implementasi spawn.

## 27.4 CollectableObject: jalur CreateObject terkonfirmasi

`FUN_180373D10` benar-benar membuat objek RTTI `CollectableObject` (`0x1812BD200`) dengan `IGSObject::CreateObject()`. Fungsi ini mengambil ID collectable, memeriksa daftar filter global, menetapkan properti collectable, mesh `blueprint_a.msh`, skin `default_hl`, menyalin posisi dari objek pemanggil, kemudian memanggil `InitObject()` dan `ActivateOnModule()`.

Ini adalah jalur pembuatan collectable yang nyata, tetapi bukan jalur zombie.

## 27.5 ObjectsSpawner merupakan base untuk spawner objek khusus

RTTI `ObjectsSpawner` (`0x1812C8D40`) memiliki subclass yang ditemukan dari initializer:
- `HeavyObjectsSpawner` (`FUN_180C09A10`), parent ObjectsSpawner, size `0x330`, RTTI constructor `FUN_180621A90`.
- `StationaryCannonSpawner` (`FUN_180C08B00`), parent ObjectsSpawner, size `0x2B0`, RTTI constructor/callback `FUN_180A5BEB0`.
- `ObjectsSpawner` sendiri memiliki size `0x270` dan callback/constructor RTTI `FUN_180A5BEB0`.

Field `m_SpawnerCreator` dan `m_FillItemSpawner` yang ditemukan di keluarga ini adalah metadata pointer/replikasi. Implementasi runtime `FUN_180A5BEB0`, `FUN_180621A90`, serta callback `LAB_180372C80` belum diekspor sebagai fungsi terdekompilasi. Jangan menyimpulkan fungsi-fungsi RTTI initializer sebagai implementasi spawn.

## 27.6 Status jalur zombie

Bukti yang tetap paling kuat untuk spawn zombie adalah jalur AISpawnBoxDirectional:
- `FUN_18004B530`: automatic spawn/update, memilih spawn point, memeriksa filter/eligibility, lalu memanggil virtual slot `+0x590`.
- `FUN_18004C000`: factory yang memilih RTTI objek melalui konfigurasi/nama dan memanggil `IGSObject::ReplCreateObject()`; menerima packed parameter yang memuat spawn point index pada high byte dan zombie slot/index pada low byte.
- Adapter spawn pada slot `+0x590` mengarahkan pemanggilan ke factory tersebut.

Belum ada bukti dari laporan ini bahwa ItemSpawner, DirtyItemSpawner, ObjectsSpawner, atau CollectableObject dapat digunakan untuk membuat zombie. Tidak ada fungsi internal yang boleh dipanggil dari DIMOD sebelum ABI, ownership, dan lifecycle dibuktikan.

## 27.7 Aksi Ghidra selanjutnya

Buat ekspor read-only yang menargetkan implementasi runtime yang belum terdekompilasi:
1. `LAB_180372C80` — callback `ItemSpawner::DelayedCreateCollectable`.
2. `FUN_180A5BEB0` — callback/constructor yang direferensikan ObjectsSpawner dan DirtyItemProxySpawner.
3. `FUN_180621A90` — constructor HeavyObjectsSpawner.
4. `LAB_18034BD60` — callback `DirtyItemSpawner::SetTaken`.
5. Fungsi yang dipanggil langsung oleh fungsi-fungsi tersebut, terutama pemanggilan `CreateObject`, `ReplCreateObject`, Object Manager query, dan aktivasi objek.

Jangan lakukan broad vtable scan dan jangan menguji pemanggilan internal dari DIMOD pada tahap ini.


## 28. Review DIMOD_SPAWNER_RUNTIME_CALLBACK_REPORT.txt — 8 Desember 2026

Reviewed the full `DIMOD_SPAWNER_RUNTIME_CALLBACK_REPORT.txt` generated by `ExportSpawnerRuntimeCallbacks.java`.

### Results

- `FUN_180A5BEB0` is a zero-argument function whose entire body is `return;`. It is a no-op callback, not an object creation routine.
- The address has 21,157 references. The large majority are data references from RTTI registration/metadata; the first 100 collected functions are not evidence of runtime spawning. The previous script's 100-function cap made this xref set unsuitable for identifying runtime callers.
- `LAB_180372C80` is registered as ItemSpawner method `DelayedCreateCollectable` by `FUN_180BF49E0`, but Ghidra did not recognize it as a Function, so its body was not decompiled.
- `FUN_180621A90` is identified as HeavyObjectsSpawner constructor. Its direct-call list is dominated by RTTI/field initialization helpers; this is not evidence of zombie creation.
- `LAB_18034BD60` likewise remains a non-Function label in this report.

### Updated conclusion

The ObjectsSpawner/DirtyItemSpawner callback investigation did not reveal a usable zombie creation path. Do not spend more time expanding the 21,157 references to `FUN_180A5BEB0`: it is a shared no-op RTTI callback. ItemSpawner remains an item/collectable-oriented system based on its registered fields and callback name.

The strongest supported zombie path remains `AISpawnBoxDirectional`:
- `FUN_18004B530` performs automatic spawn/update and reaches virtual slot `+0x590`.
- The adapter at `+0x590` calls `FUN_18004C000`.
- `FUN_18004C000` reaches `IGSObject::ReplCreateObject()` and uses the packed spawn-point/zombie-slot argument.

### Next action

Stop investigating the generic ObjectsSpawner callback. Produce a narrow read-only Ghidra export for the AISpawnBoxDirectional execution path: `FUN_18004B530`, `FUN_18004BC40`, `FUN_18004C000`, `FUN_180054860`, `FUN_180054890`, `FUN_1800545D0`, `FUN_180052350`, and `FUN_18004D3C0`. Include all xref callers to `FUN_18004C000` and decompile their containing functions. This is to establish exact factory inputs and a safe runtime integration point; do not call these internal functions from DIMOD until ABI and object lifecycle are proven.

## 29. Review DIMOD_AISPAWNBOX_EXECUTION_REPORT.txt — 8 Desember 2026

Reviewed the complete 2,321-line `DIMOD_AISPAWNBOX_EXECUTION_REPORT.txt` generated by `ExportAISpawnBoxExecutionPath.java`.

### Confirmed execution path

- `FUN_18004B530` is the automatic spawn/update routine. It validates the spawner state and timer, invokes virtual `+0x5A8` to update/prepare it, selects a point through `FUN_18004BC40`, applies optional distance filtering through virtual `+0x5C0`, checks eligibility through virtual `+0x380`, then calls virtual `+0x590`.
- The packed argument passed to `+0x590` is explicitly `(spawnPointIndex << 8) | zombieSlotIndex`. The high byte is read by the factory as `param_4 >> 8`; the low byte is passed as the replication/object slot.
- `FUN_18004C000` is confirmed factory logic. It resolves an object RTTI from spawner configuration, calls `IGSObject::ReplCreateObject()`, stores the spawner pointer on the created object, initializes it, sets spawn-point-derived transform/position data, and performs additional configuration/activation calls. This is a real replicated object creation path, not merely metadata.
- `FUN_1800545D0` queries the Object Manager at global `DAT_18127B388` using SpawnPoint RTTI `DAT_1812803C0`. It filters returned SpawnPoint objects by the spawner's spatial test, creates per-point records, sorts them, and fills the spawner's array at `+0x220` with count/capacity at `+0x228/+0x22C`.
- `FUN_180054890` updates an individual spawn-point record via `FUN_18004F090` and adjusts its weight/value based on the spawner threshold.
- `FUN_180052350` is a thin update wrapper calling `FUN_180054500` and `FUN_18004CD20`.
- `FUN_18004D3C0` performs player/actor proximity and spatial eligibility checks against level entities and configured volumes.
- `FUN_1800524A0` is a debug/status text builder for `AISpawnBoxDirectional`; it assembles labels such as `AISpawnBoxCompound`, `AIs spawned`, `AIs spawned total`, and progress. It is not the spawn factory.

### Critical unresolved adapter

- The report lists `0x180054860` as `<NOT FOUND>`, but the factory xref list contains a direct call at `0x18005487D`, which lies inside the expected adapter region.
- The expected vtable slot `+0x590` therefore still points to the factory adapter region, but Ghidra has not created a Function object for its entry. The adapter body and exact ABI remain unverified.
- The factory xref report lists three references: data at `0x18132F32C`, data at `0x180CBF998`, and the direct call at `0x18005487D`. The direct call is the actionable code reference.

### Next concrete Ghidra action

Run a focused script to disassemble the region beginning at `0x180054860`, inspect the instructions around `0x18005487D`, attempt to establish a function boundary at the adapter entry, and export the resulting listing/decompilation to the Desktop. Do not invoke the adapter or factory from DIMOD until the adapter ABI, null handling, and object lifecycle are verified.


## 30. Adapter inspection script prepared — 8 December 2026

The execution report confirms the automatic AISpawnBoxDirectional path reaches virtual slot `+0x590` and the factory `FUN_18004C000`. Ghidra did not define the expected adapter entry at `0x180054860`, although a direct call to the factory exists at `0x18005487D`.

The read-only Ghidra script `ExportAISpawnBoxAdapter.java` has now been provided in chat. It inspects/disassembles `0x180054840–0x1800548A0`, reports the containing function at `0x180054860` and `0x18005487D`, reads primary vtable slot `0x180CC22B8 + 0x590` and adjacent slots, and exports references to the adapter/callsite/slot. Output goes to the Desktop. No game code is invoked and no program bytes are patched.

Do not call the adapter or factory from DIMOD until the adapter's actual instructions, ABI, null handling, and created-object lifecycle are verified.


---

# 29. HASIL ANALISIS DIMOD_AISPAWNBOX_EXECUTION_REPORT — 8 DESEMBER 2026

Sumber:
`reference/gamedll_x64_rwdi/DIMOD_AISPAWNBOX_EXECUTION_REPORT.txt`

## 29.1 Factory `FUN_18004C000` adalah AI factory, bukan spawner-instance factory

Dekompilasi menunjukkan fungsi ini menerima:
- `param_1`: instance spawner (pointer disesuaikan dengan subobject layout).
- `param_2`: data posisi/transform yang diteruskan oleh adapter.
- `param_3`: data orientasi/transform tambahan.
- `param_4`: packed spawn parameter.

Fungsi memperoleh level melalui `IGSObject::GetLevel`, lalu:
1. Memanggil virtual `+0x540` pada spawner untuk menghasilkan nama konfigurasi berdasarkan low byte `param_4`.
2. Menggabungkan nama tersebut dengan prefix/data `DAT_18127D5B8`.
3. Memakai `FUN_180030DE0` untuk mengakses struktur map konfigurasi.
4. Mencari key nama konfigurasi dan mengambil pointer `CRTTI` dari entri yang cocok.
5. Memanggil `IGSObject::ReplCreateObject(this, pCRTTI, slot, count, false, name)`.
6. Mengatur hubungan AI dengan spawner, menginisialisasi object pada level, dan menerapkan posisi/arah serta state tambahan.

**Kesimpulan:** `FUN_18004C000` membuat objek AI berdasarkan konfigurasi/CRTTI. Ini bukan fungsi yang membuat instance `AISpawnBoxDirectional`.

## 29.2 Factory memiliki dependency penting yang belum dipetakan

- Virtual slot `+0x540` pada spawner: menghasilkan nama konfigurasi AI untuk slot spawn.
- `FUN_180030DE0`: menyediakan struktur map yang dicari berdasarkan nama konfigurasi.
- `IGSObject::ReplCreateObject`: membuat AI menggunakan RTTI hasil lookup.
- Adapter target `0x180054860` tidak berhasil dikenali sebagai Function oleh script export, meskipun referensi call dari `0x18005487D` ditemukan.

## 29.3 Batas bukti

Laporan tidak membuktikan jalur pembuatan instance AISpawnBoxDirectional dari level atau loader. Ia memetakan jalur pembuatan AI setelah instance spawner sudah ada.

Belum aman memanggil `FUN_18004C000` langsung dari DIMOD karena masih memerlukan instance spawner valid, konfigurasi AI yang terdaftar, level, spawn point, serta state internal engine.

## 29.4 Target investigasi Ghidra berikutnya

Buat laporan terarah untuk:
1. Memastikan function boundary dan dekompilasi adapter `0x180054860`.
2. Membaca pointer primary vtable `0x180CC22B8` pada slot `+0x538`, `+0x540`, dan `+0x590`.
3. Mengidentifikasi implementasi virtual `+0x540` yang menghasilkan nama konfigurasi.
4. Menganalisis `FUN_180030DE0` dan referensi/callernya untuk memahami map konfigurasi nama AI ke RTTI.
5. Mencari referensi ke `DAT_18127D5B8` dan jalur pembentukan key konfigurasi.
6. Mencatat caller yang benar-benar memanggil adapter, tanpa menganggap referensi DATA sebagai caller runtime.

Prioritasnya adalah memetakan konfigurasi AI dan adapter, bukan mengulang analisis registry constructor/allocator yang telah dicatat.


# 31. REVIEW DIMOD_AISPAWN_CONFIG_PATH_REPORT.txt — 8 DESEMBER 2026

Sumber:
`reference/gamedll_x64_rwdi/DIMOD_AISPAWN_CONFIG_PATH_REPORT.txt`

## 31.1 Vtable AISpawnBoxDirectional berhasil dipetakan

Primary vtable `0x180CC22B8`:

| Slot | Target | Hasil |
|---|---|---|
| `+0x538` | `FUN_18001B4A0` | Mengembalikan byte dari `this + 0x1C0` |
| `+0x540` | `FUN_18001C350` | Menghasilkan nama konfigurasi untuk AI slot |
| `+0x590` | `FUN_180054860` | Adapter spawn menuju `FUN_18004C000` |

Ghidra awalnya tidak mengenali `FUN_180054860` sebagai Function. Script terbaru berhasil melakukan disassembly dan membuat function boundary.

## 31.2 Virtual +0x538

`FUN_18001B4A0(param_1)` hanya mengembalikan byte dari `param_1 + 0x1C0`. Factory `FUN_18004C000` memanggil slot ini sebagai salah satu pemeriksaan kondisi spawner sebelum melanjutkan spawn.

## 31.3 Virtual +0x540 — konfigurasi AI per slot

`FUN_18001C350(param_1, param_2, param_3)`:
- Mengambil level melalui virtual `+0x370`.
- Jika kondisi level tidak terpenuhi, mengosongkan hasil.
- Jika daftar internal spawner belum memiliki entri, memanggil `FUN_18001B4B0(param_1, param_3)`.
- Mengambil entri terakhir dari array internal pada `param_1[0x39]`, dengan jumlah pada `param_1[0x3A]`.
- Menyalin string konfigurasi dan metadata DWORD ke output.
- Menghapus entri yang dikembalikan dari array internal.

Ini menunjukkan `+0x540` merupakan getter/pengambil konfigurasi nama AI berdasarkan slot, dengan mekanisme cache/list internal. Struktur dan asal konfigurasi belum sepenuhnya dipahami.

## 31.4 Adapter +0x590 terkonfirmasi

`FUN_180054860` membaca spawn-point record berdasarkan high byte packed parameter, menyimpan DWORD dari record tersebut pada offset decimal 700 (`0x2BC`) spawner, lalu memanggil AI factory.

## 31.5 Factory menghubungkan konfigurasi ke RTTI

`FUN_18004C000`:
1. Memanggil virtual `+0x538` untuk memeriksa state.
2. Memanggil virtual `+0x540` menggunakan low byte `param_4` untuk mengambil nama konfigurasi.
3. Menggabungkan string konfigurasi dengan prefix/data global `DAT_18127D5B8`.
4. Mengakses map melalui `FUN_180030DE0` dan mencari key string.
5. Mengambil pointer `CRTTI*` dari entry map yang cocok.
6. Memanggil `IGSObject::ReplCreateObject()` dengan RTTI, slot replication, count, dan nama gabungan.

Initializer `FUN_180BE0340` mengisi `DAT_18127D5B8` dengan string `"Character"`. Jadi prefix map key yang dipakai factory berasal dari string tersebut; key final dibentuk dengan menggabungkan hasil virtual +0x540.

## 31.6 Target investigasi berikutnya

Prioritas berikutnya adalah `FUN_18001B4B0`, karena fungsi ini membangun daftar konfigurasi yang dikonsumsi oleh virtual +0x540.

Buat script Ghidra read-only yang mendekompilasi dan mengekspor:
- `FUN_18001B4B0`
- `FUN_18001B920`
- `FUN_18001BE50`
- `FUN_18001CCB0`
- `FUN_180009F78D0`
- `FUN_180009C50`
- `FUN_180018320`
- `FUN_180037270`
- `FUN_18005E400`
- `FUN_180030DE0`
- `FUN_180030EF0`
- `FUN_180049460`
- `FUN_1800342C0`
- `FUN_18004FD30`

Ekspor xrefs dan caller/callee langsung yang relevan untuk memahami sumber konfigurasi nama AI, pembentukan daftar per spawn slot, struktur map `Character`, dan hubungan key konfigurasi dengan `CRTTI*`.

Output report ke Desktop. Jangan memanggil fungsi game dari DIMOD. Jangan mengulang pencarian registry constructor/allocator yang belum terkait dengan jalur konfigurasi ini.


## 32. REVIEW DIMOD_AISPAWN_CONFIG_SOURCE_REPORT.txt — 8 DESEMBER 2026

Sumber:
`reference/gamedll_x64_rwdi/DIMOD_AISPAWN_CONFIG_SOURCE_REPORT.txt`

Catatan analisis lengkap:
`reference/gamedll_x64_rwdi/DIMOD_AISPAWN_CONFIG_SOURCE_ANALYSIS_NOTES.txt`

### 32.1 Pipeline konfigurasi virtual +0x540

- `FUN_18001C350` adalah implementasi vtable AISpawnBoxDirectional +0x540. Jika daftar internal kosong, ia memanggil `FUN_18001B4B0`, mengambil entri terakhir dari list pada `+0x1C8`, mengembalikan string beserta metadata DWORD, lalu menghapus entri tersebut.
- `FUN_18001B4B0` membangun list konfigurasi dari data level melalui virtual `+0x370`. Ia memanggil `FUN_1809F78D0` untuk memproses/memisahkan string berdasarkan delimiter `;`, menggunakan namespace global `DAT_18127D5B8` ("Character"), memanggil `FUN_18001B920` untuk filter/ekspansi, lalu `FUN_18001BE50` untuk seleksi berbobot berdasarkan data level.
- Hasil akhir disimpan pada list spawner mulai `+0x1C8`, count `+0x1D0`, capacity `+0x1D4`.
- Koreksi: target helper yang benar adalah `FUN_1809F78D0` (bukan `FUN_180009F78D0`). Fungsi ini merupakan helper pemrosesan delimiter/list, bukan factory atau registry.

### 32.2 Object Manager virtual +0x1730 dan +0x1738

- `FUN_18001B920` memeriksa kandidat konfigurasi terhadap tiga RTTI global: `DAT_1812A18F0`, `DAT_18129FAE0`, dan `DAT_1812EF0C0`.
- Untuk kategori yang cocok, `FUN_18005E400` menghasilkan lookup key. Fungsi mencari entry pada map global dari `FUN_180030DE0`, mengambil object konfigurasi/kelas dari pointer RTTI, lalu memanggil virtual `+0x8` untuk memperoleh nama.
- Fungsi kemudian memanggil Object Manager global `DAT_18127B388` melalui virtual `+0x1730` untuk memperoleh daftar nama/record, membandingkannya dengan kandidat, lalu memanggil virtual `+0x1738` saat ditemukan kecocokan untuk memperoleh record tambahan yang dimasukkan kembali ke daftar kandidat.
- Ini adalah operasi enumerasi/ekspansi konfigurasi. Ini berbeda dari query Object Manager `+0x90` yang digunakan untuk mencari live SpawnPoint berdasarkan RTTI. ABI, ownership, dan semantik detail +0x1730/+0x1738 belum terbukti.

### 32.3 Seleksi berbobot

- `FUN_18001BE50` mengelompokkan kandidat memakai data level pada `level + 0xA18`, helper `FUN_180037270`, `FUN_1800370B0`, `FUN_18001DB90`, `FUN_18001C6D0`, dan `FUN_180600550`.
- Fungsi memilih konfigurasi berdasarkan weight/eligibility dan menulis string beserta float metadata ke list spawner yang sama. Ini bukan fungsi pembuatan object.

### 32.4 Jalur CreateObject lain

- `FUN_18001A710` juga memproses konfigurasi level dan namespace Character, kemudian menyelesaikan key ke CRTTI melalui map `FUN_180030DE0` dan memanggil `IGSObject::CreateObject`.
- `FUN_180048150` memanggil `FUN_18001A710`, memproses record tambahan, lalu membuat object lain melalui `IGSObject::CreateObject`, menginisialisasikannya pada level, dan mengatur owner pointer pada offset `+0x830`.
- Kedua fungsi tersebut adalah jalur CreateObject berbasis konfigurasi. Belum ada bukti bahwa keduanya merupakan jalur replicated zombie spawn. Jangan samakan dengan `FUN_18004C000`, yang secara eksplisit menggunakan `IGSObject::ReplCreateObject` pada jalur AISpawnBoxDirectional.

### 32.5 Kesimpulan dan batas bukti

Jalur utama zombie spawn tetap:
`FUN_18004B530 -> virtual +0x590 -> FUN_180054860 -> FUN_18004C000 -> IGSObject::ReplCreateObject`.

Sumber konfigurasi untuk virtual +0x540 sekarang dipetakan lebih jauh:
`FUN_18001C350 -> FUN_18001B4B0 -> FUN_18001B920 -> Object Manager virtual +0x1730/+0x1738 -> FUN_18001BE50 -> list spawner +0x1C8`.

Tiga RTTI global dan implementasi/ABI virtual +0x1730/+0x1738 masih belum teridentifikasi. Belum aman memanggil fungsi internal tersebut dari DIMOD.

### 32.6 Aksi Ghidra berikutnya

Buat export read-only terarah untuk:
1. Scan instruksi CALL indirect dengan displacement vtable +0x1730 dan +0x1738, lalu decompile fungsi pemanggil.
2. Ekspor semua xref ke `DAT_1812A18F0`, `DAT_18129FAE0`, dan `DAT_1812EF0C0`, termasuk dekompilasi containing function.
3. Ekspor xrefs/callers `FUN_18005E400`, `FUN_180037130`, `FUN_180037270`, dan `FUN_1800370B0`.
4. Identifikasi nama semantik tiga RTTI melalui metadata/class registration.
5. Pisahkan referensi DATA/RTTI dari callsite executable.

Output ke Desktop. Jangan patch bytes dan jangan memanggil fungsi game.


# 33. REVIEW DIMOD_AISPAWN_CONFIG_MANAGER_REPORT.txt — 8 DESEMBER 2026

Sumber: `reference/gamedll_x64_rwdi/DIMOD_AISPAWN_CONFIG_MANAGER_REPORT.txt`

## 33.1 Tiga RTTI kategori AI berhasil diidentifikasi

Laporan Ghidra memuat constructor/registrasi CRTTI berikut:
- `FUN_180BF1600` membuat RTTI `HumanAI` pada `DAT_18129FAE0`, base `DAT_18127CE00`, ukuran `0x1220`.
- `FUN_180C35840` membuat RTTI `ZombieAI` pada `DAT_1812EF0C0`, base `DAT_18129FAE0` (`HumanAI`), ukuran `0x1410`.
- `FUN_180BF2AD0` membuat RTTI `InfectedAI` pada `DAT_1812A18F0`, base `DAT_1812EF0C0` (`ZombieAI`), ukuran `0x1420`.

Dengan demikian inheritance yang terkonfirmasi: `HumanAI -> ZombieAI -> InfectedAI` (dibaca dari base ke derived). Tiga alamat tersebut bukan lagi kategori yang belum diketahui.

## 33.2 Pemanggilan Object Manager +0x1730/+0x1738 terkonfirmasi

Scan instruksi menemukan dua callsite executable di `FUN_18001B920`:
- `0x18001BB29`: `CALL qword ptr [RAX + 0x1730]`.
- `0x18001BC64`: `CALL qword ptr [RAX + 0x1738]`.

Urutan dataflow yang terlihat pada dekompilasi:
1. Kandidat diuji terhadap RTTI `InfectedAI`, `HumanAI`, dan `ZombieAI` melalui `FUN_180037130`.
2. Kategori cocok dipetakan menjadi selector `3`, `0`, atau `1` dan diterjemahkan oleh `FUN_18005E400` menjadi lookup key.
3. Entry ditemukan pada map `FUN_180030DE0`; pointer objek konfigurasi/kelas diambil dan virtual `+0x8` dipanggil untuk memperoleh nama.
4. Object Manager global `DAT_18127B388` virtual `+0x1730` dipanggil dengan nama, context/level, dan output list.
5. Hasil dibandingkan dengan kandidat konfigurasi. Jika cocok, kandidat dikeluarkan dari list dan virtual `+0x1738` dipanggil dengan nama, context/level, kandidat yang cocok, serta output list kedua.
6. Record hasil +0x1738 disalin kembali ke daftar kandidat.

## 33.3 Batas bukti

- Identitas RTTI dan inheritance telah dikonfirmasi dari constructor CRTTI, bukan sekadar nama simbol.
- +0x1730 dan +0x1738 terbukti dipakai untuk enumerasi/ekspansi konfigurasi di filter Character/AI.
- Signature C++ native yang tepat, arti setiap argumen secara penuh, aturan ownership/free untuk buffer hasil, dan implementasi target virtual masih belum diketahui.
- Jangan memanggil slot +0x1730/+0x1738 dari DIMOD. Jangan menganggapnya sebagai query live SpawnPoint (+0x90).
- Jalur spawn otomatis tetap `FUN_18004B530 -> virtual +0x590 -> FUN_180054860 -> FUN_18004C000 -> IGSObject::ReplCreateObject`.

## 33.4 Target Ghidra selanjutnya

Buat export read-only terarah untuk menelusuri implementasi virtual +0x1730 dan +0x1738: cari vtable/kelas yang memasang target slot tersebut, semua xref ke target implementasi, dan caller lain yang memakai slot sama. Ekspor dekompilasi fungsi implementasi serta helper yang mengalokasikan/mengisi output array. Prioritaskan identifikasi layout output, count/capacity, ownership dan release path. Output ke Desktop. Jangan patch bytes atau memanggil fungsi game.


# 34. GHIRDA SCRIPT COMPILATION FIX — 8 DESEMBER 2026

## 34.1 Error FindObjectManagerVirtualImplementations.java

Script pertama gagal dikompilasi dengan error:
- `cannot find symbol: class GhidraScript`
- `currentProgram`, `monitor`, `println()`, dan `toAddr()` tidak dikenali.
- `@Override` tidak cocok karena superclass tidak dikenali.
- Ghidra kemudian melaporkan public class tidak ditemukan.

## 34.2 Penyebab dan perbaikan

Penyebab utama adalah import superclass GhidraScript tertinggal. Tambahkan import berikut pada bagian import script:

```java
import ghidra.app.script.GhidraScript;
```

Method/field `currentProgram`, `monitor`, `println()`, dan `toAddr()` diwariskan dari `GhidraScript`; error-error tersebut merupakan efek berantai dari superclass yang gagal dikenali, bukan API yang harus diganti.

Untuk script Ghidra Java berikutnya, pastikan `import ghidra.app.script.GhidraScript;` selalu disertakan ketika class extends GhidraScript. Setelah memperbaiki import, jalankan ulang dan evaluasi error kompilasi baru jika masih ada.


# 35. REVIEW DIMOD_OBJECT_MANAGER_VTABLE_SCAN.txt — 8 DESEMBER 2026

## 35.1 Hasil scan

File `reference/gamedll_x64_rwdi/DIMOD_OBJECT_MANAGER_VTABLE_SCAN.txt` berhasil dibuat dari `gamedll_x64_rwdi.dll`.

Bagian pertama mengekspor xrefs ke global `DAT_18127B388` beserta dekompilasi fungsi-fungsi pemanggil. Bagian kedua menemukan 200 kandidat pasangan pointer executable pada offset relatif `+0x1730` dan `+0x1738`, lalu berhenti pada batas kandidat.

## 35.2 Evaluasi kualitas kandidat

Hasil kandidat belum membuktikan vtable Object Manager. Banyak kandidat berdekatan dengan jarak 8 byte dan targetnya merupakan fungsi inisialisasi RTTI/metadata, misalnya `FUN_180be6920`, `FUN_180be69d0`, dan `FUN_180be6a80`. Ini menunjukkan pemindaian pasangan pointer berdasarkan dua offset saja menghasilkan false positive. Kandidat tersebut tidak boleh dianggap implementasi slot Object Manager.

Jangan ulangi scan luas atau dekompilasi massal dengan kriteria yang sama.

## 35.3 Arah investigasi berikutnya

Fokus pada asal-usul global `DAT_18127B388`: cari xref bertipe WRITE/READ_WRITE, instruksi yang menginisialisasi atau mengisi global, dan constructor/initializer yang menetapkan pointer objek. Setelah jalur penetapan objek ditemukan, telusuri pointer vtable dari objek tersebut dan baru periksa slot `+0x1730` serta `+0x1738`.

Tetap gunakan bukti xref dan alur inisialisasi; jangan menyimpulkan vtable hanya dari pasangan pointer executable.


# 36. REVIEW DIMOD_OBJECT_MANAGER_INITIALIZER.txt — 8 DESEMBER 2026

Sumber:
`reference/gamedll_x64_rwdi/DIMOD_OBJECT_MANAGER_INITIALIZER.txt`

## 36.1 Hasil yang terkonfirmasi

- Global target adalah `DAT_18127B388` pada alamat `0x18127B388`.
- Nilai statis global di file adalah `0x0`, konsisten dengan global pointer yang belum memiliki nilai pada image statis.
- Laporan menemukan ribuan referensi ke global (nomor referensi setidaknya mencapai #4.900 pada bagian yang diperiksa).
- Sampel referensi yang diperiksa merupakan instruksi READ seperti `MOV RCX, qword ptr [0x18127B388]`; semuanya ditandai `WRITE CANDIDATE: false`.
- Belum ada bukti dari laporan ini tentang instruksi yang menulis langsung ke global atau constructor yang menginisialisasinya.
- Karena itu, laporan belum mengidentifikasi initializer. Banyaknya READ hanya mengonfirmasi bahwa global dipakai luas sebagai pointer Object Manager; itu tidak mengungkap asal pointer.

## 36.2 Evaluasi metode

Laporan berbasis xref belum cukup untuk menyimpulkan tidak ada write. Akses tulis bisa terlewat oleh klasifikasi reference Ghidra, atau alamat global dapat diteruskan melalui LEA ke fungsi lain yang melakukan assignment secara tidak langsung.

Jangan menganggap salah satu fungsi READ sebagai initializer. Jangan melakukan dekompilasi massal atas ribuan pemanggil.

## 36.3 Aksi Ghidra berikutnya

Gunakan script read-only `FindObjectManagerGlobalWritePaths.java` yang:
1. Memeriksa P-code seluruh instruksi untuk operasi STORE yang alamat konstannya tepat `0x18127B388`.
2. Memeriksa semua xref ke global dan memisahkan reference WRITE/READ_WRITE dari READ.
3. Mengidentifikasi instruksi LEA yang mengambil alamat global (bukan isi pointer), lalu mengekspor konteks instruksi dan CALL terdekat untuk menemukan fungsi yang mungkin menerima alamat global sebagai output.
4. Menampilkan ringkasan jumlah READ, WRITE, direct P-code STORE, dan address-escape candidate.
5. Menulis laporan ke Desktop tanpa mengubah byte/program listing.

Jika tidak ditemukan direct STORE maupun LEA/address-escape, investigasi berikutnya harus beralih ke relocation/data initializer dan fungsi startup/registration yang mungkin mengisi global melalui helper, bukan mengulang pemindaian xref READ.


# 37. PIVOT KE DATA.PAK — REVIEW CRAWLER DATA0.PAK — 8 DESEMBER 2026

**Perubahan prioritas berdasarkan keputusan pengguna:** seluruh reverse engineering native/Ghidra untuk zombie spawner dihentikan sementara. Jangan melanjutkan pencarian global, vtable, assembly, fungsi DLL, atau script Ghidra. Fokus pada jalur modding normal melalui Data.pak, script, preset, dan konfigurasi game. Reverse engineering native hanya boleh dipertimbangkan kembali jika pengguna secara eksplisit meminta.

## 37.1 Lokasi referensi dan tata letak dokumentasi

- Memory/progress utama berada di `reference/memory.md`.
- Crawler arsip Data0.pak berada di `reference/data0.pak_crawler.txt`.
- Ke depannya, laporan hasil pemeriksaan Data.pak, catatan dokumentasi, dan data referensi proyek harus disimpan di folder `reference/`, bukan `external/`.
- Catatan Ghidra lama tetap menjadi arsip historis; jangan dianggap sebagai instruksi untuk meneruskan investigasi aktif.

## 37.2 Temuan langsung dari crawler Data0.pak

Crawler berisi 3.272 baris dan memperlihatkan beberapa jalur file yang sangat relevan:

### A. Preset objek spawner

Di direktori `data/presets/` terdapat:
- `aideadbodyspawnboxauto.pre`
- `aispawnbox.pre`
- `aispawnboxarena.pre`
- `aispawnboxcompound.pre`
- `aispawnboxdensity.pre`
- `aispawnboxdirectional.pre`
- `aispawnboxnumber.pre`
- `aispawnboxwaves.pre`
- `aispawnbox_pre.def`

Ini merupakan petunjuk data paling langsung untuk mempelajari konfigurasi/jenis objek spawner yang memang disediakan game. Isi file belum diperiksa; jangan menyimpulkan field atau perilakunya hanya dari nama file.

### B. Quest dan invoke scripts

Di `data/quests/` terdapat pasangan file quest XML dan script invoke per area, misalnya:
- `act1a/act1a_main_quest.xml`, `act1a/act1a_side_quest.xml`, `act1a/act1a_invoke.scr`
- `act2a/act2amain_quest.xml`, `act2a/act2aside_quest.xml`, `act2a_invoke.scr`
- `act3a/act3a_main_quest.xml`, `act3a/act3a_side_quest.xml`, `act3a_invoke.scr`
- Area lain: `act3b`, `act3c`, `act4a`, `act4b`, `buildinginterior`, `cityhalla`, `cityhallb`, `hotel`, `intro`, `market`, `parkinglot`, `policestation`, `rwhite`, `rwhite_city`, `rwhite_jungle`, `sewers`, `testenemy`, `testmapbalance`, dan `testmapdi`.

File-file tersebut adalah kandidat untuk menemukan bagaimana game memicu event/encounter dan menghubungkannya ke objek level. Isi aktualnya belum diperiksa.

### C. Preset editor untuk membuat zombie

Di `data/wizard/templates/` terdapat template:
- `stamp_zombie_01/stamp_zombie_01.scr`
- `stamp_zombie_01_burn/stamp_zombie_01_burn.scr`
- `stamp_zombie_01_poison/stamp_zombie_01_poison.scr`
- `stamp_zombie_03/stamp_zombie_03.scr`

Crawler juga mencantumkan template `stamp_melee_enemy_01`, `stamp_melee_enemy_02`, serta template musuh lain. Nama dan lokasi ini menunjukkan adanya template editor untuk menempatkan zombie, tetapi belum membuktikan template tersebut dapat dipanggil saat gameplay berlangsung. Periksa isi script sebelum membuat klaim.

### D. Input dan event

File terkait input/event yang terlihat pada root `data/`:
- `handleinputs.def`
- `inputactions.def`
- `inputenums.def`
- `inputs.scr`
- `inputs_menu.scr`
- `gameevents.def`
- `animeventdata.scr`

File-file ini layak diperiksa untuk mengetahui apakah ada mekanisme input atau event yang dapat digunakan oleh script mod. Belum ada bukti bahwa modder dapat menambahkan hotkey gameplay hanya melalui file tersebut.

### E. AI zombie

Di `data/ai/zombie/`:
- `vessel_data.scr`
- `vessel_data_preset_0.scr`
- `vessel_data_preset_1.scr`
- `vessel_data_preset_custom_0.scr` sampai `vessel_data_preset_custom_16.scr`
- `vessel_goals.def`
- `vessel_sound_types.def`
- `vessel_timing_events.def`

Ini relevan untuk konfigurasi dan perilaku zombie, tetapi bukan bukti langsung tentang fungsi spawn.

### F. DLC arena spawner scripts

Di `data/dlc/ai/spawners/` terdapat:
- `arenasimpleprogram.scr`
- `arena_a_simpleprogram.scr`
- `arena_b_simpleprogram.scr`
- `arena_c_simpleprogram.scr`
- `arena_d_simpleprogram.scr`

Ini kandidat script yang menarik untuk mempelajari logika spawner yang digunakan dalam mode arena. Belum diperiksa isi atau hubungannya dengan sistem spawn utama.

## 37.3 Kesimpulan yang didukung crawler

Crawler menunjukkan Data0.pak memiliki:
- Definisi preset untuk beberapa tipe AISpawnBox.
- Quest XML dan invoke scripts.
- Template editor untuk menempatkan beberapa jenis zombie.
- File konfigurasi AI zombie.
- File input/event.
- Script spawner khusus arena.

Ini cukup untuk membenarkan investigasi Data.pak secara terarah. Namun crawler hanya menunjukkan keberadaan dan lokasi file, bukan isi, sintaks, API yang tersedia, atau kemampuan memanggil spawn secara manual saat gameplay.

## 37.4 Langkah berikutnya — inspeksi file teks, bukan binary

Minta pengguna mengekstrak hanya file kandidat berikut dari Data0.pak (jaga struktur folder) atau mengunggah file-file tersebut:
1. `data/presets/aispawnbox*.pre` dan `aispawnbox_pre.def`.
2. `data/dlc/ai/spawners/*.scr`.
3. `data/wizard/templates/stamp_zombie_01*/stamp_zombie_*.scr` serta `stamp_zombie_03/stamp_zombie_03.scr`.
4. Satu quest XML dan invoke script yang memuat encounter/spawn, setelah kandidat ditemukan melalui pencarian teks.
5. `data/handleinputs.def`, `data/inputactions.def`, `data/inputenums.def`, `data/inputs.scr`, dan `data/gameevents.def` hanya jika perlu menguji pemicu input/event.

Analisis isi script/config dengan pencarian teks dan perbandingan file. Prioritaskan memahami format preset dan script spawner yang sudah ada, lalu temukan contoh yang memicu spawn. Jangan meminta pengguna membuka Ghidra atau menganalisis assembly.

## 37.5 Sasaran uji pertama

Sebelum membuat manual hotkey spawner, buat satu mod Data3.pak kecil yang mengubah parameter dari spawner quest/arena yang sudah ada dan menguji apakah override bekerja. Setelah mekanisme preset/quest dipahami, baru evaluasi apakah sistem script mendukung pemicu gameplay yang dapat dipakai ulang.

Pisahkan status berikut:
- **Terbukti:** file/folder ada di Data0.pak berdasarkan crawler.
- **Belum diperiksa:** isi file, sintaks, referensi silang, dan fungsi spesifik.
- **Belum terbukti:** spawn manual arbitrary dari hotkey saat gameplay.


# 38. INSPEKSI LANGSUNG HASIL EKSTRAK DATA0.PAK DI REPOSITORY — 8 DESEMBER 2026

Sumber: `reference/Data0.pak/` pada branch `feature/zombie-spawner`.

Pengguna mengunggah hasil ekstraksi Data0.pak ke repository. Isi file teks berhasil dibaca langsung melalui GitHub. Ini menggantikan kebutuhan meminta pengguna mengemas ulang file kandidat.

## 38.1 Temuan terkonfirmasi: format preset AISpawnBox

`data/presets/aispawnbox.pre` mendefinisikan `PresetDef("AI Preset")` dan field:
- `m_AIType` default `zombie`
- `m_AIPresets`
- `m_BeforeSpawnSoundStartRange`
- `m_BeforeSpawnSoundStartRangeMin`
- `m_MinAIsToMakeSound`
- `m_SpawnerBeforeSpawnSounds`
- mengabaikan `m_DirectorAIPreset`
- memanggil `declare_ai_presets()` dari `AISpawnBox_pre.def`.

`aispawnboxnumber.pre`, `aispawnboxwaves.pre`, dan `aispawnboxdensity.pre` juga menggunakan AI type zombie serta default daftar preset zombie male/female. Ini mengonfirmasi file-file tersebut adalah definisi konfigurasi/preset AISpawnBox, bukan script pemanggil spawn mandiri.

`aispawnbox_pre.def` berisi deklarasi preset bernama untuk beragam boss/infected/zombie dan mengisi field `m_AIPresets` dengan identifier AI yang digunakan game.

## 38.2 Temuan terpenting: script spawner arena

`data/dlc/ai/spawners/arenasimpleprogram.scr` mendeklarasikan DSL/script directives:
- `Program(s)`
- `Wave()`
- `Spawn(f, f)`
- `Preset(s, f, f)`
- `Place(s)`
- `DelayBtwSpawns(f)`
- `Condition(s, f)`
- `Pause(f)`
- `RunProgram(s, i)`
- `AddLevelPerPlayer(f)`
- `AddLevelPerSeq(f)`

Contoh isi:
- `Program("Base")` berisi `Wave()`, `Spawn(4.0, 0.0)`, dua deklarasi `Preset(...)`, `Place("close")`, `DelayBtwSpawns(1)`, dan `Condition("count", 2)`.
- Program lain menggunakan kondisi count/time, pause, dan beberapa preset.
- Di akhir file, program dijalankan berurutan dengan `RunProgram("Base", 3)`, `RunProgram("Hard", 1)`, dan `RunProgram("Boss", 1)`.

`arena_a_simpleprogram.scr` menggunakan bentuk lain:
- `Spawn("JungleVillageVessel", 2.0, 0.0)`
- `Spawn("JungleVillageInfected", 0.0, 0.5)`
- `Place("close")`
- `DelayBtwSpawns(1)`
- `Condition("time", 10)` atau `Condition("count", 0)`
- `RunProgram("Normal", 1)` dan `RunProgram("Boss", 1)`.

Ini bukti langsung bahwa script game memiliki DSL untuk mendefinisikan sequence/group/wave spawn AI pada mode arena. Namun belum membuktikan bahwa `Spawn` dapat dipanggil sebagai fungsi bebas dari quest script atau hotkey mod. Directive tersebut tampak menjadi bagian dari program arena yang dijalankan oleh sistem arena.

## 38.3 Wizard stamp zombie bukan runtime spawner

`wizard/templates/stamp_zombie_01/stamp_zombie_01.scr` dan template burn hanya mendefinisikan metadata editor:
- `Id`
- `Title`
- `Description`
- `Structure()`
- `Group("Quest Header")`
- `Property("Start Point")`
- `Property("Target PXSL")`

Jadi template stamp ini merupakan definisi struktur/template editor, bukan bukti fungsi spawn runtime.

## 38.4 Input dan game event

`inputactions.def` mendefinisikan daftar action ID seperti movement, attack, map, jump, reload, developer menu, dan lainnya. `handleinputs.def` hanya mendefinisikan mode penanganan input (ALL/NONE/REQUIRED_ONLY/WITHOUT_REQUIRED). `gameevents.def` yang diperiksa memuat event seperti bullet time, object carried/thrown, duck, jump, weapon reload, healthex used, dan neutral harmed.

File yang diperiksa belum menunjukkan mekanisme menambahkan hotkey baru yang dapat memanggil script spawn. `inputs.scr` berisi binding action ke perangkat/input, tetapi belum ada bukti hook dari input action ke fungsi script kustom.

## 38.5 Kesimpulan dan langkah berikutnya

- **Terbukti:** Data0.pak berisi script DSL arena dengan operasi `Spawn` dan sequence control.
- **Terbukti:** preset AISpawnBox mendefinisikan AI type, pilihan AI preset, dan parameter suara spawn.
- **Terbukti:** wizard zombie stamp adalah metadata template editor.
- **Belum terbukti:** apakah DSL arena dapat dipakai di luar arena, apakah directive `Spawn` dapat dipanggil dari quest/invoke script, dan apakah mod Data.pak dapat mendaftarkan hotkey yang menjalankan sequence tersebut.

Langkah berikutnya adalah membaca `arena_b_simpleprogram.scr`, `arena_c_simpleprogram.scr`, `arena_d_simpleprogram.scr`, lalu mencari referensi `simpleprogram`, `RunProgram`, dan `Spawn(` di seluruh file quest/invoke/arena yang sudah diekstrak. Tetap data/script-only; jangan melanjutkan Ghidra atau analisis DLL.


# 39. INSPEKSI LANJUTAN QUEST XML DAN UJI ARENA SINGLE-SPAWN — 8 DESEMBER 2026

## 39.1 Arena A/B/C/D memakai DSL yang sama

File yang diperiksa langsung:
- `data/dlc/ai/spawners/arena_a_simpleprogram.scr`
- `arena_b_simpleprogram.scr`
- `arena_c_simpleprogram.scr`
- `arena_d_simpleprogram.scr`

Keempat file memiliki struktur dan isi yang sama pada bagian yang diperiksa. Signature:
- `Program(s)`
- `Group()`
- `Spawn(s, f, f)`
- `Place(s)`
- `DelayBtwSpawns(f)`
- `Condition(s, f)`
- `Pause(f)`
- `RunProgram(s, i)`
- `AddLevelPerPlayer(f)`
- `AddLevelPerSeq(f)`
- `BeginLevel(i)`
- `AddLoopNbPerSequence(f)`

Identifier spawn yang dipakai file arena termasuk `JungleVillageVessel`, `JungleVillageInfected`, `CityVesselMarket`, `HotelInfectedTourist`, dan `BossZombieCorruptor` / `BossInfectedRamer`.

File `campaign_arena.scr` memetakan Arena A-D ke map `arena_a` sampai `arena_d`.

## 39.2 Quest XML menunjukkan spawner sebagai objek level yang sudah ditempatkan

`data/quests/_underlay/quests_object_defs.xml` mendefinisikan QuestObject bernama `Spawner` yang menerima class:
- `AISpawnBoxNumber`
- `AIDeadBodySpawnBoxNumber`
- `AIDeadBodySpawnBoxAuto`

`data/quests/act1a/act1a_main_quest.xml` memiliki referensi objek level seperti:
- `Bungalow1_zombies_001` dengan class `AISpawnBoxNumber`
- `Bungalow1_zombies_002` dengan class `AISpawnBoxNumber`
- `Bungalow1_zombies_003` dengan class `AIDeadBodySpawnBoxAuto`
- `Bungalow1_zombies_004` dengan class `AISpawnBoxNumber`
- `Bungalow1_zombies_005` dengan class `AIDeadBodySpawnBoxAuto`
- `Bungalow1_zombies_006` dengan class `AISpawnBoxNumber`

Referensi tersebut muncul dalam phase `type="kill"` melalui elemen `<Spawner>`. Artinya quest phase mengacu ke objek spawner yang sudah ada di level; file quest XML yang diperiksa tidak membuat objek spawner baru dan tidak mendefinisikan koordinat spawn baru.

`testenemymain_quest.xml` hanya menyebut `AISpawnBoxNumber` di komentar instruksi `kill`, bukan contoh deklarasi pemanggilan spawn. `act1a_invoke.scr` dan invoke scripts lain yang diperiksa berisi daftar `QuestStage(...)`, bukan API spawn manual.

## 39.3 Kandidat uji Data3.pak dibuat

File kandidat ditambahkan ke repository:
- `mods/arena_single_spawn_test/data/dlc/ai/spawners/arena_a_simpleprogram.scr`
- `mods/arena_single_spawn_test/README.md`

Script kandidat menggunakan satu deklarasi:
```
Spawn("JungleVillageInfected", 1.0, 0.0)
```
di dalam `Program("DIMOD_Test")`, lalu:
```
BeginLevel(-2)
Pause(5)
RunProgram("DIMOD_Test", 1)
```

Ini adalah **uji diagnostik** untuk override script arena, bukan implementasi final dan bukan bukti jumlah satu AI. Arti dua argumen float pada `Spawn(s,f,f)` belum didokumentasikan secara pasti. Pengujian in-game diperlukan untuk mengonfirmasi apakah directive berjalan dan berapa AI yang muncul.

## 39.4 Cara membuat Data3.pak

Panduan Overkiller menyatakan Data3.pak dapat dibuat sebagai arsip ZIP melalui 7-Zip dengan struktur root `data/`, kemudian ditempatkan di folder `DI` game. Panduan Draco Agariz juga menyarankan penggunaan Data3.pak sebagai override dengan struktur path yang sama. Sumber:
- https://steamcommunity.com/sharedfiles/filedetails/?id=3479649672
- https://steamcommunity.com/sharedfiles/filedetails/?id=3558891961

Untuk uji ini, arsip harus memuat path `data/dlc/ai/spawners/arena_a_simpleprogram.scr` (bukan folder `mods/arena_single_spawn_test` di dalam archive).

## 39.5 Kesimpulan saat ini

- **Terbukti:** arena scripts mempunyai DSL `Spawn` yang dijalankan melalui `RunProgram`.
- **Terbukti:** quest XML mengacu ke objek spawner yang telah ditempatkan di level.
- **Belum terbukti:** mengaktifkan spawn arbitrary dari quest/hotkey pada campaign/free-roam.
- **Belum terbukti:** angka `1.0, 0.0` pada signature `Spawn(s,f,f)` menjamin tepat satu AI.
- **Langkah pengguna yang diperlukan:** buat Data3.pak dari folder `data` pada kandidat test dan uji Arena A. Laporkan apakah game memuat normal dan apakah infected muncul.

Tetap tidak melakukan Ghidra/native reverse engineering kecuali pengguna secara eksplisit mengubah instruksi.


# 40. PERSIAPAN ARSIP DATA3.PAK DAN PETUNJUK AKSES ARENA A — 8 DESEMBER 2026

## 40.1 Cara masuk ke Arena A
- Arena A bukan opsi New Game atau Load Game di menu utama.
- Pemain memuat campaign/save biasa, lalu menggunakan papan Fast Travel di lokasi mana pun setelah fitur Fast Travel terbuka (panduan komunitas menyebut mulai Chapter 2) dan memilih Arena Lobby.
- Di Arena Lobby, pilih pintu Arena A. Arena A adalah salah satu dari empat arena Bloodbath Arena.
- Referensi eksternal: Steam Community guide menyebut Arena Lobby dapat dicapai dari Fast Travel setelah Chapter 2; TrueAchievements juga menyebut fast travel ke Arena Lobby lalu masuk Arena A.

## 40.2 Arsip uji dibuat dan diverifikasi
- Dibuat arsip Data3.pak dari kandidat mods/arena_single_spawn_test/data/dlc/ai/spawners/arena_a_simpleprogram.scr.
- Isi ZIP diverifikasi: hanya data/dlc/ai/spawners/arena_a_simpleprogram.scr pada root arsip; testzip() mengembalikan None (arsip sehat).
- Arsip berisi satu deklarasi Spawn("JungleVillageInfected", 1.0, 0.0) dalam Program("DIMOD_Test"), lalu BeginLevel(-2), Pause(5), dan RunProgram("DIMOD_Test", 1).
- Nilai float pada directive Spawn belum diketahui sepenuhnya; satu deklarasi tidak menjamin hasil tepat satu AI. Ini uji apakah override script arena dibaca dan program spawn berjalan.

## 40.3 Tindakan pengguna untuk pengujian pertama
1. Backup/rename Data3.pak lama bila ada.
2. Salin arsip hasil build ke folder DI game (folder yang sama dengan Data0.pak).
3. Load save campaign biasa. Dari Fast Travel pilih Arena Lobby (Fast Travel tersedia setelah Chapter 2), kemudian masuk Arena A.
4. Tunggu setidaknya 5 detik setelah sequence arena mulai dan amati apakah infected muncul.
5. Laporkan apakah game berhasil masuk arena, apakah ada error/crash, dan apakah infected muncul (serta jumlahnya). Untuk menonaktifkan uji, hapus Data3.pak atau pulihkan backup.

Status: arsip siap, belum diuji in-game. Tidak ada Ghidra/native reverse engineering yang dilakukan.
