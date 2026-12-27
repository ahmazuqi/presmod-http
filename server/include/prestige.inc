/*
 * prestige.inc — Pawn API for the Prestige client mod
 * Part of the Presmod framework.
 *
 * Credits: Ar Sheeran Dev
 *
 * Drop-in replacement for sampx.inc.
 * Does NOT require Pawn.RakNet.
 *
 * Client→server messages arrive via RPC 50, intercepted directly inside
 * presmod_http.dll/.so using a custom RakNet memory hook built into the
 * plugin. The plugin decodes the packet and calls public Prestige_OnRPC
 * on the main thread. No command-text abuse, no extra plugin needed.
 *
 * Include AFTER a_samp (and nex-ac if used). presmod_http must be loaded
 * before this script.
 */

#if defined _prestige_included
    #endinput
#endif
#define _prestige_included

/* ------------------------------------------------------------------ */
/*  Protocol & limits                                                  */
/* ------------------------------------------------------------------ */
#define PM_PROTOCOL             1
#define PM_CHUNK                120
#define PM_LINE                 512

#if !defined PM_MAX_FILES
    #define PM_MAX_FILES        256
#endif
#if !defined PM_MAX_MODELS
    #define PM_MAX_MODELS       128
#endif
#if !defined PM_MAX_SOUNDS
    #define PM_MAX_SOUNDS       64
#endif
#if !defined PM_MAX_VARIANTS
    #define PM_MAX_VARIANTS     64
#endif
#if !defined PM_MAX_WEAPON_SKINS
    #define PM_MAX_WEAPON_SKINS 16
#endif
#if !defined PM_MAX_IFP
    #define PM_MAX_IFP          32
#endif

/* ------------------------------------------------------------------ */
/*  Client type constants                                              */
/* ------------------------------------------------------------------ */
#define PM_CLIENT_NONE          0
#define PM_CLIENT_037R1         1
#define PM_CLIENT_03DL          2
#define PM_CLIENT_ANDROID       3

/* ------------------------------------------------------------------ */
/*  Model type constants                                               */
/* ------------------------------------------------------------------ */
#define PM_MODEL_PED            0
#define PM_MODEL_VEHICLE        1
#define PM_MODEL_OBJECT         2
#define PM_MODEL_WEAPON         3

/* ------------------------------------------------------------------ */
/*  Attach type constants                                              */
/* ------------------------------------------------------------------ */
#define PM_ATTACH_WORLD         0
#define PM_ATTACH_PLAYER        1
#define PM_ATTACH_VEHICLE       2
#define PM_ATTACH_OBJECT        3

/* ------------------------------------------------------------------ */
/*  Internal command prefix — kept for fallback compatibility only    */
/* ------------------------------------------------------------------ */
/* (not used when presmod_http RPC hook is active)                    */
#define PM_CMD_PREFIX           "/pm "
#define PM_CMD_PREFIX_LEN       4

/* ------------------------------------------------------------------ */
/*  Internal enums                                                     */
/* ------------------------------------------------------------------ */
enum E_PM_FILE {
    pmFileName[64],
    pmFileVersion[24],
    pmFileSize
}

enum E_PM_MODEL {
    pmModelKind,
    pmModelCarrier,
    pmModelDff[64],
    pmModelTxd[64],
    pmModelCol[64],
    Float:pmModelDrawDist,
    bool:pmModelOptional,
    bool:pmModelNativeDL
}

enum E_PM_VARIANT {
    pmVariantName[32],
    pmVariantBase,
    pmVariantDff[64],
    pmVariantTxd[64]
}

enum E_PM_WEAPON_SKIN {
    pmWeaponSkinName[32],
    pmWeaponSkinModel,
    pmWeaponSkinDff[64],
    pmWeaponSkinTxd[64]
}

enum E_PM_SOUND {
    pmSoundKind,
    pmSoundId,
    pmSoundLine[160]
}

/* ------------------------------------------------------------------ */
/*  Internal state                                                     */
/* ------------------------------------------------------------------ */
static
    gPM_AssetURL[128],
    gPM_DefaultTimecyc[64],
    gPM_Files[PM_MAX_FILES][E_PM_FILE],
    gPM_FileCount,
    gPM_Models[PM_MAX_MODELS][E_PM_MODEL],
    gPM_ModelCount,
    gPM_Sounds[PM_MAX_SOUNDS][E_PM_SOUND],
    gPM_Variants[PM_MAX_VARIANTS][E_PM_VARIANT],
    gPM_VariantCount,
    gPM_VehicleVariant[MAX_VEHICLES],
    gPM_WeaponSkins[PM_MAX_WEAPON_SKINS][E_PM_WEAPON_SKIN],
    gPM_WeaponSkinCount,
    bool:gPM_PlayerWeaponSkin[MAX_PLAYERS][PM_MAX_WEAPON_SKINS],
    gPM_SoundCount,
    gPM_Ifp[PM_MAX_IFP][64],
    gPM_IfpCount,
    bool:gPM_Active[MAX_PLAYERS],
    gPM_Client[MAX_PLAYERS];

