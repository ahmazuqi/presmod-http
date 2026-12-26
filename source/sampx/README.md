# sampx

Plugin client (`sampx.asi`) untuk SA-MP **0.3.7-R1** dan **0.3.DL-R1**, dibangun di atas
[plugin-sdk](https://github.com/DK22Pac/plugin-sdk) dan [SAMP-API](https://github.com/BlastHackNet/SAMP-API).
Tanpa launcher, tanpa CEF. Pemain yang tidak memasang plugin tetap bisa main dengan fitur bawaan (fallback).

## Fitur

| # | Fitur | Cara kerja | Fallback tanpa plugin |
|---|-------|------------|-----------------------|
| 1 | Custom skin | Model *carrier* (skin dasar) diganti DFF/TXD dari server | Skin carrier / native `AddCharModel` di 0.3.DL |
| 2 | Custom vehicle | Model kendaraan carrier diganti DFF/TXD | Kendaraan carrier asli |
| 3 | Timecyc preset | `timecyc.dat` dari server ditulis ke tabel `CTimeCycle` | Timecyc default |
| 4 | Custom weapon/vehicle sound | Hook `CAEWeaponAudioEntity::WeaponFire`, loop mesin via BASS | Suara asli |
| 5 | Swap weapon/vehicle sound | Ganti tipe senjata saat fire / salin `tVehicleAudioSettings` | Suara asli |
| 6 | Efek GTA SA | `FxManager` (partikel), toggle `CPostEffects`, camera shake | Tidak tampil |
| 7 | Local sound FX | BASS 2D/positional (volume + pan dari kamera) | Tidak terdengar |
| 8 | Custom UI | Renderer native `CSprite2d`/`CFont`, anchor + pivot + unit dp | Gamemode pakai dialog/textdraw |
| 9 | Custom object + anim | Model objek carrier diganti, IFP diputar per objek | Objek carrier / `AddSimpleModel` di 0.3.DL |
| 10 | Custom anim | IFP dimuat ke `CAnimManager`, di-blend ke ped pemain | Anim bawaan |

Sinkronisasi: server mengirim perintah ke semua pemain yang memakai plugin, dan setiap client
memprosesnya secara lokal. Suara tembakan otomatis tersinkron karena hook berjalan untuk setiap
tembakan yang terlihat client (termasuk pemain lain).

## Build

Butuh Visual Studio 2022 (toolset C++ x86), CMake 3.20+, dan plugin-sdk yang sudah di-build (`Plugin.lib`).

```powershell
git clone https://github.com/DK22Pac/plugin-sdk C:\dev\plugin-sdk
```

Build `plugin_sa` dari solution plugin-sdk (konfigurasi Release, Win32) sampai ada `C:\dev\plugin-sdk\output\lib\Plugin.lib`.

```powershell
cmake -S client/sampx -B client/sampx/build -A Win32 -DPLUGIN_SDK_DIR=C:/dev/plugin-sdk
```

```powershell
cmake --build client/sampx/build --config Release
```

Hasil: `client/sampx/build/Release/sampx.asi`. Wajib Release, karena layout struct SAMP-API berbeda di Debug.

## Pemasangan di client

1. Pasang ASI loader (Silent's ASI Loader atau CLEO 4) di folder GTA SA 1.0 US.
2. Salin `sampx.asi` ke folder GTA.
3. Cache aset disimpan di `GTA/sampx_cache`, log di `GTA/sampx.log`.

## Setup server

1. Tambahkan `pawnraknet` ke baris `plugins` di `server.cfg` (taruh paling depan). File plugin-nya sudah ada di folder `plugins/`.
2. Host folder aset (DFF/TXD/IFP/WAV/MP3/OGG/DAT) di HTTP biasa, misalnya `http://host/sampx/`.
3. Include di gamemode, setelah `a_samp` dan sebelum modul lain:

```pawn
#include <Pawn.RakNet>
#include <sampx>

public OnGameModeInit()
{
    SX_SetAssetURL("http://host/sampx/");
    SX_AddCharModel(287, 20001, "SEB.dff", "SEB.txd");
    SX_AddVehicleModel(411, "infernus_custom.dff", "infernus_custom.txd");
    SX_RegisterWeaponSound(24, "deagle.wav", 80.0, 1.0);
    SX_RegisterWeaponSwap(22, 24);
    SX_RegisterEngineSound(411, "v8_loop.wav");
    SX_RegisterVehicleSwap(560, 411);
    SX_RegisterObjectAnim(19379, "flag.ifp", "wave");
    SX_SetDefaultTimecyc("timecyc_esrp.dat");
    return 1;
}

public SX_OnPlayerReady(playerid, client)
{
    SX_UICreate(playerid, 1, -1, "panel", "ax|0.5|ay|0.5|px|0.5|py|0.5|w|420|h|240|color|101018D8|alpha|0");
    SX_UICreate(playerid, 2, 1, "button", "ax|0.5|ay|1|px|0.5|py|1|y|-20|w|200|h|48|color|2A6BFFFF|hover|4A8BFFFF|text|OK|align|c");
    SX_UIFade(playerid, 1, 1.0, 250);
    SX_UICursor(playerid, true);
    return 1;
}

public SX_OnPlayerUIClick(playerid, elementid)
{
    if (elementid == 2) {
        SX_UIClear(playerid);
    }
    return 1;
}
```

Gunakan `SX_IsActive(playerid)` untuk memilih jalur fitur custom atau fallback.

## Model carrier

GTA SA tidak bisa menambah slot model baru tanpa limit adjuster, jadi plugin mengganti model yang
sudah ada (*carrier*). Pilih carrier yang jarang dipakai dan unik per model custom, karena semua
entity dengan ID carrier akan ikut berubah di client yang memakai plugin.

- Skin & objek di 0.3.DL memakai artwork native (`SX_AddCharModel` / `SX_AddSimpleModel` memanggil
  `AddCharModel` / `AddSimpleModel`). Client 0.3.7 + plugin menerima carrier `baseid`.
- Kendaraan tidak didukung native di 0.3.DL, jadi semua client dengan plugin memakai carrier.
- Ped dan kendaraan baru diganti saat tidak ada entity carrier yang ter-stream, untuk menghindari crash.

## Protokol

Server ke client: `SendClientMessage` dengan prefix `#SX:` lalu `>` (lanjut) atau `.` (akhir),
payload dipisah `|`. Pesan ini disaring di hook `CChat::AddMessage`, jadi tidak tampil di chat dan
hanya dikirim setelah handshake. Client ke server: `/sx <payload>` yang dicegat lewat Pawn.RakNet
(`IRPC` ServerCommand) sehingga tidak sampai ke `OnPlayerCommandText`.

| Perintah | Argumen |
|----------|---------|
| `ack` | proto, assetUrl |
| `file` | name, version, size |
| `model` | ped/veh/obj, carrierId, dff, txd |
| `objanim` | modelId, ifp, anim, loop |
| `tcyc` | file (kosong = restore) |
| `wsnd` / `wswap` | weaponId, file, range, volume / weaponId, asWeaponId |
| `vsnd` / `vswap` | modelId, file, range, volume, minPitch, maxPitch, mute / modelId, asModelId |
| `sfx` / `sfxstop` | handle, file, w/p/v/o, target, x, y, z, range, volume, loop / handle |
| `fx` / `fxstop` | handle, name, w/p/v/o, target, x, y, z, durationMs / handle |
| `postfx` | nightvision/heathaze/grain/cctv/speedfx/darkness/radiosity/rain, 0/1/-1 |
| `shake` | force |
| `ifp` / `anim` / `animstop` | file / playerId, ifp, anim, loop, partial, delta / playerId |
| `ui+` / `ui=` / `ui-` | id, parent, type, props... / id, props... / id |
| `uifade` / `uiclear` / `uicursor` | id, alpha, ms / - / 0/1 |

Properti UI: `ax ay` anchor (0..1), `px py` pivot (0..1), `x y` offset (dp, basis 1080p),
`w h` (≤1 = persen parent, >1 = dp), `color hover fill` (RRGGBBAA), `text font size align(l/c/r)`,
`shadow outline visible click value alpha parent txd tex`. Tipe: `panel text sprite button bar`.

## Status verifikasi

- `include/sampx.inc` lolos compile dengan pawncc 3.10.7 tanpa warning.
- `sampx.asi` ter-compile dengan MSVC 14.44 (VS 2022 Build Tools), Win32 Release, tanpa warning
  dari kode sampx. Dependensi runtime: `bass.dll` (sudah ada di folder GTA dari SA-MP).
- SAMP-API di-pin ke commit branch `multiver` (branch `master` tidak memiliki CMake dan header 0.3.DL).
- Belum diuji in-game. Yang perlu dicek pertama kali:
  offset `CChat::AddMessage` (R1 `0x645A0`, DL `0x67BE0`) dan entry point `samp.dll`
  (R1 `0x31DF13`, DL `0xFDB60`), skala font `kFontPixelsPerScale` di `ui.cpp`, dan skala
  kolom timecyc di `timecyc.cpp`.
