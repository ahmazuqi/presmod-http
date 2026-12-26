#define FILTERSCRIPT

#include <a_samp>
#include <nex-ac>
#include <prestige>

/*
 * prestige_demo.pwn — demo filterscript for Prestige client mod
 * Credits: Ar Sheeran Dev
 *
 * Commands: /pminfo, /pmmenu, /pmcredit
 */

#define X11_LIGHTBLUE               0xADD8E6AA
#define WHITE                       "{FFFFFF}"
#define SendCustomMessage(%0,%1,%2) SendClientMessage(%0, X11_LIGHTBLUE, %1": "WHITE""%2)

/* ------------------------------------------------------------------ */
/*  Asset / model defines                                              */
/* ------------------------------------------------------------------ */
#define PM_SKIN_SEB                 287
#define PM_SKIN_MARIE               289
#define PM_M4_MODEL                 356
#define PM_WSKIN_M4_TWD             "m4a1_twd"
#define PM_INFERNUS                 411
#define PM_BANSHEE                  429
#define PM_VARIANT_HURACAN          "infernus_huracan"
#define PM_VARIANT_F40              "infernus_f40"

#define PM_MAP_CARRIER              19484
#define PM_MAP_TXD                  "basecamp_chiliad.txd"
#define PM_MAP_X                    -2386.0
#define PM_MAP_Y                    -2200.0
#define PM_MAP_Z                    32.29

/* ------------------------------------------------------------------ */
/*  UI element IDs                                                     */
/* ------------------------------------------------------------------ */
#define PM_ROWS                     10
#define PM_UI_ROOT                  1
#define PM_UI_CLOSE                 2
#define PM_UI_PAGE                  7
#define PM_UI_PREV                  20
#define PM_UI_NEXT                  21
#define PM_UI_BACK                  22
#define PM_UI_ACCENT                40
#define PM_UI_STATUS                60
#define PM_UI_ROW                   100

#define PM_SND_CHIME                10
#define PM_FX_FIRST                 1
#define PM_FX_SLOTS                 8
#define PM_FX_BASE                  1000
#define PM_SND_BASE                 20000

/* ------------------------------------------------------------------ */
/*  Demo menu items                                                    */
/* ------------------------------------------------------------------ */
enum {
    PM_ITEM_INFERNUS,
    PM_ITEM_HURACAN,
    PM_ITEM_F40,
    PM_ITEM_BANSHEE,
    PM_ITEM_MAP_OBJECTS,
    PM_ITEM_MAP_BASECAMP,
    PM_ITEM_MAP_RANGER,
    PM_ITEM_MAP_TRAILHEAD,
    PM_ITEM_SKIN_SEB,
    PM_ITEM_SKIN_MARIE,
    PM_ITEM_WEP_M4,
    PM_ITEM_WEP_SWAP,
    PM_ITEM_WEP_GUNSHOT,
    PM_ITEM_FX_FIRE,
    PM_ITEM_FX_FOUNTAIN,
    PM_ITEM_FX_HYDRANT,
    PM_ITEM_FX_SMOKE,
    PM_ITEM_FX_TEARGAS,
    PM_ITEM_FX_EXPLOSION,
    PM_ITEM_PFX_GRAIN,
    PM_ITEM_PFX_NIGHT,
    PM_ITEM_PFX_CCTV,
    PM_ITEM_PFX_HAZE,
    PM_ITEM_PFX_SPEED,
    PM_ITEM_PFX_RAIN,
    PM_ITEM_SHAKE_LIGHT,
    PM_ITEM_SHAKE_HEAVY,
    PM_ITEM_TCYC_CRIMSON,
    PM_ITEM_SND_LOCAL,
    PM_ITEM_SND_3D,
    PM_ITEM_SND_ATTACHED,
    PM_ITEM_ABOUT,
    PM_ITEM_COUNT
}

static const gPM_ItemText[PM_ITEM_COUNT][] = {
    "Spawn: Infernus (stock)",
    "Spawn: Infernus Mod - Lamborghini Huracan",
    "Spawn: Infernus Mod - Ferrari F40",
    "Spawn: Banshee with custom engine sound",
    "Map: Basecamp Mount Chiliad (custom DFF/TXD/COL)",
    "Map: Teleport to Basecamp entrance",
    "Map: Teleport to Basecamp ranger station",
    "Map: Teleport to Basecamp trailhead",
    "Skin: SEB custom skin",
    "Skin: Mari Rose (Dead or Alive)",
    "Weapon: M4A1 The Walking Dead skin",
    "Weapon: Deagle sounds like M4",
    "Weapon: Custom AK-47 gunshot sound",
    "FX: Large fire",
    "FX: Water fountain",
    "FX: Water hydrant spray",
    "FX: Factory smoke",
    "FX: Tear gas cloud",
    "FX: Explosion (one shot, visual only)",
    "PostFX: Film grain",
    "PostFX: Night vision",
    "PostFX: CCTV camera",
    "PostFX: Heat haze",
    "PostFX: Speed blur",
    "PostFX: Rain overlay",
    "Camera: Light shake",
    "Camera: Heavy shake",
    "Timecyc: Crimson sky preset",
    "Sound: Local SFX (UI chime)",
    "Sound: 3D Sound - alarm at your position",
    "Sound: 3D Sound - radio attached to you",
    "UI: About Prestige"
};