/* ------------------------------------------------------------------ */
/*  User-defined callbacks (forward them so the gamemode can use them) */
/* ------------------------------------------------------------------ */
forward Prestige_OnPlayerReady(playerid, client);
forward Prestige_OnPlayerUIClick(playerid, elementid);
forward Prestige_OnPlayerFileStatus(playerid, const file[], success);

/* ------------------------------------------------------------------ */
/*  Low-level send (via SendClientMessage with #PM: prefix)           */
/* ------------------------------------------------------------------ */
stock Prestige_Send(playerid, const line[])
{
    if (!gPM_Active[playerid]) return 0;
    new len = strlen(line), pos, part[PM_CHUNK + 1], buf[144], n;
    do {
        n = len - pos;
        if (n > PM_CHUNK) n = PM_CHUNK;
        strmid(part, line, pos, pos + n, sizeof part);
        pos += n;
        format(buf, sizeof buf, "#PM:%c%s", (pos >= len) ? '.' : '>', part);
        SendClientMessage(playerid, -1, buf);
    } while (pos < len);
    return 1;
}

stock Prestige_SendAll(const line[])
{
    for (new i = 0; i < MAX_PLAYERS; i++) {
        if (gPM_Active[i]) Prestige_Send(i, line);
    }
}

/* ------------------------------------------------------------------ */
/*  Public API — state queries                                         */
/* ------------------------------------------------------------------ */
stock bool:Prestige_IsActive(playerid)
{
    return (0 <= playerid < MAX_PLAYERS) && gPM_Active[playerid];
}

stock Prestige_GetClient(playerid)
{
    return (0 <= playerid < MAX_PLAYERS) ? gPM_Client[playerid] : PM_CLIENT_NONE;
}

/* ------------------------------------------------------------------ */
/*  Public API — asset setup                                           */
/* ------------------------------------------------------------------ */
stock Prestige_SetAssetURL(const url[])
{
    format(gPM_AssetURL, sizeof gPM_AssetURL, "%s", url);
}

stock Prestige_AddFile(const name[], const version[] = "1", size = 0)
{
    for (new i = 0; i < gPM_FileCount; i++) {
        if (!strcmp(gPM_Files[i][pmFileName], name, true)) {
            format(gPM_Files[i][pmFileVersion], 24, "%s", version);
            gPM_Files[i][pmFileSize] = size;
            return i;
        }
    }
    if (gPM_FileCount >= PM_MAX_FILES) return -1;
    new i = gPM_FileCount++;
    format(gPM_Files[i][pmFileName], 64, "%s", name);
    format(gPM_Files[i][pmFileVersion], 24, "%s", version);
    gPM_Files[i][pmFileSize] = size;
    return i;
}

/* ------------------------------------------------------------------ */
/*  Internal — model entry                                             */
/* ------------------------------------------------------------------ */
static stock PM_AddModelEntry(kind, carrier, const dff[], const txd[], bool:nativeDL, const col[] = "", Float:drawdist = 0.0)
{
    if (gPM_ModelCount >= PM_MAX_MODELS) return -1;
    new i = gPM_ModelCount++;
    gPM_Models[i][pmModelKind]      = kind;
    gPM_Models[i][pmModelCarrier]   = carrier;
    format(gPM_Models[i][pmModelDff], 64, "%s", dff);
    format(gPM_Models[i][pmModelTxd], 64, "%s", txd);
    format(gPM_Models[i][pmModelCol], 64, "%s", col);
    gPM_Models[i][pmModelDrawDist]  = drawdist;
    gPM_Models[i][pmModelOptional]  = false;
    gPM_Models[i][pmModelNativeDL]  = nativeDL;
    Prestige_AddFile(dff);
    Prestige_AddFile(txd);
    if (col[0]) Prestige_AddFile(col);
    return i;
}

