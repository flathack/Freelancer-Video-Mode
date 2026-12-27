#pragma once

// Verified retail Freelancer 1.0 / 1.1 (32-bit x86) addresses, structs, and DLL exports.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdint>

#if defined(_MSC_VER)
#define FL_THISCALL __thiscall
#else
#define FL_THISCALL __attribute__((thiscall))
#endif

namespace fl
{

struct Vec3
{
    float x, y, z;
};

struct Matrix3
{
    float m[3][3];
};

// Matches retail FSpaceCamera (0x0040f150, sizeof == 0xc0).
struct SpaceCamera
{
    void*         vtable;        // +0x000
    float         World[9];      // +0x004 row-major 3x3 orientation
    float         WorldPos[3];   // +0x028 world eye position
    unsigned char bViewDirty;    // +0x034 set to 1 after modifying World/WorldPos
    unsigned char Pad035[3];
    float         View[9];       // +0x038
    float         ViewPos[3];    // +0x05c
    float         ScreenCenterX; // +0x068
    float         ScreenCenterY; // +0x06c
    float         HalfWidth;     // +0x070
    float         HalfHeight;    // +0x074
    float         XScale;        // +0x078
    float         YScale;        // +0x07c
    float         PlaneX[3];     // +0x080
    float         PlaneY[3];     // +0x08c
    float         HalfFovXDeg;   // +0x098
    float         FovYDeg;       // +0x09c
    float         Aspect;        // +0x0a0
    float         ZNear;         // +0x0a4
    float         ZFar;          // +0x0a8
    int           Viewport[4];   // +0x0ac
    unsigned char bCameraCut;    // +0x0bc
    unsigned char Pad0BD[3];
};

static_assert(sizeof(SpaceCamera) == 0xc0, "SpaceCamera layout mismatch");

// Opaque retail Common.dll types with verified sizes/offsets
struct BaseWatcher
{
    void const* Target = nullptr; // +0x00 Watchable*
    void*       Next   = nullptr; // +0x04 linked list node in Watchable
};
static_assert(sizeof(BaseWatcher) == 0x08, "BaseWatcher layout mismatch");

struct EquipTraverser
{
    unsigned      TypeMask;          // +0x00
    unsigned char bIncludeDestroyed; // +0x04
    unsigned char Pad[3];
    int           State;             // +0x08
    void*         Current;           // +0x0c
};
static_assert(sizeof(EquipTraverser) == 0x10, "EquipTraverser layout mismatch");

// ---------------------------------------------------------------------------
// Freelancer.exe fixed virtual addresses (retail 1.0 and 1.1 share identical .text)
// ---------------------------------------------------------------------------
namespace exe
{
    // SpaceState update/render frame
    constexpr uintptr_t kSpacePreStarSysCall   = 0x0054b0a3; // CALL 0x00554eb0 (StarSysUpdate)
    constexpr uintptr_t kStarSysUpdate         = 0x00554eb0;
    constexpr uintptr_t kSpacePostDrawCall     = 0x0054b114; // CALL 0x005a2a20 (Win3DImmedBatchFlushAll)
    constexpr uintptr_t kWin3DFlushAll         = 0x005a2a20;

    // HUD & cockpit hiding
    constexpr uintptr_t kHudCameraDraw         = 0x0051daa0; // thiscall(void*, unsigned, unsigned) RET 8
    constexpr uintptr_t kFirstPersonCockpitChk = 0x00518492; // fld [esp+0x2c]; fcomp ...; jne 0x5185d8
    constexpr uintptr_t kFirstPersonCockpitSkp = 0x005185d8;
    constexpr uintptr_t kWin3DDrawLoopHead     = 0x0059e3b9; // mov edi, ds:0x67dbe8 (6 bytes)
    constexpr uintptr_t kWin3DRegistryHeadPtr  = 0x0067dbe8;
    constexpr uintptr_t kWin3DCallMouseUpdate  = 0x0059e4d8; // CALL 0x0041f150 (MouseFrameUpdate)
    constexpr uintptr_t kMouseFrameUpdate      = 0x0041f150;