static const gPM_ItemColor[PM_ITEM_COUNT][] = {
    "FF4D4DFF", "FF4D4DFF", "FF4D4DFF", "FF4D4DFF",
    "FFB020FF", "FFB020FF", "FFB020FF", "FFB020FF",
    "C77DFFFF", "C77DFFFF",
    "FF8FC8FF", "FF8FC8FF", "FF8FC8FF",
    "FF7A1AFF", "FF7A1AFF", "FF7A1AFF", "FF7A1AFF", "FF7A1AFF", "FF7A1AFF",
    "4DB8FFFF", "4DB8FFFF", "4DB8FFFF", "4DB8FFFF", "4DB8FFFF", "4DB8FFFF",
    "9AE66EFF", "9AE66EFF",
    "FF5FA2FF",
    "3DDBB0FF", "3DDBB0FF", "3DDBB0FF",
    "FFFFFFFF"
};

enum {
    PM_LABEL_ACTION,
    PM_LABEL_SPAWN,
    PM_LABEL_SHOW,
    PM_LABEL_APPLY,
    PM_LABEL_START,
    PM_LABEL_SWITCH
}

static const gPM_ItemLabel[PM_ITEM_COUNT] = {
    PM_LABEL_SPAWN, PM_LABEL_SPAWN, PM_LABEL_SPAWN, PM_LABEL_SPAWN,
    PM_LABEL_SHOW, PM_LABEL_ACTION, PM_LABEL_ACTION, PM_LABEL_ACTION,
    PM_LABEL_APPLY, PM_LABEL_APPLY,
    PM_LABEL_APPLY, PM_LABEL_SWITCH, PM_LABEL_SWITCH,
    PM_LABEL_START, PM_LABEL_START, PM_LABEL_START, PM_LABEL_START, PM_LABEL_START, PM_LABEL_ACTION,
    PM_LABEL_SWITCH, PM_LABEL_SWITCH, PM_LABEL_SWITCH, PM_LABEL_SWITCH, PM_LABEL_SWITCH, PM_LABEL_SWITCH,
    PM_LABEL_ACTION, PM_LABEL_ACTION,
    PM_LABEL_SWITCH,
    PM_LABEL_ACTION, PM_LABEL_START, PM_LABEL_START,
    PM_LABEL_ACTION
};

static const gPM_LabelOff[][] = {"RUN", "SPAWN", "SHOW", "APPLY", "START", "OFF"};
static const gPM_LabelOn[][]  = {"RUN", "DESPAWN", "HIDE", "REMOVE", "STOP", "ON"};

static const gPM_PostFx[][]   = {"grain", "nightvision", "cctv", "heathaze", "speedfx", "rain"};
static const gPM_Effects[][]  = {"fire_large", "water_fountain", "water_hydrant", "WS_factorysmoke", "teargas"};

static const gPM_MapModels[][] = {
    "bc_ranger", "bc_flagpole", "bc_restroom", "bc_shelter", "bc_entrance",
    "bc_trailhead", "bc_parking", "bc_campsites", "bc_utilities"
};

static const Float:gPM_MapOffsets[][4] = {
    {-14.840,  6.312, -0.900, 300.0},
    {-21.450, -7.500, -0.300, 250.0},
    {  4.100, 15.000, -0.750, 250.0},
    {  3.540, -4.000, -0.650, 250.0},
    { -3.045,-25.264, -0.600, 300.0},
    { 32.840, 17.146, -0.380, 250.0},
    {-10.500,  0.500, -0.400, 200.0},
    {-21.660, 14.619, -0.406, 200.0},
    { -0.948, -4.087, -1.000, 250.0}
};

/* ------------------------------------------------------------------ */
/*  Per-player state                                                   */
/* ------------------------------------------------------------------ */
new gPM_Car[MAX_PLAYERS][4];
new gPM_Page[MAX_PLAYERS];
new gPM_PrevSkin[MAX_PLAYERS];
new gPM_Skin[MAX_PLAYERS];
new gPM_MapObject[MAX_PLAYERS][sizeof gPM_MapModels];
new bool:gPM_MapShown = true;
new bool:gPM_FxOn[MAX_PLAYERS][sizeof gPM_Effects];
new bool:gPM_PostFxOn[MAX_PLAYERS][sizeof gPM_PostFx];
new bool:gPM_Crimson[MAX_PLAYERS];
new Float:gPM_FxPos[MAX_PLAYERS][sizeof gPM_Effects][3];
new bool:gPM_Alarm[MAX_PLAYERS];
new Float:gPM_AlarmPos[MAX_PLAYERS][3];
new bool:gPM_Radio[MAX_PLAYERS];
new gPM_RadioType[MAX_PLAYERS];
new gPM_RadioTarget[MAX_PLAYERS];
new bool:gPM_WeaponSwap;
new bool:gPM_Gunshot;

/* ------------------------------------------------------------------ */
/*  Helpers                                                            */
/* ------------------------------------------------------------------ */
PM_FxHandle(ownerid, index)      { return PM_FX_BASE  + ownerid * PM_FX_SLOTS + index; }
PM_AlarmHandle(ownerid)          { return PM_SND_BASE  + ownerid * 2; }
PM_RadioHandle(ownerid)          { return PM_SND_BASE  + ownerid * 2 + 1; }

PM_SendWorldFx(targetid, ownerid, index)
{
    Prestige_CreateEffect(targetid, PM_FxHandle(ownerid, index), gPM_Effects[index],
        gPM_FxPos[ownerid][index][0], gPM_FxPos[ownerid][index][1], gPM_FxPos[ownerid][index][2], -1);
}