static stock PM_ModelLine(index, line[], size = sizeof line)
{
    static const kinds[][] = {"ped", "veh", "obj", "wep"};
    format(line, size, "model|%s|%d|%s|%s|%s|%.1f",
        kinds[gPM_Models[index][pmModelKind]],
        gPM_Models[index][pmModelCarrier],
        gPM_Models[index][pmModelDff],
        gPM_Models[index][pmModelTxd],
        gPM_Models[index][pmModelCol],
        gPM_Models[index][pmModelDrawDist]);
}

/* ------------------------------------------------------------------ */
/*  Public API — model registration                                    */
/* ------------------------------------------------------------------ */
stock Prestige_AddCharModel(baseid, newid, const dff[], const txd[])
{
    AddCharModel(baseid, newid, dff, txd);
    return PM_AddModelEntry(PM_MODEL_PED, baseid, dff, txd, true);
}

stock Prestige_AddSimpleModel(virtualworld, baseid, newid, const dff[], const txd[])
{
    AddSimpleModel(virtualworld, baseid, newid, dff, txd);
    return PM_AddModelEntry(PM_MODEL_OBJECT, baseid, dff, txd, true);
}

stock Prestige_AddCarrierSkin(carrierid, const dff[], const txd[])
{
    return PM_AddModelEntry(PM_MODEL_PED, carrierid, dff, txd, false);
}

stock Prestige_AddCarrierObject(carrierid, const dff[], const txd[], const col[] = "", Float:drawdist = 0.0)
{
    return PM_AddModelEntry(PM_MODEL_OBJECT, carrierid, dff, txd, false, col, drawdist);
}

stock Prestige_AddWeaponModel(weaponmodelid, const dff[], const txd[])
{
    return PM_AddModelEntry(PM_MODEL_WEAPON, weaponmodelid, dff, txd, false);
}

stock Prestige_AddOptionalModel(kind, carrierid, const dff[], const txd[], const col[] = "", Float:drawdist = 0.0)
{
    new i = PM_AddModelEntry(kind, carrierid, dff, txd, false, col, drawdist);
    if (i != -1) gPM_Models[i][pmModelOptional] = true;
    return i;
}

stock Prestige_EnableModel(playerid, index)
{
    if (index < 0 || index >= gPM_ModelCount) return 0;
    new line[256];
    PM_ModelLine(index, line);
    return Prestige_Send(playerid, line);
}

stock Prestige_DisableModel(playerid, index)
{
    if (index < 0 || index >= gPM_ModelCount) return 0;
    new line[32];
    format(line, sizeof line, "unmodel|%d", gPM_Models[index][pmModelCarrier]);
    return Prestige_Send(playerid, line);
}

stock Prestige_AddCustomMapping(carrierid, const name[], const txd[], Float:x, Float:y, Float:z, Float:rz = 0.0, Float:drawdist = 300.0)
{
    new dff[64], col[64];
    format(dff, sizeof dff, "%s.dff", name);
    format(col, sizeof col, "%s.col", name);
    Prestige_AddCarrierObject(carrierid, dff, txd, col, drawdist);
    return CreateObject(carrierid, x, y, z, 0.0, 0.0, rz, drawdist);
}

stock Prestige_AddVehicleModel(carrierid, const dff[], const txd[])
{
    return PM_AddModelEntry(PM_MODEL_VEHICLE, carrierid, dff, txd, false);
}

/* ------------------------------------------------------------------ */
/*  Public API — sounds & engine                                       */
/* ------------------------------------------------------------------ */
static stock PM_AddSoundEntry(kind, id, const line[])
{
    for (new i = 0; i < gPM_SoundCount; i++) {
        if (gPM_Sounds[i][pmSoundKind] == kind && gPM_Sounds[i][pmSoundId] == id) {
            format(gPM_Sounds[i][pmSoundLine], 160, "%s", line);
            Prestige_SendAll(line);
            return i;
        }
    }
    if (gPM_SoundCount >= PM_MAX_SOUNDS) return -1;
    new i = gPM_SoundCount++;
    gPM_Sounds[i][pmSoundKind] = kind;
    gPM_Sounds[i][pmSoundId]   = id;
    format(gPM_Sounds[i][pmSoundLine], 160, "%s", line);
    Prestige_SendAll(line);
    return i;
}

stock Prestige_RegisterWeaponSound(weaponid, const file[], Float:range = 60.0, Float:volume = 1.0)
{
    new line[160];
    if (file[0]) Prestige_AddFile(file);
    format(line, sizeof line, "wsnd|%d|%s|%.1f|%.2f", weaponid, file, range, volume);
    return PM_AddSoundEntry(0, weaponid, line);
}