    // Mouse / cursor / wheel
    constexpr uintptr_t kMouseWheelHook        = 0x0041f2d5; // test esi,esi; mov ds:0x61684c, esi (8 bytes)
    constexpr uintptr_t kMouseCursorHook       = 0x0041f30a; // mov al, ds:0x6107dc (5 bytes)
    constexpr uintptr_t kMouseDispatchRouteCal = 0x0041f106; // CALL 0x00577680 (KeyMapRouteMouseEvent)
    constexpr uintptr_t kKeyMapRouteMouseEvent = 0x00577680;
    constexpr uintptr_t kMouseObj              = 0x006167b8;
    constexpr uintptr_t kMouseQueueMoveEvent   = 0x0041f850; // thiscall(kMouseObj)
    constexpr uintptr_t kCursorX               = 0x00616840; // int
    constexpr uintptr_t kCursorY               = 0x00616844; // int
    constexpr uintptr_t kMouseWheel            = 0x0061684c; // int
    constexpr uintptr_t kDrawCursorFlag        = 0x006107dc; // unsigned char

    // Audio / music / comm chatter
    constexpr uintptr_t kStarSysMusicCmp       = 0x005551fc; // cmp ds:0x67995c, esi (6 bytes)
    constexpr uintptr_t kMusicTrackGlobal      = 0x0067995c; // unsigned
    constexpr uintptr_t kSoundSourceGetAtten   = 0x004299e0; // stdcall(void* self, float* out) RET 8
    constexpr uintptr_t kVtableThrusterSound   = 0x005ddbfc;
    constexpr uintptr_t kCommPlayLine          = 0x004cbfc0; // thiscall(void* self, void* line) RET 4
    constexpr uintptr_t kCommTickVoice         = 0x004cbc40; // thiscall(void* self, float dt) RET 4

    // Space cameras & player state
    constexpr uintptr_t kActiveSpaceCameraPtr  = 0x00679738; // SpaceCamera*
    constexpr uintptr_t kPlayerCamPref         = 0x0067973c; // int (0 = first person, 1 = third person)
    constexpr uintptr_t kFirstPersonCamera     = 0x00678ba4; // SpaceCamera
    constexpr uintptr_t kThirdPersonCamera     = 0x00678d48; // SpaceCamera
    constexpr uintptr_t kTurretCamera          = 0x00678f60; // SpaceCamera
    constexpr uintptr_t kCameraController      = 0x00678b98; // owns all space cameras
    constexpr uintptr_t kCameraControllerReady = 0x00678ba0; // unsigned char
    constexpr uintptr_t kSwitchSpaceCameraMode = 0x00549e70; // thiscall(kCameraController, const char*, void*)
    constexpr uintptr_t kIsFirstPersonCam      = 0x0054bc80; // cdecl() -> bool
    constexpr uintptr_t kIsDockingCam          = 0x0054bca0; // cdecl() -> bool
    constexpr uintptr_t kGetPlayerObjRW        = 0x0054baf0; // cdecl() -> void*
    constexpr uintptr_t kGetPlayerSystem       = 0x004c4830; // cdecl() -> unsigned (system id)
    constexpr uintptr_t kGetLastPlayerThrottle = 0x004c7a00; // cdecl() -> float
    constexpr uintptr_t kSetPlayerCruise       = 0x004c7a90; // cdecl(bool)
    constexpr uintptr_t kSetPlayerThrottle     = 0x004c7af0; // cdecl(float)
    constexpr uintptr_t kGetPlayerCruiseActive = 0x004c7b90; // cdecl() -> bool