PM_SendAlarm(targetid, ownerid)
{
    Prestige_PlaySound(targetid, PM_AlarmHandle(ownerid), "sx_alarm.wav",
        gPM_AlarmPos[ownerid][0], gPM_AlarmPos[ownerid][1], gPM_AlarmPos[ownerid][2], 45.0, 1.0, true);
}

PM_SendRadio(targetid, ownerid)
{
    Prestige_PlaySoundAttached(targetid, PM_RadioHandle(ownerid), "sx_radio.wav",
        gPM_RadioType[ownerid], gPM_RadioTarget[ownerid], 30.0, 1.0, true);
}

PM_SyncWorldFrom(targetid, ownerid)
{
    for (new i = 0; i < sizeof gPM_Effects; i++) {
        if (gPM_FxOn[ownerid][i]) PM_SendWorldFx(targetid, ownerid, i);
    }
    if (gPM_Alarm[ownerid]) PM_SendAlarm(targetid, ownerid);
    if (gPM_Radio[ownerid]) PM_SendRadio(targetid, ownerid);
}

PM_StopWorldOf(ownerid)
{
    for (new t = 0; t < MAX_PLAYERS; t++) {
        if (!Prestige_IsActive(t)) continue;
        for (new i = 0; i < sizeof gPM_Effects; i++) {
            if (gPM_FxOn[ownerid][i]) Prestige_StopEffect(t, PM_FxHandle(ownerid, i));
        }
        if (gPM_Alarm[ownerid]) Prestige_StopSound(t, PM_AlarmHandle(ownerid));
        if (gPM_Radio[ownerid]) Prestige_StopSound(t, PM_RadioHandle(ownerid));
    }
    for (new i = 0; i < sizeof gPM_Effects; i++) gPM_FxOn[ownerid][i] = false;
    gPM_Alarm[ownerid] = false;
    gPM_Radio[ownerid] = false;
}

PM_DestroyCar(playerid, slot)
{
    if (gPM_Car[playerid][slot] == INVALID_VEHICLE_ID) return;
    Prestige_ResetVehicleVariant(gPM_Car[playerid][slot]);
    DestroyVehicle(gPM_Car[playerid][slot]);
    gPM_Car[playerid][slot] = INVALID_VEHICLE_ID;
}

PM_SpawnCar(playerid, slot, modelid, const variant[] = "")
{
    PM_DestroyCar(playerid, slot);
    new Float:x, Float:y, Float:z, Float:a;
    if (IsPlayerInAnyVehicle(playerid)) {
        new cur = GetPlayerVehicleID(playerid);
        GetVehiclePos(cur, x, y, z);
        GetVehicleZAngle(cur, a);
    } else {
        GetPlayerPos(playerid, x, y, z);
        GetPlayerFacingAngle(playerid, a);
    }
    x += 4.0 * floatcos(a, degrees);
    y += 4.0 * floatsin(a, degrees);
    new vid = CreateVehicle(modelid, x, y, z + 0.5, a, 3, 1, -1);
    gPM_Car[playerid][slot] = vid;
    if (variant[0]) Prestige_SetVehicleVariant(vid, variant);
    LinkVehicleToInterior(vid, GetPlayerInterior(playerid));
    SetVehicleVirtualWorld(vid, GetPlayerVirtualWorld(playerid));
    PutPlayerInVehicle(playerid, vid, 0);
}

PM_Teleport(playerid, Float:x, Float:y, Float:z, Float:a)
{
    SetPlayerInterior(playerid, 0);
    if (IsPlayerInAnyVehicle(playerid) && GetPlayerState(playerid) == PLAYER_STATE_DRIVER) {
        new vid = GetPlayerVehicleID(playerid);
        SetVehiclePos(vid, x, y, z + 0.5);
        SetVehicleZAngle(vid, a);
        LinkVehicleToInterior(vid, 0);
    } else {
        SetPlayerPos(playerid, x, y, z);
        SetPlayerFacingAngle(playerid, a);
    }
    SetCameraBehindPlayer(playerid);
}

PM_FrontPosition(playerid, Float:distance, &Float:x, &Float:y, &Float:z)
{
    new Float:a;
    GetPlayerPos(playerid, x, y, z);
    GetPlayerFacingAngle(playerid, a);
    x += distance * floatsin(-a, degrees);
    y += distance * floatcos(-a, degrees);
}

bool:PM_ItemActive(playerid, item)
{
    switch (item) {
        case PM_ITEM_INFERNUS .. PM_ITEM_BANSHEE:
            return gPM_Car[playerid][item - PM_ITEM_INFERNUS] != INVALID_VEHICLE_ID;
        case PM_ITEM_MAP_OBJECTS:    return gPM_MapShown;
        case PM_ITEM_SKIN_SEB:       return gPM_Skin[playerid] == PM_SKIN_SEB;
        case PM_ITEM_SKIN_MARIE:     return gPM_Skin[playerid] == PM_SKIN_MARIE;
        case PM_ITEM_WEP_M4:         return Prestige_HasPlayerWeaponSkin(playerid, PM_WSKIN_M4_TWD);
        case PM_ITEM_WEP_SWAP:       return gPM_WeaponSwap;
        case PM_ITEM_WEP_GUNSHOT:    return gPM_Gunshot;
        case PM_ITEM_FX_FIRE .. PM_ITEM_FX_TEARGAS:
            return gPM_FxOn[playerid][item - PM_ITEM_FX_FIRE];
        case PM_ITEM_PFX_GRAIN .. PM_ITEM_PFX_RAIN:
            return gPM_PostFxOn[playerid][item - PM_ITEM_PFX_GRAIN];
        case PM_ITEM_TCYC_CRIMSON:   return gPM_Crimson[playerid];
        case PM_ITEM_SND_3D:         return gPM_Alarm[playerid];
        case PM_ITEM_SND_ATTACHED:   return gPM_Radio[playerid];
    }
    return false;
}