stock Prestige_RegisterWeaponSwap(weaponid, asweaponid)
{
    new line[64];
    format(line, sizeof line, "wswap|%d|%d", weaponid, asweaponid);
    return PM_AddSoundEntry(1, weaponid, line);
}

stock Prestige_RegisterEngineSound(modelid, const file[], Float:range = 50.0, Float:volume = 1.0, Float:minpitch = 0.6, Float:maxpitch = 1.8, bool:muteoriginal = true)
{
    new line[160];
    if (file[0]) Prestige_AddFile(file);
    format(line, sizeof line, "vsnd|%d|%s|%.1f|%.2f|%.2f|%.2f|%d", modelid, file, range, volume, minpitch, maxpitch, _:muteoriginal);
    return PM_AddSoundEntry(2, modelid, line);
}

stock Prestige_RegisterVehicleSwap(modelid, asmodelid)
{
    new line[64];
    format(line, sizeof line, "vswap|%d|%d", modelid, asmodelid);
    return PM_AddSoundEntry(3, modelid, line);
}

stock Prestige_RegisterVehicleHandling(modelid, asmodelid)
{
    new line[32];
    format(line, sizeof line, "vhand|%d|%d", modelid, asmodelid);
    return PM_AddSoundEntry(5, modelid, line);
}

stock Prestige_RegisterObjectAnim(modelid, const ifp[], const anim[], bool:loop = true)
{
    new line[160];
    Prestige_RegisterIFP(ifp);
    format(line, sizeof line, "objanim|%d|%s|%s|%d", modelid, ifp, anim, _:loop);
    return PM_AddSoundEntry(4, modelid, line);
}

stock Prestige_RegisterIFP(const file[])
{
    for (new i = 0; i < gPM_IfpCount; i++) {
        if (!strcmp(gPM_Ifp[i], file, true)) return i;
    }
    if (gPM_IfpCount >= PM_MAX_IFP) return -1;
    Prestige_AddFile(file);
    new i = gPM_IfpCount++;
    format(gPM_Ifp[i], 64, "%s", file);
    return i;
}

/* ------------------------------------------------------------------ */
/*  Public API — vehicle variants                                      */
/* ------------------------------------------------------------------ */
stock Prestige_AddVehicleVariant(const name[], basemodelid, const dff[], const txd[])
{
    new i = -1;
    for (new v = 0; v < gPM_VariantCount; v++) {
        if (!strcmp(gPM_Variants[v][pmVariantName], name, true)) { i = v; break; }
    }
    if (i == -1) {
        if (gPM_VariantCount >= PM_MAX_VARIANTS) return -1;
        i = gPM_VariantCount++;
    }
    format(gPM_Variants[i][pmVariantName], 32, "%s", name);
    gPM_Variants[i][pmVariantBase] = basemodelid;
    format(gPM_Variants[i][pmVariantDff], 64, "%s", dff);
    format(gPM_Variants[i][pmVariantTxd], 64, "%s", txd);
    Prestige_AddFile(dff);
    Prestige_AddFile(txd);
    new line[192];
    format(line, sizeof line, "vvar|%s|%d|%s|%s", name, basemodelid, dff, txd);
    Prestige_SendAll(line);
    return i;
}

stock Prestige_SetVehicleVariant(vehicleid, const name[])
{
    if (vehicleid < 0 || vehicleid >= MAX_VEHICLES) return 0;
    new index = 0;
    if (name[0]) {
        for (new v = 0; v < gPM_VariantCount; v++) {
            if (!strcmp(gPM_Variants[v][pmVariantName], name, true)) { index = v + 1; break; }
        }
        if (!index) return 0;
    }
    gPM_VehicleVariant[vehicleid] = index;
    new line[64];
    if (index) format(line, sizeof line, "vset|%d|%s", vehicleid, gPM_Variants[index - 1][pmVariantName]);
    else        format(line, sizeof line, "vset|%d|",   vehicleid);
    Prestige_SendAll(line);
    return 1;
}

stock Prestige_ResetVehicleVariant(vehicleid)
{
    return Prestige_SetVehicleVariant(vehicleid, "");
}

stock Prestige_CreateVehicleVariant(const name[], modelid, Float:x, Float:y, Float:z, Float:angle, color1, color2, respawn_delay, addsiren = 0)
{
    new vehicleid = CreateVehicle(modelid, x, y, z, angle, color1, color2, respawn_delay, addsiren);
    if (vehicleid != INVALID_VEHICLE_ID) Prestige_SetVehicleVariant(vehicleid, name);
    return vehicleid;
}