    // UI / window / IDS
    constexpr uintptr_t kRenderMgrWindow       = 0x006679f4; // HWND
    constexpr uintptr_t kRenderSurfaceWidth    = 0x00610850; // unsigned
    constexpr uintptr_t kRenderSurfaceHeight   = 0x00610854; // unsigned
    constexpr uintptr_t kDisplayDataPath       = 0x00679e0c; // inline char[0x104] (FClientPathString::Text)
    constexpr uintptr_t kNnMainHasActivePanel  = 0x0045a470; // cdecl() -> bool
    constexpr uintptr_t kIsLetterboxVisible    = 0x0041a3e0; // cdecl() -> int
    constexpr uintptr_t kIdsResMgr             = 0x0067eca8; // void*
    constexpr uintptr_t kGetIdsStringFallback  = 0x004347e0; // cdecl(void* mgr, unsigned ids, wchar_t* buf, int chars) -> unsigned

    // Verified retail struct offsets & bitmasks
    constexpr unsigned kShipClassMask          = 0x503u; // CObject::ClassShip
    constexpr int      kRp8DeviceOffset        = 0x130;  // RP8 IRenderPipeline -> IDirect3DDevice8*
    constexpr int      kSoundSlotAttachHandle  = 39;     // FSoundSource::GetAttachHandle() vtable slot
    constexpr size_t   kObjRW_WatchableOffset  = 0x08;
    constexpr size_t kObjRW_CObjectOffset      = 0x10;
    constexpr size_t kCObject_OrientOffset     = 0x08;
    constexpr size_t kCObject_ClassOffset      = 0x4c;
    constexpr size_t kCObject_BodyPtrOffset    = 0x54;
    constexpr size_t kCObject_ArchOffset       = 0x88;
    constexpr size_t kCSimple_IdOffset         = 0xb0;
    constexpr size_t kCSimple_OwnerPlayerOff   = 0xb4;
    constexpr size_t kCEqObj_EquipMgrOffset    = 0xe4;
    constexpr size_t kShipArch_StrafeForceOff  = 0x124;
    constexpr size_t kThrusterSound_ShipOffset = 0x30;
    constexpr size_t kComm_AttenOffset         = 0x18;
    constexpr size_t kComm_PositionalOffset    = 0x20;
}

// ---------------------------------------------------------------------------
// Dynamically resolved Common.dll & Server.dll API bindings
// ---------------------------------------------------------------------------
struct CommonApi
{
    HMODULE hCommon = nullptr;
    HMODULE hServer = nullptr;

    bool (__cdecl* SinglePlayer)() = nullptr;
    unsigned (__cdecl* CreateID)(const char*) = nullptr;

    bool (__cdecl* PhySys_GetCollisionState)(const void* obj) = nullptr;

    void (FL_THISCALL* CObject_EnableCollisionsR)(void* obj, bool enable) = nullptr;
    float (FL_THISCALL* CObject_GetPhysicalRadiusR)(const void* obj, Vec3& center) = nullptr;

    void* (FL_THISCALL* CShip_GetTarget)(const void* ship) = nullptr;
    bool (FL_THISCALL* CShip_IsUsingTradelane)(const void* ship) = nullptr;
    int (FL_THISCALL* CEqObj_IsCloaked)(const void* eqObj) = nullptr;
    unsigned (FL_THISCALL* CShip_GetName)(const void* ship) = nullptr;

    void (FL_THISCALL* CEquipTraverser_Ctor)(EquipTraverser* self, int typeMask) = nullptr;
    void* (FL_THISCALL* CEquipManager_Traverse)(void* mgr, EquipTraverser& walk) = nullptr;
    void* (__cdecl* CELightEquip_Cast)(void* equip) = nullptr;
    unsigned short (FL_THISCALL* CEquip_GetID)(const void* equip) = nullptr;
    bool (FL_THISCALL* CEquip_IsActive)(const void* equip) = nullptr;
    bool (FL_THISCALL* CEquip_Activate)(void* equip, bool on) = nullptr;