PM_PageCount() { return (PM_ITEM_COUNT + PM_ROWS - 1) / PM_ROWS; }

PM_RefreshMenu(playerid)
{
    new props[160], first = gPM_Page[playerid] * PM_ROWS;
    for (new row = 0; row < PM_ROWS; row++) {
        new item = first + row;
        if (item >= PM_ITEM_COUNT) {
            Prestige_UISet(playerid, PM_UI_ROW    + row, "visible|0");
            Prestige_UISet(playerid, PM_UI_ACCENT + row, "visible|0");
            Prestige_UISet(playerid, PM_UI_STATUS + row, "visible|0");
            continue;
        }
        format(props, sizeof props, "visible|1|text|    %s", gPM_ItemText[item]);
        Prestige_UISet(playerid, PM_UI_ROW + row, props);

        format(props, sizeof props, "visible|1|color|%s", gPM_ItemColor[item]);
        Prestige_UISet(playerid, PM_UI_ACCENT + row, props);

        new label = gPM_ItemLabel[item];
        if (label != PM_LABEL_ACTION && PM_ItemActive(playerid, item))
            format(props, sizeof props, "visible|1|text|%s|color|FF6B6BFF", gPM_LabelOn[label]);
        else if (label == PM_LABEL_ACTION)
            format(props, sizeof props, "visible|1|text|%s|color|8A8F98FF", gPM_LabelOff[label]);
        else
            format(props, sizeof props, "visible|1|text|%s|color|E6E6E6FF", gPM_LabelOff[label]);
        Prestige_UISet(playerid, PM_UI_STATUS + row, props);
    }
    format(props, sizeof props, "text|Page %d / %d", gPM_Page[playerid] + 1, PM_PageCount());
    Prestige_UISet(playerid, PM_UI_PAGE, props);
}

PM_ShowMenu(playerid)
{
    new props[200];
    Prestige_UIClear(playerid);
    Prestige_UICreate(playerid, PM_UI_ROOT, -1, "panel",  "ax|0.5|ay|0.5|px|0.5|py|0.5|w|780|h|660|color|12090AF2|alpha|0");
    Prestige_UICreate(playerid, 3, PM_UI_ROOT, "panel",   "ax|0|ay|0|w|780|h|72|color|B3121AFF");
    Prestige_UICreate(playerid, 8, PM_UI_ROOT, "panel",   "ax|0|ay|0|y|72|w|780|h|3|color|FF3B3BFF");
    Prestige_UICreate(playerid, 4, PM_UI_ROOT, "text",    "ax|0|ay|0|x|28|y|14|w|420|h|46|font|3|size|40|text|PRESTIGE MENU|shadow|0|color|FFFFFFFF");
    Prestige_UICreate(playerid, 5, PM_UI_ROOT, "text",    "ax|1|ay|0|px|1|x|-28|y|26|w|260|h|26|font|2|size|19|align|r|text|by Ar Sheeran Dev|shadow|0|color|FFD0D0FF");
    Prestige_UICreate(playerid, 6, PM_UI_ROOT, "text",    "ax|0|ay|0|x|28|y|88|w|724|h|24|font|1|size|18|shadow|0|color|E8B4B4FF|text|Pick a feature to test it live. Players without the plugin keep stock SA-MP.");
    for (new row = 0; row < PM_ROWS; row++) {
        new y = 124 + row * 44;
        format(props, sizeof props, "ax|0|ay|0|x|28|y|%d|w|6|h|38|color|FFFFFFFF", y);
        Prestige_UICreate(playerid, PM_UI_ACCENT + row, PM_UI_ROOT, "panel", props);
        format(props, sizeof props, "ax|0|ay|0|x|38|y|%d|w|714|h|38|color|2A1214FF|hover|8E1A20FF|font|1|size|19|fill|FFFFFFFF|text| ", y);
        Prestige_UICreate(playerid, PM_UI_ROW    + row, PM_UI_ROOT, "button", props);
        format(props, sizeof props, "ax|0|ay|0|x|612|y|%d|w|124|h|24|font|2|size|17|align|r|shadow|0|color|8A8F98FF|text| ", y + 9);
        Prestige_UICreate(playerid, PM_UI_STATUS + row, PM_UI_ROOT, "text", props);
    }
    Prestige_UICreate(playerid, PM_UI_PREV, PM_UI_ROOT, "button", "ax|0|ay|1|py|1|x|28|y|-24|w|140|h|42|color|3A1A1CFF|hover|8E1A20FF|font|2|size|18|align|c|text|< PREV");
    Prestige_UICreate(playerid, PM_UI_PAGE, PM_UI_ROOT, "text",   "ax|0|ay|1|py|1|x|340|y|-33|w|232|h|24|font|2|size|18|align|c|shadow|0|color|FFD0D0FF|text| ");
    Prestige_UICreate(playerid, PM_UI_NEXT, PM_UI_ROOT, "button", "ax|0|ay|1|py|1|x|180|y|-24|w|140|h|42|color|3A1A1CFF|hover|8E1A20FF|font|2|size|18|align|c|text|NEXT >");
    Prestige_UICreate(playerid, PM_UI_CLOSE,PM_UI_ROOT, "button", "ax|1|ay|1|px|1|py|1|x|-28|y|-24|w|160|h|42|color|C0141CFF|hover|E0242CFF|font|2|size|18|align|c|text|CLOSE");
    PM_RefreshMenu(playerid);
    Prestige_UIFade(playerid, PM_UI_ROOT, 1.0, 200);
    Prestige_UICursor(playerid, true);
}

