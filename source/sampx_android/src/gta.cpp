#include "gta.h"
#include "aml.h"
#include "util.h"

namespace sx::gta {

Api api;

namespace {

constexpr const char* kLib = "libGTASA.so";
int g_missing = 0;

template <typename T>
void Bind(T& out, const std::string& name, bool required = true) {
    out = reinterpret_cast<T>(Sym(name));
    if (!out && required) {
        ++g_missing;
        Log("libGTASA: missing %s", name.c_str());
    }
}

template <typename T>
void BindAny(T& out, std::initializer_list<std::string> names) {
    for (const auto& n : names) {
        out = reinterpret_cast<T>(Sym(n));
        if (out) return;
    }
    ++g_missing;
    Log("libGTASA: missing %s", names.begin()->c_str());
}

}

uintptr_t Sym(const std::string& name) {
    return aml::Sym(kLib, name.c_str());
}

std::string Member(const char* cls, const char* name, const char* sig) {
    std::string c(cls), n(name);
    return "_ZN" + std::to_string(c.size()) + c + std::to_string(n.size()) + n + sig;
}

bool Init() {
    if (!aml::LibBase(kLib)) return false;
    g_missing = 0;

    // ----------------------------------------------------------------
    // CGame::Process — nama di APK ini: _ZN5CGame7ProcessEv
    // ----------------------------------------------------------------
    Bind(api.GameProcess, Member("CGame", "Process", "Ev"));

    // ----------------------------------------------------------------
    // CModelInfo::ms_modelInfoPtrs
    // ----------------------------------------------------------------
    Bind(api.modelInfoPtrs, Member("CModelInfo", "ms_modelInfoPtrs", "E"));

    // ----------------------------------------------------------------
    // CStreaming
    // ----------------------------------------------------------------
    BindAny(api.RequestModel, {
        Member("CStreaming", "RequestModel", "Eii"),
        Member("CStreaming", "RequestModel", "Ei"),
    });
    Bind(api.LoadAllRequestedModels, Member("CStreaming", "LoadAllRequestedModels", "Eb"));
    Bind(api.RemoveModel, Member("CStreaming", "RemoveModel", "Ei"));

    // ----------------------------------------------------------------
    // CTxdStore
    // APK ini:
    //   FindTxdSlotFromHashKey(int)   — _ZN9CTxdStore22FindTxdSlotFromHashKeyEi
    //   AddTxdSlot(name, parent, b)   — _ZN9CTxdStore10AddTxdSlotEPKcS1_b  (3 args)
    //   StartLoadTxd(slot, RwStream*) — _ZN9CTxdStore12StartLoadTxdEiP8RwStream
    //   SetCurrentTxd(slot, name)     — _ZN9CTxdStore13SetCurrentTxdEiPKc   (2 args)
    //   AddRef, RemoveRefWithoutDelete, PushCurrentTxd, PopCurrentTxd
    // ----------------------------------------------------------------
    BindAny(api.FindTxdSlot, {
        "_ZN9CTxdStore22FindTxdSlotFromHashKeyEi",   // APK
        Member("CTxdStore", "FindTxdSlot", "EPKc"),  // fallback PC-style
    });
    // 3-arg AddTxdSlot dari APK; fallback ke 1-arg (PC) jika tidak ada.
    BindAny(api.AddTxdSlot, {
        "_ZN9CTxdStore10AddTxdSlotEPKcS1_b",         // APK
        Member("CTxdStore", "AddTxdSlot", "EPKc"),
    });
    BindAny(api.LoadTxd, {
        "_ZN9CTxdStore12StartLoadTxdEiP8RwStream",   // APK
        Member("CTxdStore", "LoadTxd", "EiPKc"),
    });
    Bind(api.TxdAddRef, "_ZN9CTxdStore6AddRefEi");
    BindAny(api.TxdRemoveRef, {
        "_ZN9CTxdStore22RemoveRefWithoutDeleteEi",   // APK
        "_ZN9CTxdStore9RemoveRefEi",
    });
    Bind(api.PushCurrentTxd, "_ZN9CTxdStore14PushCurrentTxdEv");
    Bind(api.PopCurrentTxd,  "_ZN9CTxdStore13PopCurrentTxdEv");
    // 2-arg SetCurrentTxd dari APK: (int slot, const char* name)
    BindAny(api.SetCurrentTxd, {
        "_ZN9CTxdStore13SetCurrentTxdEiPKc",         // APK
        Member("CTxdStore", "SetCurrentTxd", "Ei"),  // fallback 1-arg
    });

    // ----------------------------------------------------------------
    // CVehicleModelInfo common vehicle TXD
    // APK: UseCommonVehicleTexDicationary (30 chars), StopUsingCommonVehicleTexDicationary (36 chars)
    // ----------------------------------------------------------------
    Bind(api.UseCommonVehicleTxd,  "_ZN17CVehicleModelInfo30UseCommonVehicleTexDicationaryEv");
    Bind(api.StopCommonVehicleTxd, "_ZN17CVehicleModelInfo36StopUsingCommonVehicleTexDicationaryEv");

    // ----------------------------------------------------------------
    // Model info SetClump / SetAtomic / DeleteRwObject
    // ----------------------------------------------------------------
    Bind(api.ClumpSetClump,   Member("CClumpModelInfo",   "SetClump",        "EP7RpClump"));
    Bind(api.VehicleSetClump, Member("CVehicleModelInfo", "SetClump",        "EP7RpClump"));
    Bind(api.PedSetClump,     Member("CPedModelInfo",     "SetClump",        "EP7RpClump"));
    Bind(api.WeaponSetClump,  Member("CWeaponModelInfo",  "SetClump",        "EP7RpClump"));
    Bind(api.AtomicSetAtomic, Member("CAtomicModelInfo",  "SetAtomic",       "EP8RpAtomic"));
    Bind(api.ClumpDeleteRwObject,   Member("CClumpModelInfo",   "DeleteRwObject", "Ev"));
    Bind(api.VehicleDeleteRwObject, Member("CVehicleModelInfo", "DeleteRwObject", "Ev"), false);
    Bind(api.PedDeleteRwObject,     Member("CPedModelInfo",     "DeleteRwObject", "Ev"), false);
    Bind(api.AtomicDeleteRwObject,  Member("CAtomicModelInfo",  "DeleteRwObject", "Ev"));

    // ----------------------------------------------------------------
    // CColModel ctor
    // ----------------------------------------------------------------
    BindAny(api.ColModelCtor, {"_ZN9CColModelC1Ev", "_ZN9CColModelC2Ev"});

    // ----------------------------------------------------------------
    // CFileLoader collision
    // APK:
    //   LoadCollisionModel(buf, model, name)      — 3 args
    //   LoadCollisionModelVer2/3/4(buf, sz, m, n) — 4 args
    // ----------------------------------------------------------------
    // Ver1: (unsigned char*, CColModel&, const char*)
    Bind(api.LoadCol1, "_ZN11CFileLoader18LoadCollisionModelEPhR9CColModelPKc");
    // Ver2: (unsigned char*, unsigned, CColModel&, const char*)
    Bind(api.LoadCol2, "_ZN11CFileLoader22LoadCollisionModelVer2EPhjR9CColModelPKc");
    // Ver3
    Bind(api.LoadCol3, "_ZN11CFileLoader22LoadCollisionModelVer3EPhjR9CColModelPKc");
    // Ver4 — coba dua varian signature
    BindAny(api.LoadCol4, {
        "_ZN11CFileLoader22LoadCollisionModelVer4EPhjR9CColModelPKc",
        Member("CFileLoader", "LoadCollisionModelVer4", "EPvjR9CColModelPKc"),
    });

    // ----------------------------------------------------------------
    // RenderWare — symbol di APK ini bukan bare name tapi C-mangled.
    // AML::Sym biasanya resolve bare name juga, tapi kita sediakan
    // mangled sebagai fallback eksplisit.
    // ----------------------------------------------------------------
    BindAny(api.RwStreamOpen, {
        "RwStreamOpen",
        "_Z12RwStreamOpen12RwStreamType18RwStreamAccessTypePKv",
    });
    BindAny(api.RwStreamClose, {
        "RwStreamClose",
        "_Z13RwStreamCloseP8RwStreamPv",
    });
    BindAny(api.RwStreamFindChunk, {
        "RwStreamFindChunk",
        "_Z17RwStreamFindChunkP8RwStreamjPjS1_",
    });
    BindAny(api.RpClumpStreamRead, {
        "RpClumpStreamRead",
        "_Z17RpClumpStreamReadP8RwStream",
    });
    BindAny(api.RpClumpDestroy, {
        "RpClumpDestroy",
        "_Z14RpClumpDestroyP7RpClump",
    });
    BindAny(api.RpClumpForAllAtomics, {
        "RpClumpForAllAtomics",
        "_Z20RpClumpForAllAtomicsP7RpClumpPFP8RpAtomicS2_PvES3_",
    });
    BindAny(api.RpAtomicClone, {
        "RpAtomicClone",
        "_Z13RpAtomicCloneP8RpAtomic",
    });
    BindAny(api.RpAtomicSetFrame, {
        "RpAtomicSetFrame",
        "_Z16RpAtomicSetFrameP8RpAtomicP7RwFrame",
    });
    BindAny(api.RwFrameCreate, {
        "RwFrameCreate",
        "_Z13RwFrameCreatev",
    });

    // ----------------------------------------------------------------
    // FX — CreateFxSystem ada dua overload di APK ini:
    //   (FxSystemBP_c*, RwMatrixTag*, RwMatrixTag*, unsigned char)   — 4 args
    //   (char*, RwV3d*, RwMatrixTag*, unsigned char)                 — 4 args
    // Kita butuh yang kedua (by-name).
    // ----------------------------------------------------------------
    Bind(api.fxManager, "g_fxMan");
    BindAny(api.CreateFxSystem, {
        "_ZN11FxManager_c14CreateFxSystemEPcP5RwV3dP11RwMatrixTagh",    // (char*,V3d*,Mat*,uc)
        "_ZN11FxManager_c14CreateFxSystemEPKcP5RwV3dP11RwMatrixTagh",   // (const char*,...)
        "_ZN11FxManager_c14CreateFxSystemEPcP11RwMatrixTagS2_h",        // (char*,Mat*,Mat*,uc)
    });
    Bind(api.FxPlay,       "_ZN10FxSystem_c4PlayEv");
    Bind(api.FxPlayAndKill,"_ZN10FxSystem_c11PlayAndKillEv");
    Bind(api.FxKill,       "_ZN10FxSystem_c4KillEv");

    // ----------------------------------------------------------------
    // Camera
    // ----------------------------------------------------------------
    Bind(api.camera,        "TheCamera");
    Bind(api.CamShakeNoPos, "_Z13CamShakeNoPosP7CCameraf");

    Log("libGTASA symbols resolved, %d missing", g_missing);
    return api.GameProcess != nullptr;
}

} // namespace sx::gta