    void (FL_THISCALL* BaseWatcher_Ctor)(BaseWatcher* self) = nullptr;
    void (FL_THISCALL* BaseWatcher_Dtor)(BaseWatcher* self) = nullptr;
    void (FL_THISCALL* BaseWatcher_Set)(BaseWatcher* self, const void* watchable) = nullptr;

    float* pCruisingSpeed = nullptr;

    // Hook target addresses resolved from Common.dll exports
    void* pCEEngine_SimCtrl      = nullptr;
    void* pCSteering_SimCtrl     = nullptr;
    void* pCStrafeEngine_SimCtrl = nullptr;
    void* pCEqObj_IsTargetable   = nullptr;

    // Server.dll exports (resolved on demand — server.dll may load late in SP)
    int (__cdecl* Server_SetInvincible)(unsigned objId, bool invincible, bool fromPlayersOnly, float maxHpLoss) = nullptr;
    int (__cdecl* Server_GetInvincible)(unsigned objId, bool& invincible, bool& fromPlayersOnly, float& maxHpLoss) = nullptr;

    bool Init();
    void RefreshServer();
};

extern CommonApi g_api;

// Convenience inline wrappers around Freelancer.exe functions
inline SpaceCamera* GetActiveSpaceCamera()
{
    return *reinterpret_cast<SpaceCamera**>(exe::kActiveSpaceCameraPtr);
}

inline SpaceCamera* GetFirstPersonCamera()
{
    return reinterpret_cast<SpaceCamera*>(exe::kFirstPersonCamera);
}

inline SpaceCamera* GetThirdPersonCamera()
{
    return reinterpret_cast<SpaceCamera*>(exe::kThirdPersonCamera);
}

inline SpaceCamera* GetTurretCamera()
{
    return reinterpret_cast<SpaceCamera*>(exe::kTurretCamera);
}

inline void SetSpaceCameraPlayerPreference(int pref)
{
    *reinterpret_cast<int*>(exe::kPlayerCamPref) = pref;
}

inline void SwitchSpaceCameraMode(const char* mode)
{
    if (!*reinterpret_cast<const unsigned char*>(exe::kCameraControllerReady)) return;
    using Fn = void*(FL_THISCALL*)(void*, const char*, void*);
    reinterpret_cast<Fn>(exe::kSwitchSpaceCameraMode)(reinterpret_cast<void*>(exe::kCameraController), mode, nullptr);
}

inline bool IsFirstPersonCameraCurrent()
{
    using Fn = bool(__cdecl*)();
    return reinterpret_cast<Fn>(exe::kIsFirstPersonCam)();
}

inline bool IsDockingCameraCurrent()
{
    using Fn = bool(__cdecl*)();
    return reinterpret_cast<Fn>(exe::kIsDockingCam)();
}

inline void* GetPlayerObjRW()
{
    using Fn = void*(__cdecl*)();
    return reinterpret_cast<Fn>(exe::kGetPlayerObjRW)();
}

inline unsigned GetPlayerSystem()
{
    using Fn = unsigned(__cdecl*)();
    return reinterpret_cast<Fn>(exe::kGetPlayerSystem)();
}

inline void* ObjRW_CObject(void* objRW)
{
    if (!objRW) return nullptr;
    return *reinterpret_cast<void**>(reinterpret_cast<char*>(objRW) + exe::kObjRW_CObjectOffset);
}

inline const Vec3& ObjRW_GetPosition(void* objRW)
{
    using Fn = const Vec3&(FL_THISCALL*)(void*);
    void** vt = *reinterpret_cast<void***>(objRW);
    return reinterpret_cast<Fn>(vt[0])(objRW);
}

inline long ObjRW_GetIndex(void* objRW)
{
    using Fn = long(FL_THISCALL*)(void*);
    void** vt = *reinterpret_cast<void***>(objRW);
    return reinterpret_cast<Fn>(vt[7])(objRW);
}

inline unsigned ObjRW_GetID(void* objRW)
{
    using Fn = unsigned(FL_THISCALL*)(void*);
    void** vt = *reinterpret_cast<void***>(objRW);
    return reinterpret_cast<Fn>(vt[8])(objRW);
}

inline bool ObjRW_IsDying(void* objRW)
{
    using Fn = bool(FL_THISCALL*)(void*);
    void** vt = *reinterpret_cast<void***>(objRW);
    return reinterpret_cast<Fn>(vt[14])(objRW);
}

inline void* GetPlayerShipObject()
{
    void* rw = GetPlayerObjRW();
    if (!rw) return nullptr;
    void* obj = ObjRW_CObject(rw);
    if (!obj) return nullptr;
    unsigned cls = *reinterpret_cast<unsigned*>(reinterpret_cast<char*>(obj) + exe::kCObject_ClassOffset);
    return ((cls & exe::kShipClassMask) == exe::kShipClassMask) ? obj : nullptr;
}

inline float GetLastPlayerThrottle()
{
    using Fn = float(__cdecl*)();
    return reinterpret_cast<Fn>(exe::kGetLastPlayerThrottle)();
}

inline void SetPlayerCruise(bool on)
{
    using Fn = void(__cdecl*)(bool);
    reinterpret_cast<Fn>(exe::kSetPlayerCruise)(on);
}

inline void SetPlayerThrottle(float t)
{
    using Fn = void(__cdecl*)(float);
    reinterpret_cast<Fn>(exe::kSetPlayerThrottle)(t);
}

inline bool GetPlayerEngineCruiseActive()
{
    using Fn = bool(__cdecl*)();
    return reinterpret_cast<Fn>(exe::kGetPlayerCruiseActive)();
}

inline bool NnMainButtonHasActivePanel()
{
    using Fn = bool(__cdecl*)();
    return reinterpret_cast<Fn>(exe::kNnMainHasActivePanel)();
}

inline bool IsLetterboxVisible()
{
    using Fn = int(__cdecl*)();
    return reinterpret_cast<Fn>(exe::kIsLetterboxVisible)() != 0;
}

inline HWND GetGameWindow()
{
    return *reinterpret_cast<HWND*>(exe::kRenderMgrWindow);
}

inline int GetSurfaceWidth()
{
    return static_cast<int>(*reinterpret_cast<unsigned*>(exe::kRenderSurfaceWidth));
}

inline int GetSurfaceHeight()
{
    return static_cast<int>(*reinterpret_cast<unsigned*>(exe::kRenderSurfaceHeight));
}

inline int GetCursorX() { return *reinterpret_cast<int*>(exe::kCursorX); }
inline int GetCursorY() { return *reinterpret_cast<int*>(exe::kCursorY); }

// GetAsyncKeyState reports physical buttons, Freelancer follows the "swap mouse buttons" setting.
inline bool IsPrimaryMouseButtonDown()
{
    int vk = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

inline void SetSoftwareCursor(int x, int y)
{
    *reinterpret_cast<int*>(exe::kCursorX) = x;
    *reinterpret_cast<int*>(exe::kCursorY) = y;
}

inline void QueueMouseMoveEvent()
{
    using Fn = void(FL_THISCALL*)(void*);
    reinterpret_cast<Fn>(exe::kMouseQueueMoveEvent)(reinterpret_cast<void*>(exe::kMouseObj));
}

inline unsigned GetIdsStringW(unsigned ids, wchar_t* buf, int maxChars)
{
    void* mgr = *reinterpret_cast<void**>(exe::kIdsResMgr);
    if (!mgr || !ids) return 0;
    using Fn = unsigned(__cdecl*)(void*, unsigned, wchar_t*, int);
    return reinterpret_cast<Fn>(exe::kGetIdsStringFallback)(mgr, ids, buf, maxChars);
}

} // namespace fl