PM_ShowAbout(playerid)
{
    Prestige_UIClear(playerid);
    Prestige_UICreate(playerid, PM_UI_ROOT, -1, "panel", "ax|0.5|ay|0.5|px|0.5|py|0.5|w|640|h|440|color|12090AF2|alpha|0");
    Prestige_UICreate(playerid, 3, PM_UI_ROOT, "panel", "ax|0|ay|0|w|640|h|6|color|C0141CFF");
    Prestige_UICreate(playerid, 4, PM_UI_ROOT, "text",  "ax|0|ay|0|x|32|y|28|w|400|h|50|font|3|size|44|text|PRESTIGE|shadow|0|color|FFFFFFFF");
    Prestige_UICreate(playerid, 5, PM_UI_ROOT, "text",  "ax|1|ay|0|px|1|x|-32|y|40|w|260|h|30|font|2|size|20|align|r|text|by Ar Sheeran Dev|shadow|0|color|FF4D4DFF");
    Prestige_UICreate(playerid, 6, PM_UI_ROOT, "text",  "ax|0|ay|0|x|32|y|84|w|576|h|26|font|1|size|20|text|Client plugin for SA-MP 0.3.7-R1 and 0.3.DL|shadow|0|color|E8B4B4FF");
    Prestige_UICreate(playerid, 9, PM_UI_ROOT, "panel", "ax|0|ay|0|x|32|y|122|w|576|h|2|color|FFFFFF22");
    Prestige_UICreate(playerid, 10,PM_UI_ROOT, "text",  "ax|0|ay|0|x|32|y|140|w|576|h|190|font|1|size|21|shadow|0|color|F2E6E6FF|text|- Custom skins, vehicles, mods and mappings streamed from the server~n~- One base vehicle can carry many mods at once~n~- Server timecyc presets and GTA SA post effects~n~- Synced 3D sounds, custom weapon and engine audio~n~- Native responsive UI, no CEF and no launcher required");
    Prestige_UICreate(playerid, 11,PM_UI_ROOT, "panel", "ax|0|ay|1|py|1|x|32|y|-32|w|200|h|40|color|1E8E3EFF");
    if (Prestige_GetClient(playerid) == PM_CLIENT_03DL)
        Prestige_UICreate(playerid, 12, 11, "text", "ax|0|ay|0|y|9|w|200|h|24|font|2|size|18|align|c|shadow|0|color|FFFFFFFF|text|ACTIVE - 0.3.DL");
    else
        Prestige_UICreate(playerid, 12, 11, "text", "ax|0|ay|0|y|9|w|200|h|24|font|2|size|18|align|c|shadow|0|color|FFFFFFFF|text|ACTIVE - 0.3.7-R1");
    Prestige_UICreate(playerid, PM_UI_BACK, PM_UI_ROOT, "button", "ax|1|ay|1|px|1|py|1|x|-32|y|-32|w|160|h|40|color|C0141CFF|hover|E0242CFF|font|2|size|18|text|BACK|align|c");
    Prestige_UIFade(playerid, PM_UI_ROOT, 1.0, 200);
    Prestige_UICursor(playerid, true);
}

PM_ShowCredits(playerid)
{
    Prestige_UIClear(playerid);
    Prestige_UICreate(playerid, PM_UI_ROOT, -1, "panel", "ax|0.5|ay|0.5|px|0.5|py|0.5|w|640|h|400|color|12090AF2|alpha|0");
    Prestige_UICreate(playerid, 3, PM_UI_ROOT, "panel", "ax|0|ay|0|w|640|h|64|color|B3121AFF");
    Prestige_UICreate(playerid, 4, PM_UI_ROOT, "text",  "ax|0|ay|0|x|28|y|12|w|400|h|42|font|3|size|36|text|CREDITS|shadow|0|color|FFFFFFFF");
    Prestige_UICreate(playerid, 5, PM_UI_ROOT, "text",  "ax|0|ay|0|x|28|y|86|w|544|h|30|font|2|size|22|shadow|0|color|FF4D4DFF|text|Prestige client plugin");
    Prestige_UICreate(playerid, 6, PM_UI_ROOT, "text",  "ax|0|ay|0|x|28|y|120|w|584|h|190|font|1|size|20|shadow|0|color|F2E6E6FF|text|Prestige Framework by Ar Sheeran Dev~n~Basecamp Mount Chiliad mapping: Red County MTA~n~Vehicle mods: Lamborghini Huracan, Ferrari F40~n~Skin: Mari Rose (DOA)  -  Weapon: M4A1 TWD by N4SPEED~n~Built with plugin-sdk, safetyhook and BASS");
    Prestige_UICreate(playerid, PM_UI_CLOSE, PM_UI_ROOT, "button", "ax|1|ay|1|px|1|py|1|x|-28|y|-28|w|160|h|42|color|C0141CFF|hover|E0242CFF|font|2|size|18|text|CLOSE|align|c");
    Prestige_UIFade(playerid, PM_UI_ROOT, 1.0, 200);
    Prestige_UICursor(playerid, true);
}