/* ------------------------------------------------------------------ */
/*  Public API — weapon skins                                          */
/* ------------------------------------------------------------------ */
stock Prestige_FindWeaponSkin(const name[])
{
    for (new i = 0; i < gPM_WeaponSkinCount; i++) {
        if (!strcmp(gPM_WeaponSkins[i][pmWeaponSkinName], name, true)) return i;
    }
    return -1;
}

stock Prestige_AddWeaponSkin(const name[], weaponmodelid, const dff[], const txd[])
{
    new i = Prestige_FindWeaponSkin(name);
    if (i == -1) {
        if (gPM_WeaponSkinCount >= PM_MAX_WEAPON_SKINS) return -1;
        i = gPM_WeaponSkinCount++;
    }
    format(gPM_WeaponSkins[i][pmWeaponSkinName], 32, "%s", name);
    gPM_WeaponSkins[i][pmWeaponSkinModel] = weaponmodelid;
    format(gPM_WeaponSkins[i][pmWeaponSkinDff], 64, "%s", dff);
    format(gPM_WeaponSkins[i][pmWeaponSkinTxd], 64, "%s", txd);
    Prestige_AddFile(dff);
    Prestige_AddFile(txd);
    new line[192];
    format(line, sizeof line, "wvar|%s|%d|%s|%s", name, weaponmodelid, dff, txd);
    Prestige_SendAll(line);
    return i;
}

stock Prestige_SetPlayerWeaponSkin(playerid, const name[])
{
    if (playerid < 0 || playerid >= MAX_PLAYERS) return 0;
    new index = Prestige_FindWeaponSkin(name);
    if (index == -1) return 0;
    new model = gPM_WeaponSkins[index][pmWeaponSkinModel];
    for (new i = 0; i < gPM_WeaponSkinCount; i++) {
        if (gPM_WeaponSkins[i][pmWeaponSkinModel] == model) gPM_PlayerWeaponSkin[playerid][i] = false;
    }
    gPM_PlayerWeaponSkin[playerid][index] = true;
    new line[64];
    format(line, sizeof line, "wset|%d|%d|%s", playerid, model, gPM_WeaponSkins[index][pmWeaponSkinName]);
    Prestige_SendAll(line);
    return 1;
}

stock Prestige_ResetPlayerWeaponSkin(playerid, weaponmodelid)
{
    if (playerid < 0 || playerid >= MAX_PLAYERS) return 0;
    for (new i = 0; i < gPM_WeaponSkinCount; i++) {
        if (gPM_WeaponSkins[i][pmWeaponSkinModel] == weaponmodelid) gPM_PlayerWeaponSkin[playerid][i] = false;
    }
    new line[48];
    format(line, sizeof line, "wset|%d|%d|", playerid, weaponmodelid);
    Prestige_SendAll(line);
    return 1;
}

stock bool:Prestige_HasPlayerWeaponSkin(playerid, const name[])
{
    new index = Prestige_FindWeaponSkin(name);
    return index != -1 && gPM_PlayerWeaponSkin[playerid][index];
}

static stock PM_ClearPlayerWeaponSkins(playerid)
{
    new bool:had = false;
    for (new i = 0; i < gPM_WeaponSkinCount; i++) {
        if (gPM_PlayerWeaponSkin[playerid][i]) had = true;
        gPM_PlayerWeaponSkin[playerid][i] = false;
    }
    if (!had) return;
    new line[32];
    format(line, sizeof line, "wset|%d|-1|", playerid);
    Prestige_SendAll(line);
}

/* ------------------------------------------------------------------ */
/*  Public API — timecyc                                               */
/* ------------------------------------------------------------------ */
stock Prestige_SetDefaultTimecyc(const file[])
{
    format(gPM_DefaultTimecyc, sizeof gPM_DefaultTimecyc, "%s", file);
    if (file[0]) Prestige_AddFile(file);
}

stock Prestige_SetTimecyc(playerid, const file[])
{
    new line[96];
    format(line, sizeof line, "tcyc|%s", file);
    return Prestige_Send(playerid, line);
}

/* ------------------------------------------------------------------ */
/*  Public API — 3D sound                                              */
/* ------------------------------------------------------------------ */
stock Prestige_PlaySound(playerid, handle, const file[], Float:x = 0.0, Float:y = 0.0, Float:z = 0.0, Float:range = 0.0, Float:volume = 1.0, bool:loop = false)
{
    new line[192];
    format(line, sizeof line, "sfx|%d|%s|w|-1|%.3f|%.3f|%.3f|%.1f|%.2f|%d", handle, file, x, y, z, range, volume, _:loop);
    return Prestige_Send(playerid, line);
}

