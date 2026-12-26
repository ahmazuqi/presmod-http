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

// Bind dengan daftar kandidat nama — dipakai saat mangled name beda antar versi GTA.
template <typename T>
void BindAny(T& out, std::initializer_list<std::string> names, bool required = true) {
    for (const auto& n : names) {
        out = reinterpret_cast<T>(Sym(n));
        if (out) return;
    }
    if (required) {
        ++g_missing;
        Log("libGTASA: missing %s", names.begin()->c_str());
    }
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

    /* ------------------------------------------------------------------
     * Game loop + model info array.
     * Nama class di libGTASA Android: "CGame" (5), "CModelInfo" (10),
     * "CStreaming" (10). Versi lama memakai panjang berbeda, jadi kita
     * coba beberapa kandidat sekaligus.
     * ---------------------------------------------------------------- */
    BindAny(api.GameProcess, {
        "_ZN5CGame7ProcessEv",                 // Android libGTASA
        "_ZN5CGame9CProcessEv",                // varian alternatif
        Member("CGame", "Process", "Ev"),       // _ZN5CGame7ProcessEv fallback
    });
    BindAny(api.modelInfoPtrs, {
        "_ZN10CModelInfo16ms_modelInfoPtrsE",  // Android: CModelInfo (10 chars)
        Member("CModelInfo", "ms_modelInfoPtrs", "E"),
    });

    /* ------------------------------------------------------------------
     * Streaming
     * ---------------------------------------------------------------- */
    BindAny(api.RequestModel, {
        "_ZN10CStreaming18RequestModelStreamEi",
        Member("CStreaming", "RequestModel", "Eii"),
        Member("CStreaming", "RequestModel", "Ei"),
    });
    BindAny(api.LoadAllRequestedModels, {
        "_ZN10CStreaming22LoadAllRequestedModelsEb",
        Member("CStreaming", "LoadAllRequestedModels", "Eb"),
    });
    BindAny(api.RemoveModel, {
        "_ZN10CStreaming11RemoveModelEi",
        Member("CStreaming", "RemoveModel", "Ei"),
    });

    /* ------------------------------------------------------------------
     * CTxdStore
     * Signature di libGTASA Android berbeda dari PC:
     *   FindTxdSlot        -> FindTxdSlotFromHashKey(int)
     *   AddTxdSlot         -> AddTxdSlot(name, parent, isStatic)
     *   LoadTxd            -> StartLoadTxd(slot, RwStream*)
     *   SetCurrentTxd      -> SetCurrentTxd(int, const char*)
     *   RemoveRef          -> RemoveRefWithoutDelete(int)
     * ---------------------------------------------------------------- */
    BindAny(api.FindTxdSlot, {
        "_ZN9CTxdStore22FindTxdSlotFromHashKeyEi",     // Android
        Member("CTxdStore", "FindTxdSlot", "EPKc"),    // PC-style
    });
    BindAny(api.AddTxdSlot, {
        "_ZN9CTxdStore10AddTxdSlotEPKcS1_b",           // Android (3 args)
        Member("CTxdStore", "AddTxdSlot", "EPKc"),     // PC-style (1 arg)
    });
    BindAny(api.LoadTxd, {
        "_ZN9CTxdStore12StartLoadTxdEiP8RwStream",     // Android
        Member("CTxdStore", "LoadTxd", "EiPKc"),       // PC-style
    });
    BindAny(api.TxdAddRef, {
        "_ZN9CTxdStore6AddRefEi",
        Member("CTxdStore", "AddRef", "Ei"),
    });
    BindAny(api.TxdRemoveRef, {
        "_ZN9CTxdStore22RemoveRefWithoutDeleteEi",     // Android
        Member("CTxdStore", "RemoveRef", "Ei"),
    });
    BindAny(api.PushCurrentTxd, {
        "_ZN9CTxdStore14PushCurrentTxdEv",
        Member("CTxdStore", "PushCurrentTxd", "Ev"),
    });
    BindAny(api.PopCurrentTxd, {
        "_ZN9CTxdStore13PopCurrentTxdEv",
        Member("CTxdStore", "PopCurrentTxd", "Ev"),
    });
    BindAny(api.SetCurrentTxd, {
        "_ZN9CTxdStore13SetCurrentTxdEiPKc",           // Android (2 args)
        Member("CTxdStore", "SetCurrentTxd", "Ei"),    // PC-style (1 arg)
    });
    BindAny(api.UseCommonVehicleTxd, {
        "_ZN17CVehicleModelInfo30UseCommonVehicleTexDicationaryEv",   // Android (17 chars)
        "_ZN19CVehicleModelInfo30UseCommonVehicleTexDicationaryEv",  // fallback (19 chars)
    });
    BindAny(api.StopCommonVehicleTxd, {
        "_ZN17CVehicleModelInfo36StopUsingCommonVehicleTexDicationaryEv",
        "_ZN19CVehicleModelInfo36StopUsingCommonVehicleTexDicationaryEv",
    });

    /* ------------------------------------------------------------------
     * ModelInfo SetClump / SetAtomic / DeleteRwObject
     * Panjang nama class beda antar build; coba keduanya.
     * ---------------------------------------------------------------- */
    BindAny(api.ClumpSetClump, {
        "_ZN15CClumpModelInfo8SetClumpEP7RpClump",
        "_ZN16CClumpModelInfo8SetClumpEP7RpClump",
    });
    BindAny(api.VehicleSetClump, {
        "_ZN17CVehicleModelInfo8SetClumpEP7RpClump",
        "_ZN19CVehicleModelInfo8SetClumpEP7RpClump",
    });
    BindAny(api.PedSetClump, {
        "_ZN13CPedModelInfo8SetClumpEP7RpClump",
        "_ZN14CPedModelInfo8SetClumpEP7RpClump",
    });
    BindAny(api.WeaponSetClump, {
        "_ZN16CWeaponModelInfo8SetClumpEP7RpClump",
        "_ZN19CWeaponModelInfo8SetClumpEP7RpClump",
    });
    BindAny(api.AtomicSetAtomic, {
        "_ZN16CAtomicModelInfo9SetAtomicEP8RpAtomic",
        "_ZN17CAtomicModelInfo9SetAtomicEP8RpAtomic",
    });
    BindAny(api.ClumpDeleteRwObject, {
        "_ZN15CClumpModelInfo14DeleteRwObjectEv",
        "_ZN16CClumpModelInfo14DeleteRwObjectEv",
    });
    BindAny(api.VehicleDeleteRwObject, {
        "_ZN17CVehicleModelInfo14DeleteRwObjectEv",
        "_ZN19CVehicleModelInfo14DeleteRwObjectEv",
    }, false);
    BindAny(api.PedDeleteRwObject, {
        "_ZN13CPedModelInfo14DeleteRwObjectEv",
        "_ZN14CPedModelInfo14DeleteRwObjectEv",
    }, false);
    BindAny(api.AtomicDeleteRwObject, {
        "_ZN16CAtomicModelInfo14DeleteRwObjectEv",
        "_ZN17CAtomicModelInfo14DeleteRwObjectEv",
    });

    /* ------------------------------------------------------------------
     * Collision
     * Android: semua LoadCollisionModel* punya extra param PKc di akhir.
     * ---------------------------------------------------------------- */
    BindAny(api.ColModelCtor, {
        "_ZN9CColModelC1Ev",
        "_ZN9CColModelC2Ev",
    });
    BindAny(api.LoadCol1, {
        "_ZN11CFileLoader18LoadCollisionModelEPhR9CColModelPKc",   // Android
        Member("CFileLoader", "LoadCollisionModel", "EPhR9CColModel"), // PC-style
    });
    BindAny(api.LoadCol2, {
        "_ZN11CFileLoader22LoadCollisionModelVer2EPhjR9CColModelPKc",
        Member("CFileLoader", "LoadCollisionModelVer2", "EPhjR9CColModelPKc"),
    });
    BindAny(api.LoadCol3, {
        "_ZN11CFileLoader22LoadCollisionModelVer3EPhjR9CColModelPKc",
        Member("CFileLoader", "LoadCollisionModelVer3", "EPhjR9CColModelPKc"),
    });
    BindAny(api.LoadCol4, {
        "_ZN11CFileLoader22LoadCollisionModelVer4EPhjR9CColModelPKc",
        "_ZN11CFileLoader22LoadCollisionModelVer4EPvjR9CColModelPKc",
    }, false);
    if (!api.LoadCol4)
        Bind(api.LoadCol4, Member("CFileLoader", "LoadCollisionModelVer4", "EPhjR9CColModelPKc"));

    /* ------------------------------------------------------------------
     * RenderWare — mangled name pakai full return type di Android:
     *   RwStreamOpen    -> _Z12RwStreamOpen12RwStreamType18RwStreamAccessTypePKv
     * ---------------------------------------------------------------- */
    BindAny(api.RwStreamOpen, {
        "_Z12RwStreamOpen12RwStreamType18RwStreamAccessTypePKv",
        "RwStreamOpen",
    });
    BindAny(api.RwStreamClose, {
        "_Z13RwStreamCloseP8RwStreamPv",
        "RwStreamClose",
    });
    BindAny(api.RwStreamFindChunk, {
        "_Z17RwStreamFindChunkP8RwStreamjPjS1_",
        "RwStreamFindChunk",
    });
    BindAny(api.RpClumpStreamRead, {
        "_Z17RpClumpStreamReadP8RwStream",
        "RpClumpStreamRead",
    });
    BindAny(api.RpClumpDestroy, {
        "_Z14RpClumpDestroyP7RpClump",
        "RpClumpDestroy",
    });
    BindAny(api.RpClumpForAllAtomics, {
        "_Z20RpClumpForAllAtomicsP7RpClumpPFP8RpAtomicS2_PvES3_",
        "RpClumpForAllAtomics",
    });
    BindAny(api.RpAtomicClone, {
        "_Z13RpAtomicCloneP8RpAtomic",
        "RpAtomicClone",
    });
    BindAny(api.RpAtomicSetFrame, {
        "_Z16RpAtomicSetFrameP8RpAtomicP7RwFrame",
        "RpAtomicSetFrame",
    });
    BindAny(api.RwFrameCreate, {
        "_Z13RwFrameCreatev",
        "RwFrameCreate",
    });

    /* ------------------------------------------------------------------
     * FX + camera
     * ---------------------------------------------------------------- */
    BindAny(api.fxManager, {
        "g_fxMan",
    });
    BindAny(api.CreateFxSystem, {
        "_ZN11FxManager_c14CreateFxSystemEP12FxSystemBP_cP11RwMatrixTagS3_h",
        Member("FxManager_c", "CreateFxSystem", "EPcP5RwV3dP11RwMatrixTagh"),
        Member("FxManager_c", "CreateFxSystem", "EPKcP5RwV3dP11RwMatrixTagh"),
        Member("FxManager_c", "CreateFxSystem", "EPcP5RwV3dP11RwMatrixTagb"),
    });
    BindAny(api.FxPlay, {
        "_ZN10FxSystem_c4PlayEv",
        Member("FxSystem_c", "Play", "Ev"),
    });
    BindAny(api.FxPlayAndKill, {
        "_ZN10FxSystem_c11PlayAndKillEv",
        Member("FxSystem_c", "PlayAndKill", "Ev"),
    });
    BindAny(api.FxKill, {
        "_ZN10FxSystem_c4KillEv",
        Member("FxSystem_c", "Kill", "Ev"),
    });

    BindAny(api.camera, {
        "TheCamera",
    });
    BindAny(api.CamShakeNoPos, {
        "_Z13CamShakeNoPosP7CCameraf",
        "_ZN7CCamera8CamShakeEffff",
    });

    Log("libGTASA symbols resolved, %d missing", g_missing);
    return api.GameProcess != nullptr;
}

}