PM_CloseUI(playerid)
{
    Prestige_UICursor(playerid, false);
    Prestige_UIClear(playerid);
}

PM_SetMapVisible(playerid, bool:visible)
{
    for (new i = 0; i < sizeof gPM_MapModels; i++) {
        if (gPM_MapObject[playerid][i] != INVALID_OBJECT_ID) {
            DestroyPlayerObject(playerid, gPM_MapObject[playerid][i]);
            gPM_MapObject[playerid][i] = INVALID_OBJECT_ID;
        }
        if (visible) {
            gPM_MapObject[playerid][i] = CreatePlayerObject(playerid, PM_MAP_CARRIER + i,
                PM_MAP_X + gPM_MapOffsets[i][0],
                PM_MAP_Y + gPM_MapOffsets[i][1],
                PM_MAP_Z + gPM_MapOffsets[i][2],
                0.0, 0.0, 0.0, gPM_MapOffsets[i][3]);
        }
    }
}

PM_SetMapVisibleAll(bool:visible)
{
    gPM_MapShown = visible;
    for (new i = 0; i < MAX_PLAYERS; i++) {
        if (IsPlayerConnected(i)) PM_SetMapVisible(i, visible);
    }
}

PM_ToggleSkin(playerid, skinid)
{
    if (gPM_Skin[playerid] == skinid) {
        gPM_Skin[playerid] = 0;
        SetPlayerSkin(playerid, gPM_PrevSkin[playerid]);
        return;
    }
    if (!gPM_Skin[playerid]) gPM_PrevSkin[playerid] = GetPlayerSkin(playerid);
    gPM_Skin[playerid] = skinid;
    SetPlayerSkin(playerid, skinid);
}

PM_ToggleCar(playerid, item, modelid, const variant[] = "")
{
    new slot = item - PM_ITEM_INFERNUS;
    if (gPM_Car[playerid][slot] != INVALID_VEHICLE_ID) PM_DestroyCar(playerid, slot);
    else PM_SpawnCar(playerid, slot, modelid, variant);
}