stock Prestige_PlaySoundAttached(playerid, handle, const file[], attachtype, targetid, Float:range = 30.0, Float:volume = 1.0, bool:loop = false, Float:ox = 0.0, Float:oy = 0.0, Float:oz = 0.0)
{
    static const types[][] = {"w", "p", "v", "o"};
    new line[192];
    format(line, sizeof line, "sfx|%d|%s|%s|%d|%.3f|%.3f|%.3f|%.1f|%.2f|%d", handle, file, types[attachtype & 3], targetid, ox, oy, oz, range, volume, _:loop);
    return Prestige_Send(playerid, line);
}

stock Prestige_StopSound(playerid, handle)
{
    new line[32];
    format(line, sizeof line, "sfxstop|%d", handle);
    return Prestige_Send(playerid, line);
}

/* ------------------------------------------------------------------ */
/*  Public API — world FX                                              */
/* ------------------------------------------------------------------ */
stock Prestige_CreateEffect(playerid, handle, const name[], Float:x, Float:y, Float:z, duration = 0)
{
    new line[160];
    format(line, sizeof line, "fx|%d|%s|w|-1|%.3f|%.3f|%.3f|%d", handle, name, x, y, z, duration);
    return Prestige_Send(playerid, line);
}

stock Prestige_AttachEffect(playerid, handle, const name[], attachtype, targetid, Float:ox = 0.0, Float:oy = 0.0, Float:oz = 0.0, duration = -1)
{
    static const types[][] = {"w", "p", "v", "o"};
    new line[160];
    format(line, sizeof line, "fx|%d|%s|%s|%d|%.3f|%.3f|%.3f|%d", handle, name, types[attachtype & 3], targetid, ox, oy, oz, duration);
    return Prestige_Send(playerid, line);
}

stock Prestige_StopEffect(playerid, handle)
{
    new line[32];
    format(line, sizeof line, "fxstop|%d", handle);
    return Prestige_Send(playerid, line);
}

/* ------------------------------------------------------------------ */
/*  Public API — post FX & camera                                      */
/* ------------------------------------------------------------------ */
stock Prestige_SetPostFX(playerid, const name[], enable)
{
    new line[64];
    format(line, sizeof line, "postfx|%s|%d", name, enable);
    return Prestige_Send(playerid, line);
}

stock Prestige_ShakeCamera(playerid, Float:force)
{
    new line[32];
    format(line, sizeof line, "shake|%.3f", force);
    return Prestige_Send(playerid, line);
}

/* ------------------------------------------------------------------ */
/*  Public API — animation                                             */
/* ------------------------------------------------------------------ */
stock Prestige_PlayAnim(forplayerid, targetid, const ifp[], const anim[], bool:loop = false, bool:partial = false, Float:delta = 4.0)
{
    new line[160];
    format(line, sizeof line, "anim|%d|%s|%s|%d|%d|%.2f", targetid, ifp, anim, _:loop, _:partial, delta);
    return Prestige_Send(forplayerid, line);
}

stock Prestige_PlayAnimForAll(targetid, const ifp[], const anim[], bool:loop = false, bool:partial = false, Float:delta = 4.0)
{
    new line[160];
    format(line, sizeof line, "anim|%d|%s|%s|%d|%d|%.2f", targetid, ifp, anim, _:loop, _:partial, delta);
    Prestige_SendAll(line);
}

stock Prestige_StopAnimForAll(targetid)
{
    new line[32];
    format(line, sizeof line, "animstop|%d", targetid);
    Prestige_SendAll(line);
}

/* ------------------------------------------------------------------ */
/*  Public API — native UI                                             */
/* ------------------------------------------------------------------ */
stock Prestige_UICreate(playerid, id, parent, const type[], const props[] = "")
{
    new line[PM_LINE];
    if (props[0]) format(line, sizeof line, "ui+|%d|%d|%s|%s", id, parent, type, props);
    else          format(line, sizeof line, "ui+|%d|%d|%s",     id, parent, type);
    return Prestige_Send(playerid, line);
}

stock Prestige_UISet(playerid, id, const props[])
{
    new line[PM_LINE];
    format(line, sizeof line, "ui=|%d|%s", id, props);
    return Prestige_Send(playerid, line);
}

stock Prestige_UIDestroy(playerid, id)
{
    new line[32];
    format(line, sizeof line, "ui-|%d", id);
    return Prestige_Send(playerid, line);
}