PM_RunItem(playerid, item)
{
    new Float:x, Float:y, Float:z;
    switch (item) {
        case PM_ITEM_INFERNUS: PM_ToggleCar(playerid, item, PM_INFERNUS);
        case PM_ITEM_HURACAN:  PM_ToggleCar(playerid, item, PM_INFERNUS, PM_VARIANT_HURACAN);
        case PM_ITEM_F40:      PM_ToggleCar(playerid, item, PM_INFERNUS, PM_VARIANT_F40);
        case PM_ITEM_BANSHEE:  PM_ToggleCar(playerid, item, PM_BANSHEE);
        case PM_ITEM_MAP_OBJECTS:   PM_SetMapVisibleAll(!gPM_MapShown);
        case PM_ITEM_MAP_BASECAMP:  PM_Teleport(playerid, -2386.0, -2232.0, 33.3, 0.0);
        case PM_ITEM_MAP_RANGER:    PM_Teleport(playerid, -2400.8, -2203.0, 33.3, 0.0);
        case PM_ITEM_MAP_TRAILHEAD: PM_Teleport(playerid, -2353.2, -2190.0, 33.3, 0.0);
        case PM_ITEM_SKIN_SEB:   PM_ToggleSkin(playerid, PM_SKIN_SEB);
        case PM_ITEM_SKIN_MARIE: PM_ToggleSkin(playerid, PM_SKIN_MARIE);
        case PM_ITEM_WEP_M4: {
            if (Prestige_HasPlayerWeaponSkin(playerid, PM_WSKIN_M4_TWD)) Prestige_ResetPlayerWeaponSkin(playerid, PM_M4_MODEL);
            else {
                Prestige_SetPlayerWeaponSkin(playerid, PM_WSKIN_M4_TWD);
                GivePlayerWeapon(playerid, WEAPON_M4, 300);
            }
        }
        case PM_ITEM_WEP_SWAP: {
            gPM_WeaponSwap = !gPM_WeaponSwap;
            Prestige_RegisterWeaponSwap(WEAPON_DEAGLE, gPM_WeaponSwap ? WEAPON_M4 : -1);
            if (gPM_WeaponSwap) GivePlayerWeapon(playerid, WEAPON_DEAGLE, 100);
        }
        case PM_ITEM_WEP_GUNSHOT: {
            gPM_Gunshot = !gPM_Gunshot;
            if (gPM_Gunshot) {
                Prestige_RegisterWeaponSound(WEAPON_AK47, "sx_gunshot.wav", 70.0, 1.0);
                GivePlayerWeapon(playerid, WEAPON_AK47, 300);
            } else Prestige_RegisterWeaponSound(WEAPON_AK47, "", 70.0, 1.0);
        }
        case PM_ITEM_FX_FIRE .. PM_ITEM_FX_TEARGAS: {
            new index = item - PM_ITEM_FX_FIRE;
            gPM_FxOn[playerid][index] = !gPM_FxOn[playerid][index];
            if (gPM_FxOn[playerid][index]) {
                PM_FrontPosition(playerid, 6.0, x, y, z);
                gPM_FxPos[playerid][index][0] = x;
                gPM_FxPos[playerid][index][1] = y;
                gPM_FxPos[playerid][index][2] = z - 1.0;
            }
            for (new t = 0; t < MAX_PLAYERS; t++) {
                if (!Prestige_IsActive(t)) continue;
                if (gPM_FxOn[playerid][index]) PM_SendWorldFx(t, playerid, index);
                else Prestige_StopEffect(t, PM_FxHandle(playerid, index));
            }
        }
        case PM_ITEM_FX_EXPLOSION: {
            PM_FrontPosition(playerid, 8.0, x, y, z);
            for (new t = 0; t < MAX_PLAYERS; t++) {
                if (Prestige_IsActive(t)) Prestige_CreateEffect(t, PM_FxHandle(playerid, PM_FX_SLOTS - 1), "explosion_large", x, y, z - 1.0, 4000);
            }
        }
        case PM_ITEM_PFX_GRAIN .. PM_ITEM_PFX_RAIN: {
            new index = item - PM_ITEM_PFX_GRAIN;
            gPM_PostFxOn[playerid][index] = !gPM_PostFxOn[playerid][index];
            Prestige_SetPostFX(playerid, gPM_PostFx[index], gPM_PostFxOn[playerid][index] ? 1 : 0);
        }
        case PM_ITEM_SHAKE_LIGHT: Prestige_ShakeCamera(playerid, 0.04);
        case PM_ITEM_SHAKE_HEAVY: Prestige_ShakeCamera(playerid, 0.18);
        case PM_ITEM_TCYC_CRIMSON: {
            gPM_Crimson[playerid] = !gPM_Crimson[playerid];
            if (gPM_Crimson[playerid]) Prestige_SetTimecyc(playerid, "tc_crimson.dat");
            else Prestige_SetTimecyc(playerid, "");
        }
        case PM_ITEM_SND_LOCAL: Prestige_PlaySound(playerid, PM_SND_CHIME, "sx_chime.wav");
        case PM_ITEM_SND_3D: {
            gPM_Alarm[playerid] = !gPM_Alarm[playerid];
            if (gPM_Alarm[playerid]) {
                GetPlayerPos(playerid, gPM_AlarmPos[playerid][0], gPM_AlarmPos[playerid][1], gPM_AlarmPos[playerid][2]);
                SendCustomMessage(playerid, "PRESTIGE", "3D alarm placed here. Everyone nearby can hear it.");
            }
            for (new t = 0; t < MAX_PLAYERS; t++) {
                if (!Prestige_IsActive(t)) continue;
                if (gPM_Alarm[playerid]) PM_SendAlarm(t, playerid);
                else Prestige_StopSound(t, PM_AlarmHandle(playerid));
            }
        }
        case PM_ITEM_SND_ATTACHED: {
            gPM_Radio[playerid] = !gPM_Radio[playerid];
            if (gPM_Radio[playerid]) {
                if (IsPlayerInAnyVehicle(playerid)) {
                    gPM_RadioType[playerid]   = PM_ATTACH_VEHICLE;
                    gPM_RadioTarget[playerid] = GetPlayerVehicleID(playerid);
                } else {
                    gPM_RadioType[playerid]   = PM_ATTACH_PLAYER;
                    gPM_RadioTarget[playerid] = playerid;
                }
            }
            for (new t = 0; t < MAX_PLAYERS; t++) {
                if (!Prestige_IsActive(t)) continue;
                if (gPM_Radio[playerid]) PM_SendRadio(t, playerid);
                else Prestige_StopSound(t, PM_RadioHandle(playerid));
            }
        }
        case PM_ITEM_ABOUT: {
            PM_ShowAbout(playerid);
            return;
        }
    }
    PM_RefreshMenu(playerid);
}

PM_LoadBasecamp()
{
    new dff[64], col[64];
    for (new i = 0; i < sizeof gPM_MapModels; i++) {
        format(dff, sizeof dff, "%s.dff", gPM_MapModels[i]);
        format(col, sizeof col, "%s.col", gPM_MapModels[i]);
        Prestige_AddCarrierObject(PM_MAP_CARRIER + i, dff, PM_MAP_TXD, col, gPM_MapOffsets[i][3]);
    }
}

PM_RemoveBasecampWorld(playerid)
{
    RemoveBuildingForPlayer(playerid, 3281,  -2384.0, -2203.0, 33.3, 30.0);
    RemoveBuildingForPlayer(playerid, 18275, -2376.12, -2196.25, 34.54, 5.0);
    RemoveBuildingForPlayer(playerid, 18274, -2412.53, -2183.47, 32.28, 5.0);
}