stock Prestige_UIFade(playerid, id, Float:alpha, ms)
{
    new line[48];
    format(line, sizeof line, "uifade|%d|%.2f|%d", id, alpha, ms);
    return Prestige_Send(playerid, line);
}

stock Prestige_UIClear(playerid)
{
    return Prestige_Send(playerid, "uiclear");
}

stock Prestige_UICursor(playerid, bool:toggle)
{
    return Prestige_Send(playerid, toggle ? "uicursor|1" : "uicursor|0");
}

/* ------------------------------------------------------------------ */
/*  Internal — sync all registered data to a newly ready player       */
/* ------------------------------------------------------------------ */
static stock PM_SyncPlayer(playerid)
{
    new line[256];
    for (new i = 0; i < gPM_FileCount; i++) {
        format(line, sizeof line, "file|%s|%s|%d", gPM_Files[i][pmFileName], gPM_Files[i][pmFileVersion], gPM_Files[i][pmFileSize]);
        Prestige_Send(playerid, line);
    }
    for (new i = 0; i < gPM_ModelCount; i++) {
        if (gPM_Models[i][pmModelOptional]) continue;
        if (gPM_Models[i][pmModelNativeDL] && gPM_Client[playerid] == PM_CLIENT_03DL) continue;
        PM_ModelLine(i, line);
        Prestige_Send(playerid, line);
    }
    for (new i = 0; i < gPM_IfpCount; i++) {
        format(line, sizeof line, "ifp|%s", gPM_Ifp[i]);
        Prestige_Send(playerid, line);
    }
    for (new i = 0; i < gPM_SoundCount; i++) {
        Prestige_Send(playerid, gPM_Sounds[i][pmSoundLine]);
    }
    for (new i = 0; i < gPM_VariantCount; i++) {
        format(line, sizeof line, "vvar|%s|%d|%s|%s", gPM_Variants[i][pmVariantName], gPM_Variants[i][pmVariantBase], gPM_Variants[i][pmVariantDff], gPM_Variants[i][pmVariantTxd]);
        Prestige_Send(playerid, line);
    }
    for (new v = 0; v < MAX_VEHICLES; v++) {
        if (!gPM_VehicleVariant[v]) continue;
        format(line, sizeof line, "vset|%d|%s", v, gPM_Variants[gPM_VehicleVariant[v] - 1][pmVariantName]);
        Prestige_Send(playerid, line);
    }
    for (new i = 0; i < gPM_WeaponSkinCount; i++) {
        format(line, sizeof line, "wvar|%s|%d|%s|%s", gPM_WeaponSkins[i][pmWeaponSkinName], gPM_WeaponSkins[i][pmWeaponSkinModel], gPM_WeaponSkins[i][pmWeaponSkinDff], gPM_WeaponSkins[i][pmWeaponSkinTxd]);
        Prestige_Send(playerid, line);
    }
    for (new p = 0; p < MAX_PLAYERS; p++) {
        for (new i = 0; i < gPM_WeaponSkinCount; i++) {
            if (!gPM_PlayerWeaponSkin[p][i]) continue;
            format(line, sizeof line, "wset|%d|%d|%s", p, gPM_WeaponSkins[i][pmWeaponSkinModel], gPM_WeaponSkins[i][pmWeaponSkinName]);
            Prestige_Send(playerid, line);
        }
    }
    if (gPM_DefaultTimecyc[0]) Prestige_SetTimecyc(playerid, gPM_DefaultTimecyc);
}

/* ------------------------------------------------------------------ */
/*  Internal — parse a field from a pipe-delimited string             */
/* ------------------------------------------------------------------ */
static stock PM_NextField(const src[], &pos, dest[], size = sizeof dest)
{
    new i = 0;
    while (src[pos] != '\0' && src[pos] != '|') {
        if (i < size - 1) dest[i++] = src[pos];
        pos++;
    }
    dest[i] = '\0';
    if (src[pos] == '|') pos++;
    return i;
}

/* ------------------------------------------------------------------ */
/*  Internal — handle a message from the client plugin                */
/* ------------------------------------------------------------------ */
static stock PM_HandleClient(playerid, const text[])
{
    new pos = 0, cmd[16], field[64];
    PM_NextField(text, pos, cmd);

    if (!strcmp(cmd, "hello")) {
        PM_NextField(text, pos, field); // skip protocol version
        PM_NextField(text, pos, field); // client type
        if      (!strcmp(field, "037R1"))   gPM_Client[playerid] = PM_CLIENT_037R1;
        else if (!strcmp(field, "03DL"))    gPM_Client[playerid] = PM_CLIENT_03DL;
        else if (!strcmp(field, "android")) gPM_Client[playerid] = PM_CLIENT_ANDROID;
        else return 0;

        if (gPM_Active[playerid]) return 1;
        gPM_Active[playerid] = true;

        printf("[prestige] handshake player %d client %d", playerid, gPM_Client[playerid]);

        new line[192];
        format(line, sizeof line, "ack|%d|%s", PM_PROTOCOL, gPM_AssetURL);
        Prestige_Send(playerid, line);
        PM_SyncPlayer(playerid);

        if (funcidx("Prestige_OnPlayerReady") != -1)
            CallLocalFunction("Prestige_OnPlayerReady", "ii", playerid, gPM_Client[playerid]);
        return 1;
    }

    if (!gPM_Active[playerid]) return 0;

    if (!strcmp(cmd, "ui")) {
        PM_NextField(text, pos, field);
        if (!strcmp(field, "click")) {
            PM_NextField(text, pos, field);
            if (funcidx("Prestige_OnPlayerUIClick") != -1)
                CallLocalFunction("Prestige_OnPlayerUIClick", "ii", playerid, strval(field));
        }
        return 1;
    }

    if (!strcmp(cmd, "file")) {
        new name[64];
        PM_NextField(text, pos, name);
        PM_NextField(text, pos, field);
        if (name[0] && funcidx("Prestige_OnPlayerFileStatus") != -1)
            CallLocalFunction("Prestige_OnPlayerFileStatus", "isi", playerid, name, strval(field));
        return 1;
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Prestige_OnRPC — called by presmod_http plugin (main thread)     */
/*  payload = text after "/pm ", e.g. "hello|1|037R1"               */
/* ------------------------------------------------------------------ */
forward Prestige_OnRPC(playerid, const payload[]);
public  Prestige_OnRPC(playerid, const payload[])
{
    PM_HandleClient(playerid, payload);
    return 1;
}

/* ------------------------------------------------------------------ */
/*  OnPlayerCommandText fallback                                       */
/*  Handles "/pm <data>" if presmod_http RPC hook is not active       */
/*  (e.g. when running without the plugin for testing).               */
/* ------------------------------------------------------------------ */
public OnPlayerCommandText(playerid, cmdtext[])
{
    if (!strncmp(cmdtext, PM_CMD_PREFIX, PM_CMD_PREFIX_LEN, true)) {
        PM_HandleClient(playerid, cmdtext[PM_CMD_PREFIX_LEN]);
        return 1;
    }
    #if defined PM_OnPlayerCommandText
        return PM_OnPlayerCommandText(playerid, cmdtext);
    #else
        return 0;
    #endif
}

#if defined _ALS_OnPlayerCommandText
    #undef OnPlayerCommandText
#else
    #define _ALS_OnPlayerCommandText
#endif
#define OnPlayerCommandText PM_OnPlayerCommandText
#if defined PM_OnPlayerCommandText
    forward PM_OnPlayerCommandText(playerid, cmdtext[]);
#endif

/* ------------------------------------------------------------------ */
/*  OnPlayerConnect / OnPlayerDisconnect hooks                        */
/* ------------------------------------------------------------------ */
public OnPlayerConnect(playerid)
{
    gPM_Active[playerid] = false;
    gPM_Client[playerid] = PM_CLIENT_NONE;
    #if defined PM_OnPlayerConnect
        return PM_OnPlayerConnect(playerid);
    #else
        return 1;
    #endif
}

#if defined _ALS_OnPlayerConnect
    #undef OnPlayerConnect
#else
    #define _ALS_OnPlayerConnect
#endif
#define OnPlayerConnect PM_OnPlayerConnect
#if defined PM_OnPlayerConnect
    forward PM_OnPlayerConnect(playerid);
#endif

public OnPlayerDisconnect(playerid, reason)
{
    PM_ClearPlayerWeaponSkins(playerid);
    gPM_Active[playerid] = false;
    gPM_Client[playerid] = PM_CLIENT_NONE;
    #if defined PM_OnPlayerDisconnect
        return PM_OnPlayerDisconnect(playerid, reason);
    #else
        return 1;
    #endif
}

#if defined _ALS_OnPlayerDisconnect
    #undef OnPlayerDisconnect
#else
    #define _ALS_OnPlayerDisconnect
#endif
#define OnPlayerDisconnect PM_OnPlayerDisconnect
#if defined PM_OnPlayerDisconnect
    forward PM_OnPlayerDisconnect(playerid, reason);
#endif