/* ------------------------------------------------------------------ */
/*  Callbacks                                                          */
/* ------------------------------------------------------------------ */
public OnFilterScriptInit()
{
    Prestige_SetAssetURL("http://127.0.0.1:7777/");
    Prestige_AddCarrierSkin(PM_SKIN_SEB,   "SEB.dff",        "SEB.txd");
    Prestige_AddCarrierSkin(PM_SKIN_MARIE, "marie_doa.dff",  "marie_doa.txd");
    Prestige_AddWeaponSkin(PM_WSKIN_M4_TWD, PM_M4_MODEL, "m4a1_twd.dff", "m4a1_twd.txd");
    Prestige_AddVehicleVariant(PM_VARIANT_HURACAN, PM_INFERNUS, "lamborghini_huracan.dff", "lamborghini_huracan.txd");
    Prestige_AddVehicleVariant(PM_VARIANT_F40,     PM_INFERNUS, "ferrari_f40.dff",         "ferrari_f40.txd");
    Prestige_RegisterEngineSound(PM_BANSHEE, "sx_engine.wav", 50.0, 1.0, 0.7, 2.2, true);
    Prestige_AddFile("sx_chime.wav");
    Prestige_AddFile("sx_alarm.wav");
    Prestige_AddFile("sx_radio.wav");
    Prestige_AddFile("sx_gunshot.wav");
    Prestige_AddFile("tc_crimson.dat");
    PM_LoadBasecamp();
    for (new i = 0; i < MAX_PLAYERS; i++) {
        for (new s = 0; s < sizeof gPM_Car[]; s++) gPM_Car[i][s] = INVALID_VEHICLE_ID;
    }
    print("[prestige_demo] loaded");
    return 1;
}

public OnPlayerConnect(playerid)
{
    gPM_Page[playerid]    = 0;
    gPM_PrevSkin[playerid]= 0;
    gPM_Skin[playerid]    = 0;
    gPM_Crimson[playerid] = false;
    gPM_Alarm[playerid]   = false;
    gPM_Radio[playerid]   = false;
    for (new i = 0; i < sizeof gPM_PostFx;    i++) gPM_PostFxOn[playerid][i] = false;
    for (new i = 0; i < sizeof gPM_Effects;   i++) gPM_FxOn[playerid][i]     = false;
    for (new i = 0; i < sizeof gPM_MapModels; i++) gPM_MapObject[playerid][i] = INVALID_OBJECT_ID;
    PM_RemoveBasecampWorld(playerid);
    PM_SetMapVisible(playerid, gPM_MapShown);
    return 1;
}

public OnPlayerDisconnect(playerid, reason)
{
    for (new s = 0; s < sizeof gPM_Car[]; s++) PM_DestroyCar(playerid, s);
    PM_StopWorldOf(playerid);
    PM_SetMapVisible(playerid, false);
    return 1;
}

public Prestige_OnPlayerReady(playerid, client)
{
    if (client == PM_CLIENT_03DL)
        SendCustomMessage(playerid, "PRESTIGE", "Client plugin active (0.3.DL). Type /pmmenu.");
    else
        SendCustomMessage(playerid, "PRESTIGE", "Client plugin active (0.3.7-R1). Type /pmmenu.");
    printf("[prestige_demo] player %d ready (client %d)", playerid, client);
    for (new o = 0; o < MAX_PLAYERS; o++) {
        if (IsPlayerConnected(o)) PM_SyncWorldFrom(playerid, o);
    }
    return 1;
}

public Prestige_OnPlayerFileStatus(playerid, const file[], success)
{
    if (!success) printf("[prestige_demo] player %d failed to download %s", playerid, file);
    return 1;
}

public Prestige_OnPlayerUIClick(playerid, elementid)
{
    switch (elementid) {
        case PM_UI_CLOSE: PM_CloseUI(playerid);
        case PM_UI_BACK:  PM_ShowMenu(playerid);
        case PM_UI_PREV: {
            gPM_Page[playerid] = (gPM_Page[playerid] + PM_PageCount() - 1) % PM_PageCount();
            PM_RefreshMenu(playerid);
        }
        case PM_UI_NEXT: {
            gPM_Page[playerid] = (gPM_Page[playerid] + 1) % PM_PageCount();
            PM_RefreshMenu(playerid);
        }
        case PM_UI_ROW .. PM_UI_ROW + PM_ROWS - 1: {
            new item = gPM_Page[playerid] * PM_ROWS + (elementid - PM_UI_ROW);
            if (item < PM_ITEM_COUNT) PM_RunItem(playerid, item);
        }
    }
    return 1;
}

public OnPlayerCommandText(playerid, cmdtext[])
{
    if (!strcmp(cmdtext, "/pminfo", true)) {
        if (!Prestige_IsActive(playerid)) {
            SendCustomMessage(playerid, "PRESTIGE", "Client plugin is not active.");
            return 1;
        }
        if (Prestige_GetClient(playerid) == PM_CLIENT_03DL)
            SendCustomMessage(playerid, "PRESTIGE", "Client active on 0.3.DL.");
        else
            SendCustomMessage(playerid, "PRESTIGE", "Client active on 0.3.7-R1.");
        SendCustomMessage(playerid, "PRESTIGE", "Commands: /pmmenu, /pmcredit");
        return 1;
    }
    if (!strcmp(cmdtext, "/pmcredit", true)) {
        if (!Prestige_IsActive(playerid)) {
            SendCustomMessage(playerid, "PRESTIGE", "Prestige Framework by Ar Sheeran Dev.");
            return 1;
        }
        PM_ShowCredits(playerid);
        return 1;
    }
    if (!strcmp(cmdtext, "/pmmenu", true)) {
        if (!Prestige_IsActive(playerid)) {
            SendCustomMessage(playerid, "PRESTIGE", "The menu needs the Prestige client plugin.");
            return 1;
        }
        PM_ShowMenu(playerid);
        return 1;
    }
    return 0;
}
