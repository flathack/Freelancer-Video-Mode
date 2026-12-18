#include "fl_hooks.h"
#include "fl_addresses.h"
#include "video_mode.h"
#include "overlay_ui.h"
#include "config.h"

#include <cstring>
#include <mutex>
#include <vector>

namespace fl
{
CommonApi g_api;

template <typename T>
static bool Resolve(HMODULE mod, const char* name, T& out)
{
    FARPROC p = GetProcAddress(mod, name);
    out = reinterpret_cast<T>(reinterpret_cast<void*>(p));
    return p != nullptr;
}

bool CommonApi::Init()
{
    hCommon = GetModuleHandleA("common.dll");
    if (!hCommon) return false;

    bool ok = true;
    ok &= Resolve(hCommon, "?SinglePlayer@@YA_NXZ", SinglePlayer);
    ok &= Resolve(hCommon, "?CreateID@@YAIPBD@Z", CreateID);
    ok &= Resolve(hCommon, "?GetCollisionState@PhySys@@YA_NPBUCObject@@@Z", PhySys_GetCollisionState);
    ok &= Resolve(hCommon, "?SetCollisionState@PhySys@@YAXPAUCObject@@_N@Z", PhySys_SetCollisionState);
    ok &= Resolve(hCommon, "?enable_collisions_r@CObject@@QAEX_N@Z", CObject_EnableCollisionsR);
    ok &= Resolve(hCommon, "?get_physical_radius_r@CSimple@@UBEMAAVVector@@@Z", CObject_GetPhysicalRadiusR);
    ok &= Resolve(hCommon, "?get_target@CShip@@QBEPAUIObjRW@@XZ", CShip_GetTarget);
    ok &= Resolve(hCommon, "?is_using_tradelane@CShip@@QBE_NXZ", CShip_IsUsingTradelane);
    ok &= Resolve(hCommon, "?is_cloaked@CEqObj@@QBEHXZ", CEqObj_IsCloaked);
    ok &= Resolve(hCommon, "?get_name@CShip@@UBEIXZ", CShip_GetName);

    ok &= Resolve(hCommon, "??0CEquipTraverser@@QAE@H@Z", CEquipTraverser_Ctor);
    ok &= Resolve(hCommon, "?Traverse@CEquipManager@@QAEPAVCEquip@@AAVCEquipTraverser@@@Z", CEquipManager_Traverse);
    ok &= Resolve(hCommon, "?cast@CELightEquip@@SAPAV1@PAVCEquip@@@Z", CELightEquip_Cast);
    ok &= Resolve(hCommon, "?GetID@CEquip@@QBEGXZ", CEquip_GetID);
    ok &= Resolve(hCommon, "?IsActive@CEquip@@UBE_NXZ", CEquip_IsActive);
    ok &= Resolve(hCommon, "?Activate@CEquip@@UAE_N_N@Z", CEquip_Activate);

    ok &= Resolve(hCommon, "??0BaseWatcher@@QAE@XZ", BaseWatcher_Ctor);
    ok &= Resolve(hCommon, "??1BaseWatcher@@QAE@XZ", BaseWatcher_Dtor);
    ok &= Resolve(hCommon, "?set@BaseWatcher@@QAEXPBUWatchable@@@Z", BaseWatcher_Set);

    Resolve(hCommon, "?CRUISING_SPEED@EngineEquipConsts@@3MA", pCruisingSpeed);
    Resolve(hCommon, "?do_simulation_controller@CEEngine@@MAEXPAVIVP_Event_Sim@@PAV?$IVP_U_Vector@VIVP_Core@@@@@Z", pCEEngine_SimCtrl);
    Resolve(hCommon, "?do_simulation_controller@CSteering@@MAEXPAVIVP_Event_Sim@@PAV?$IVP_U_Vector@VIVP_Core@@@@@Z", pCSteering_SimCtrl);
    Resolve(hCommon, "?do_simulation_controller@CStrafeEngine@@MAEXPAVIVP_Event_Sim@@PAV?$IVP_U_Vector@VIVP_Core@@@@@Z", pCStrafeEngine_SimCtrl);
    Resolve(hCommon, "?is_targetable@CEqObj@@UBE_NXZ", pCEqObj_IsTargetable);

    RefreshServer();
    return ok;
}

void CommonApi::RefreshServer()
{
    HMODULE srv = GetModuleHandleA("server.dll");
    if (srv == hServer && srv != nullptr) return;
    hServer = srv;
    Server_SetInvincible = nullptr;
    Server_GetInvincible = nullptr;
    if (!hServer) return;
    Resolve(hServer, "?SetInvincible@SpaceObj@pub@@YAHI_N0M@Z", Server_SetInvincible);
    Resolve(hServer, "?GetInvincible@SpaceObj@pub@@YAHIAA_N0AAM@Z", Server_GetInvincible);
}
} // namespace fl

namespace fl_hooks
{

namespace
{

// ---------------------------------------------------------------------------
// Minimal executable code page & patching helpers (compiler-agnostic x86)
// ---------------------------------------------------------------------------
struct PatchRecord
{
    uintptr_t Address = 0;
    std::vector<uint8_t> Original;
};

uint8_t* g_codePage = nullptr;
size_t   g_codeUsed = 0;
constexpr size_t kCodePageSize = 4096;

std::vector<PatchRecord> g_patches;

uint8_t* AllocCode(size_t bytes)
{
    if (!g_codePage)
    {
        g_codePage = static_cast<uint8_t*>(
            VirtualAlloc(nullptr, kCodePageSize, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    }
    if (!g_codePage || g_codeUsed + bytes > kCodePageSize) return nullptr;
    uint8_t* ptr = g_codePage + g_codeUsed;
    g_codeUsed += (bytes + 15u) & ~15u;
    return ptr;
}

struct Emitter
{
    uint8_t* base = nullptr;
    size_t   pos  = 0;

    void B(uint8_t v) { base[pos++] = v; }
    void Bytes(const uint8_t* p, size_t n) { std::memcpy(base + pos, p, n); pos += n; }
    void D32(uint32_t v) { std::memcpy(base + pos, &v, 4); pos += 4; }
    void CallAbs(const void* fn)
    {
        B(0xE8);
        uintptr_t next = reinterpret_cast<uintptr_t>(base + pos + 4);
        D32(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fn) - next));
    }
    void JmpAbs(uintptr_t target)
    {
        B(0xE9);
        uintptr_t next = reinterpret_cast<uintptr_t>(base + pos + 4);
        D32(static_cast<uint32_t>(target - next));
    }
};

bool VerifyBytes(uintptr_t addr, const uint8_t* expected, size_t len)
{
    return std::memcmp(reinterpret_cast<const void*>(addr), expected, len) == 0;
}

bool WriteMemory(uintptr_t addr, const void* src, size_t len)
{
    DWORD oldProt = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(addr), len, PAGE_EXECUTE_READWRITE, &oldProt))
        return false;
    PatchRecord rec;
    rec.Address = addr;
    rec.Original.resize(len);
    std::memcpy(rec.Original.data(), reinterpret_cast<const void*>(addr), len);
    std::memcpy(reinterpret_cast<void*>(addr), src, len);
    DWORD dummy = 0;
    VirtualProtect(reinterpret_cast<void*>(addr), len, oldProt, &dummy);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(addr), len);
    g_patches.push_back(std::move(rec));
    return true;
}

bool PatchRelCall(uintptr_t callSite, const uint8_t* expected5, const void* targetFn)
{
    if (!VerifyBytes(callSite, expected5, 5)) return false;
    uint8_t patch[5];
    patch[0] = 0xE8;
    uint32_t rel = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(targetFn) - (callSite + 5));
    std::memcpy(patch + 1, &rel, 4);
    return WriteMemory(callSite, patch, 5);
}

bool PatchJmp(uintptr_t site, size_t totalLen, const uint8_t* expected, const void* stub)
{
    if (totalLen < 5 || !VerifyBytes(site, expected, totalLen)) return false;
    std::vector<uint8_t> patch(totalLen, 0x90);
    patch[0] = 0xE9;
    uint32_t rel = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stub) - (site + 5));
    std::memcpy(patch.data() + 1, &rel, 4);
    return WriteMemory(site, patch.data(), totalLen);
}

void* InstallEntryDetour(uintptr_t funcAddr, size_t prologueLen, const uint8_t* expected, const void* hookFn)
{
    if (prologueLen < 5 || !VerifyBytes(funcAddr, expected, prologueLen)) return nullptr;
    uint8_t* tramp = AllocCode(prologueLen + 8);
    if (!tramp) return nullptr;
    Emitter e{tramp, 0};
    e.Bytes(reinterpret_cast<const uint8_t*>(funcAddr), prologueLen);
    e.JmpAbs(funcAddr + prologueLen);
    if (!PatchJmp(funcAddr, prologueLen, expected, hookFn))
        return nullptr;
    return tramp;
}

// ---------------------------------------------------------------------------
// Direct3D 8 device capture via rp8.dll IAT (works with d3d8, flar, dxwrapper)
// ---------------------------------------------------------------------------
using Direct3DCreate8Fn = flvm_d3d8::IDirect3D8*(__stdcall*)(UINT);
using CreateDeviceFn    = HRESULT(__stdcall*)(flvm_d3d8::IDirect3D8*, UINT, UINT, HWND, DWORD,
                                              flvm_d3d8::D3DPRESENT_PARAMETERS*, flvm_d3d8::IDirect3DDevice8**);
using ResetFn           = HRESULT(__stdcall*)(flvm_d3d8::IDirect3DDevice8*, flvm_d3d8::D3DPRESENT_PARAMETERS*);

Direct3DCreate8Fn g_origDirect3DCreate8 = nullptr;
CreateDeviceFn    g_origCreateDevice    = nullptr;
ResetFn           g_origReset           = nullptr;
flvm_d3d8::IDirect3DDevice8* g_device   = nullptr;
void**            g_createDevSlot       = nullptr;
void**            g_resetSlot           = nullptr;

HRESULT __stdcall Hook_Reset(flvm_d3d8::IDirect3DDevice8* dev, flvm_d3d8::D3DPRESENT_PARAMETERS* pp)
{
    overlay_ui::OnLostDevice();
    HRESULT hr = g_origReset(dev, pp);
    if (SUCCEEDED(hr))
        overlay_ui::OnResetDevice(dev);
    return hr;
}

HRESULT __stdcall Hook_CreateDevice(flvm_d3d8::IDirect3D8* d3d, UINT adapter, UINT devType,
                                    HWND focusWnd, DWORD behavior,
                                    flvm_d3d8::D3DPRESENT_PARAMETERS* pp,
                                    flvm_d3d8::IDirect3DDevice8** outDev)
{
    if (g_device)
        overlay_ui::OnLostDevice();
    HRESULT hr = g_origCreateDevice(d3d, adapter, devType, focusWnd, behavior, pp, outDev);
    if (SUCCEEDED(hr) && outDev && *outDev)
    {
        g_device = *outDev;
        void** vt = *reinterpret_cast<void***>(g_device);
        if (vt && vt[flvm_d3d8::kDevSlot_Reset] != reinterpret_cast<void*>(&Hook_Reset))
        {
            DWORD oldProt = 0;
            if (VirtualProtect(&vt[flvm_d3d8::kDevSlot_Reset], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt))
            {
                g_resetSlot = &vt[flvm_d3d8::kDevSlot_Reset];
                g_origReset = reinterpret_cast<ResetFn>(vt[flvm_d3d8::kDevSlot_Reset]);
                vt[flvm_d3d8::kDevSlot_Reset] = reinterpret_cast<void*>(&Hook_Reset);
                DWORD dummy = 0;
                VirtualProtect(&vt[flvm_d3d8::kDevSlot_Reset], sizeof(void*), oldProt, &dummy);
            }
        }
        overlay_ui::OnResetDevice(g_device);
    }
    return hr;
}

flvm_d3d8::IDirect3D8* __stdcall Hook_Direct3DCreate8(UINT sdkVer)
{
    flvm_d3d8::IDirect3D8* d3d = g_origDirect3DCreate8(sdkVer);
    if (d3d && !g_origCreateDevice)
    {
        void** vt = *reinterpret_cast<void***>(d3d);
        if (vt[flvm_d3d8::kD3D8Slot_CreateDevice] != reinterpret_cast<void*>(&Hook_CreateDevice))
        {
            DWORD oldProt = 0;
            if (VirtualProtect(&vt[flvm_d3d8::kD3D8Slot_CreateDevice], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt))
            {
                g_createDevSlot = &vt[flvm_d3d8::kD3D8Slot_CreateDevice];
                g_origCreateDevice = reinterpret_cast<CreateDeviceFn>(vt[flvm_d3d8::kD3D8Slot_CreateDevice]);
                vt[flvm_d3d8::kD3D8Slot_CreateDevice] = reinterpret_cast<void*>(&Hook_CreateDevice);
                DWORD dummy = 0;
                VirtualProtect(&vt[flvm_d3d8::kD3D8Slot_CreateDevice], sizeof(void*), oldProt, &dummy);
            }
        }
    }
    return d3d;
}

bool HookModuleIat(HMODULE mod, const char* funcName, void* replacement, void** origOut)
{
    if (!mod) return false;
    auto* base = reinterpret_cast<uint8_t*>(mod);
    auto* dos  = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;
    auto* nt   = reinterpret_cast<IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    DWORD impRva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
    if (!impRva) return false;

    auto* desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(base + impRva);
    for (; desc->Name; ++desc)
    {
        DWORD origFirst = desc->OriginalFirstThunk ? desc->OriginalFirstThunk : desc->FirstThunk;
        auto* origThunk = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + origFirst);
        auto* iatThunk  = reinterpret_cast<IMAGE_THUNK_DATA32*>(base + desc->FirstThunk);
        for (; origThunk->u1.AddressOfData; ++origThunk, ++iatThunk)
        {
            if (IMAGE_SNAP_BY_ORDINAL32(origThunk->u1.Ordinal)) continue;
            auto* byName = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(base + origThunk->u1.AddressOfData);
            if (std::strcmp(reinterpret_cast<const char*>(byName->Name), funcName) == 0)
            {
                if (*origOut == nullptr)
                    *origOut = reinterpret_cast<void*>(iatThunk->u1.Function);
                void* slotVal = replacement;
                WriteMemory(reinterpret_cast<uintptr_t>(&iatThunk->u1.Function), &slotVal, sizeof(void*));
                return true;
            }
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Game window WndProc + message-pump key interception (Esc exit + F9/F10)
// ---------------------------------------------------------------------------
HWND    g_hookedWnd  = nullptr;
WNDPROC g_origWndProc = nullptr;

using GetMessageAFn  = BOOL(WINAPI*)(LPMSG, HWND, UINT, UINT);
using PeekMessageAFn = BOOL(WINAPI*)(LPMSG, HWND, UINT, UINT, UINT);
GetMessageAFn  g_origGetMessageA  = nullptr;
PeekMessageAFn g_origPeekMessageA = nullptr;

bool HandleKeyMessage(UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg != WM_KEYDOWN && msg != WM_SYSKEYDOWN) return false;
    bool firstPress = (lp & 0x40000000) == 0;
    if (wp == VK_ESCAPE && video_mode::Recording())
    {
        video_mode::Stop();
        return true;
    }
    if (firstPress && config::g_cfg.ToggleKey && wp == config::g_cfg.ToggleKey)
    {
        if (video_mode::InFlight() && !video_mode::Recording())
        {
            video_mode::ToggleButtonVisible();
            return true;
        }
    }
    if (firstPress && config::g_cfg.QuickStartKey && wp == config::g_cfg.QuickStartKey)
    {
        if (video_mode::Recording())
        {
            video_mode::Stop();
            return true;
        }
        if (video_mode::InFlight())
        {
            video_mode::QuickStart();
            return true;
        }
    }
    return false;
}

BOOL WINAPI Hook_GetMessageA(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax)
{
    BOOL r = g_origGetMessageA(lpMsg, hWnd, wMsgFilterMin, wMsgFilterMax);
    if (r > 0 && lpMsg && HandleKeyMessage(lpMsg->message, lpMsg->wParam, lpMsg->lParam))
    {
        lpMsg->message = WM_NULL;
        lpMsg->wParam = 0;
        lpMsg->lParam = 0;
    }
    return r;
}

BOOL WINAPI Hook_PeekMessageA(LPMSG lpMsg, HWND hWnd, UINT wMsgFilterMin, UINT wMsgFilterMax, UINT wRemoveMsg)
{
    BOOL r = g_origPeekMessageA(lpMsg, hWnd, wMsgFilterMin, wMsgFilterMax, wRemoveMsg);
    if (r && (wRemoveMsg & PM_REMOVE) && lpMsg && HandleKeyMessage(lpMsg->message, lpMsg->wParam, lpMsg->lParam))
    {
        lpMsg->message = WM_NULL;
        lpMsg->wParam = 0;
        lpMsg->lParam = 0;
    }
    return r;
}

LRESULT CALLBACK Hook_WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (HandleKeyMessage(msg, wp, lp))
        return 0;
    return CallWindowProcA(g_origWndProc, hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// Freelancer.exe & Common.dll C++ hook callbacks
// ---------------------------------------------------------------------------
void __cdecl Hook_PreStarSysUpdate(float dt)
{
    EnsureWndProcHooked();
    video_mode::OnSpaceFrame(dt);
    using Fn = void(__cdecl*)(float);
    reinterpret_cast<Fn>(fl::exe::kStarSysUpdate)(dt);
}

void __cdecl Hook_PostDrawScene()
{
    video_mode::RestoreCamera();
    using Fn = void(__cdecl*)();
    reinterpret_cast<Fn>(fl::exe::kWin3DFlushAll)();
}

void __cdecl Hook_PreMouseFrameUpdate()
{
    EnsureWndProcHooked();
    video_mode::OnRenderTick();
    if (auto* dev = GetD3DDevice())
        overlay_ui::Render(dev);
    using Fn = void(__cdecl*)();
    reinterpret_cast<Fn>(fl::exe::kMouseFrameUpdate)();
}

unsigned char __cdecl Hook_KeyMapRouteMouseEvent(void* record)
{
    int buttonIdx = *reinterpret_cast<int*>(reinterpret_cast<char*>(record) + 0x20);
    bool isDown   = (*reinterpret_cast<unsigned char*>(reinterpret_cast<char*>(record) + 0x18)) != 0;

    if (overlay_ui::HandleMouseButton(buttonIdx, isDown))
        return 1;

    if (buttonIdx == 0 && video_mode::Recording())
        video_mode::SteeringButton(isDown);

    using Fn = unsigned char(__cdecl*)(void*);
    return reinterpret_cast<Fn>(fl::exe::kKeyMapRouteMouseEvent)(record);
}

// Entry detours
using HudCamDrawFn = void(FL_THISCALL*)(void*, unsigned, unsigned);
HudCamDrawFn g_origHudCamDraw = nullptr;

void FL_THISCALL Hook_HudCameraDraw(void* self, unsigned a, unsigned b)
{
    if (video_mode::Recording())
        return;
    g_origHudCamDraw(self, a, b);
}

using SoundGetAttenFn = int(__stdcall*)(void*, float*);
SoundGetAttenFn g_origSoundGetAtten = nullptr;

int __stdcall Hook_SoundGetAttenuation(void* self, float* out)
{
    if (out && video_mode::ShouldMuteSoundSource(self))
    {
        *out = -96.0f;
        return 0; // GR_OK
    }
    return g_origSoundGetAtten(self, out);
}

using CommPlayLineFn  = bool(FL_THISCALL*)(void*, void*);
using CommTickVoiceFn = bool(FL_THISCALL*)(void*, float);
CommPlayLineFn  g_origCommPlayLine  = nullptr;
CommTickVoiceFn g_origCommTickVoice = nullptr;

bool FL_THISCALL Hook_CommPlayLine(void* self, void* line)
{
    auto* base = reinterpret_cast<char*>(self);
    bool positional = (*reinterpret_cast<unsigned char*>(base + fl::exe::kComm_PositionalOffset)) != 0;
    if (positional && video_mode::MuteChatter())
    {
        float* atten = reinterpret_cast<float*>(base + fl::exe::kComm_AttenOffset);
        float saved = *atten;
        *atten = -96.0f;
        bool r = g_origCommPlayLine(self, line);
        *atten = saved;
        return r;
    }
    return g_origCommPlayLine(self, line);
}

bool FL_THISCALL Hook_CommTickVoice(void* self, float dt)
{
    auto* base = reinterpret_cast<char*>(self);
    bool positional = (*reinterpret_cast<unsigned char*>(base + fl::exe::kComm_PositionalOffset)) != 0;
    if (positional && video_mode::MuteChatter())
    {
        float* atten = reinterpret_cast<float*>(base + fl::exe::kComm_AttenOffset);
        float saved = *atten;
        *atten = -96.0f;
        bool r = g_origCommTickVoice(self, dt);
        *atten = saved;
        return r;
    }
    return g_origCommTickVoice(self, dt);
}

// Common.dll physics & AI detours
using SimCtrlFn = void(FL_THISCALL*)(void*, void*, void*);
SimCtrlFn g_origEngineSimCtrl   = nullptr;
SimCtrlFn g_origSteeringSimCtrl = nullptr;
SimCtrlFn g_origStrafeSimCtrl   = nullptr;
std::mutex g_cruiseMutex;
std::mutex g_strafeMutex;

void FL_THISCALL Hook_CEEngineSimCtrl(void* self, void* ev, void* cores)
{
    // In retail Common.dll, CPhysControllerEquip subobject is at CEEngine+0x20,
    // so OwnerShip (CEEngine+0x04) sits at self - 0x1c.
    void* owner = *reinterpret_cast<void**>(reinterpret_cast<char*>(self) - 0x1c);
    float target = video_mode::CruiseTargetSpeed(owner);
    if (target > 0.0f && fl::g_api.pCruisingSpeed)
    {
        std::lock_guard<std::mutex> lock(g_cruiseMutex);
        float saved = *fl::g_api.pCruisingSpeed;
        *fl::g_api.pCruisingSpeed = target;
        g_origEngineSimCtrl(self, ev, cores);
        *fl::g_api.pCruisingSpeed = saved;
        return;
    }
    if (video_mode::Recording())
    {
        std::lock_guard<std::mutex> lock(g_cruiseMutex);
        g_origEngineSimCtrl(self, ev, cores);
        return;
    }
    g_origEngineSimCtrl(self, ev, cores);
}

void FL_THISCALL Hook_CSteeringSimCtrl(void* self, void* ev, void* cores)
{
    void* owner = *reinterpret_cast<void**>(reinterpret_cast<char*>(self) + 0x14);
    float scale = video_mode::SteeringRateScale(owner);
    if (scale != 1.0f)
    {
        auto* axis = reinterpret_cast<fl::Vec3*>(reinterpret_cast<char*>(self) + 0x1c);
        fl::Vec3 saved = *axis;
        axis->x *= scale;
        axis->y *= scale;
        axis->z *= scale;
        g_origSteeringSimCtrl(self, ev, cores);
        *axis = saved;
        return;
    }
    g_origSteeringSimCtrl(self, ev, cores);
}

void FL_THISCALL Hook_CStrafeSimCtrl(void* self, void* ev, void* cores)
{
    void* owner = *reinterpret_cast<void**>(reinterpret_cast<char*>(self) + 0x14);
    int dir     = *reinterpret_cast<int*>(reinterpret_cast<char*>(self) + 0x18);
    if (dir != 0)
    {
        bool vertical = (dir == 3 || dir == 4);
        float scale = video_mode::StrafeForceScale(owner, vertical);
        if (scale == 0.0f)
            return;
        if (scale != 1.0f && owner)
        {
            void* arch = *reinterpret_cast<void**>(reinterpret_cast<char*>(owner) + fl::exe::kCObject_ArchOffset);
            if (arch)
            {
                std::lock_guard<std::mutex> lock(g_strafeMutex);
                float* strafeForce = reinterpret_cast<float*>(reinterpret_cast<char*>(arch) + fl::exe::kShipArch_StrafeForceOff);
                float saved = *strafeForce;
                *strafeForce = saved * scale;
                g_origStrafeSimCtrl(self, ev, cores);
                *strafeForce = saved;
                return;
            }
        }
    }
    if (video_mode::Recording())
    {
        std::lock_guard<std::mutex> lock(g_strafeMutex);
        g_origStrafeSimCtrl(self, ev, cores);
        return;
    }
    g_origStrafeSimCtrl(self, ev, cores);
}

using IsTargetableFn = bool(FL_THISCALL*)(const void*);
IsTargetableFn g_origIsTargetable = nullptr;

bool FL_THISCALL Hook_CEqObjIsTargetable(const void* self)
{
    if (video_mode::ShouldHideFromAI(self))
        return false;
    return g_origIsTargetable(self);
}

// ---------------------------------------------------------------------------
// Tiny C helpers called from our emitted mid-function stubs
// ---------------------------------------------------------------------------
extern "C" uint8_t __cdecl Stub_IsRecording()
{
    return video_mode::Recording() ? 1 : 0;
}

extern "C" uint8_t __cdecl Stub_ShouldHideCockpit()
{
    return (video_mode::Recording() && !video_mode::KeepView()) ? 1 : 0;
}

extern "C" uint8_t __cdecl Stub_ShouldDrawCursor()
{
    if (video_mode::Recording() && !video_mode::ShowExit())
        return 0;
    return *reinterpret_cast<const uint8_t*>(fl::exe::kDrawCursorFlag);
}

extern "C" int __cdecl Stub_OnMouseWheel(int wheel)
{
    if (!wheel) return 0;
    if (overlay_ui::HandleMouseWheel(wheel))
        return 0;
    if (video_mode::HandleMouseWheel(wheel))
        return 0;
    return wheel;
}

extern "C" uint32_t __cdecl Stub_ResolveMusicTrack(int state, uint32_t track)
{
    if (state >= 0 && state <= 2)
    {
        uint32_t custom = video_mode::SelectedScore();
        if (custom) return custom;
    }
    return track;
}

// ---------------------------------------------------------------------------
// Emitted mid-function x86 stubs (identical on MinGW & MSVC)
// ---------------------------------------------------------------------------
void* BuildWin3DLoopStub()
{
    uint8_t* code = AllocCode(64);
    if (!code) return nullptr;
    Emitter e{code, 0};
    e.B(0x50); // push eax
    e.B(0x51); // push ecx
    e.B(0x52); // push edx
    e.CallAbs(reinterpret_cast<const void*>(&Stub_IsRecording));
    e.B(0x84); e.B(0xC0); // test al, al
    e.B(0x5A); // pop edx
    e.B(0x59); // pop ecx
    e.B(0x58); // pop eax
    e.B(0x75); e.B(0x0B); // jne +11 (hide_hud)
    // normal: mov edi, ds:0x67dbe8 (6 bytes) + jmp 0x59e3bf (5 bytes) = 11 bytes
    e.B(0x8B); e.B(0x3D); e.D32(static_cast<uint32_t>(fl::exe::kWin3DRegistryHeadPtr));
    e.JmpAbs(fl::exe::kWin3DDrawLoopHead + 6);
    // hide_hud: xor edi, edi; jmp 0x59e3bf
    e.B(0x31); e.B(0xFF);
    e.JmpAbs(fl::exe::kWin3DDrawLoopHead + 6);
    return code;
}

void* BuildCockpitHideStub()
{
    uint8_t* code = AllocCode(64);
    if (!code) return nullptr;
    Emitter e{code, 0};
    e.B(0x60); // pushad
    e.CallAbs(reinterpret_cast<const void*>(&Stub_ShouldHideCockpit));
    e.B(0x84); e.B(0xC0); // test al, al
    e.B(0x74); e.B(0x06); // je +6 (normal)
    e.B(0x61); // popad
    e.JmpAbs(fl::exe::kFirstPersonCockpitSkp);
    // normal:
    e.B(0x61); // popad
    // Original 10 bytes at 0x00518492: fld [esp+0x2c]; fcomp qword [0x5c8b68]
    const uint8_t orig[10] = {0xD9, 0x44, 0x24, 0x2C, 0xDC, 0x1D, 0x68, 0x8B, 0x5C, 0x00};
    e.Bytes(orig, 10);
    e.JmpAbs(fl::exe::kFirstPersonCockpitChk + 10);
    return code;
}

void* BuildMouseWheelStub()
{
    uint8_t* code = AllocCode(64);
    if (!code) return nullptr;
    Emitter e{code, 0};
    e.B(0x50); // push eax
    e.B(0x51); // push ecx
    e.B(0x52); // push edx
    e.B(0x56); // push esi
    e.CallAbs(reinterpret_cast<const void*>(&Stub_OnMouseWheel));
    e.B(0x83); e.B(0xC4); e.B(0x04); // add esp, 4
    e.B(0x89); e.B(0xC6); // mov esi, eax
    e.B(0x5A); // pop edx
    e.B(0x59); // pop ecx
    e.B(0x58); // pop eax
    // mov ds:0x61684c, esi; test esi, esi; jmp 0x41f2dd
    e.B(0x89); e.B(0x35); e.D32(static_cast<uint32_t>(fl::exe::kMouseWheel));
    e.B(0x85); e.B(0xF6);
    e.JmpAbs(fl::exe::kMouseWheelHook + 8);
    return code;
}

void* BuildCursorDrawStub()
{
    uint8_t* code = AllocCode(48);
    if (!code) return nullptr;
    Emitter e{code, 0};
    e.B(0x51); // push ecx
    e.B(0x52); // push edx
    e.CallAbs(reinterpret_cast<const void*>(&Stub_ShouldDrawCursor));
    e.B(0x5A); // pop edx
    e.B(0x59); // pop ecx
    e.JmpAbs(fl::exe::kMouseCursorHook + 5);
    return code;
}

void* BuildMusicOverrideStub()
{
    uint8_t* code = AllocCode(64);
    if (!code) return nullptr;
    Emitter e{code, 0};
    e.B(0x50); // push eax
    e.B(0x51); // push ecx
    e.B(0x52); // push edx
    e.B(0x56); // push esi (track)
    e.B(0x50); // push eax (state)
    e.CallAbs(reinterpret_cast<const void*>(&Stub_ResolveMusicTrack));
    e.B(0x83); e.B(0xC4); e.B(0x08); // add esp, 8
    e.B(0x89); e.B(0xC6); // mov esi, eax
    e.B(0x5A); // pop edx
    e.B(0x59); // pop ecx
    e.B(0x58); // pop eax
    // cmp DWORD PTR ds:0x67995c, esi; jmp 0x555202
    e.B(0x39); e.B(0x35); e.D32(static_cast<uint32_t>(fl::exe::kMusicTrackGlobal));
    e.JmpAbs(fl::exe::kStarSysMusicCmp + 6);
    return code;
}

} // namespace

flvm_d3d8::IDirect3DDevice8* GetD3DDevice()
{
    if (!g_device)
    {
        // Fallback: retail RP8.dll stores IDirect3DDevice8* at DALib::Pipeline + 0x130
        HMODULE dalib = GetModuleHandleA("DALib.dll");
        if (dalib)
        {
            auto** pipe = reinterpret_cast<uint8_t**>(
                reinterpret_cast<void*>(GetProcAddress(dalib, "?Pipeline@DALib@@3PAUIRenderPipeline@@A")));
            if (pipe && *pipe)
            {
                auto* dev = *reinterpret_cast<flvm_d3d8::IDirect3DDevice8**>(*pipe + 0x130);
                if (dev)
                {
                    g_device = dev;
                    void** vt = *reinterpret_cast<void***>(g_device);
                    if (!g_origReset && vt && vt[flvm_d3d8::kDevSlot_Reset] != reinterpret_cast<void*>(&Hook_Reset))
                    {
                        DWORD oldProt = 0;
                        if (VirtualProtect(&vt[flvm_d3d8::kDevSlot_Reset], sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt))
                        {
                            g_resetSlot = &vt[flvm_d3d8::kDevSlot_Reset];
                            g_origReset = reinterpret_cast<ResetFn>(vt[flvm_d3d8::kDevSlot_Reset]);
                            vt[flvm_d3d8::kDevSlot_Reset] = reinterpret_cast<void*>(&Hook_Reset);
                            DWORD dummy = 0;
                            VirtualProtect(&vt[flvm_d3d8::kDevSlot_Reset], sizeof(void*), oldProt, &dummy);
                        }
                    }
                    overlay_ui::OnResetDevice(g_device);
                }
            }
        }
    }
    return g_device;
}

void EnsureWndProcHooked()
{
    HWND wnd = fl::GetGameWindow();
    if (!wnd || wnd == g_hookedWnd) return;
    if (g_hookedWnd && g_origWndProc)
        SetWindowLongPtrA(g_hookedWnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_origWndProc));
    g_origWndProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrA(wnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&Hook_WndProc)));
    if (g_origWndProc)
        g_hookedWnd = wnd;
}

bool InstallAll()
{
    // Safety check: confirm we are inside retail Freelancer.exe (not FLServer.exe)
    const uint8_t kPreStarSys[5] = {0xE8, 0x08, 0x9E, 0x00, 0x00};
    const uint8_t kPostDraw[5]   = {0xE8, 0x07, 0x79, 0x05, 0x00};
    if (!VerifyBytes(fl::exe::kSpacePreStarSysCall, kPreStarSys, 5) ||
        !VerifyBytes(fl::exe::kSpacePostDrawCall, kPostDraw, 5))
    {
        return false;
    }

    if (!fl::g_api.Init())
        return false;

    // 1. D3D8 device capture from rp8.dll + message pump key interception on Freelancer.exe
    HMODULE hRp8 = GetModuleHandleA("rp8.dll");
    if (hRp8)
    {
        HookModuleIat(hRp8, "Direct3DCreate8",
                      reinterpret_cast<void*>(&Hook_Direct3DCreate8),
                      reinterpret_cast<void**>(&g_origDirect3DCreate8));
    }
    HMODULE hExe = GetModuleHandleA(nullptr);
    if (hExe)
    {
        HookModuleIat(hExe, "GetMessageA",
                      reinterpret_cast<void*>(&Hook_GetMessageA),
                      reinterpret_cast<void**>(&g_origGetMessageA));
        HookModuleIat(hExe, "PeekMessageA",
                      reinterpret_cast<void*>(&Hook_PeekMessageA),
                      reinterpret_cast<void**>(&g_origPeekMessageA));
    }

    // 2-3. SpaceState camera apply & restore
    PatchRelCall(fl::exe::kSpacePreStarSysCall, kPreStarSys, reinterpret_cast<const void*>(&Hook_PreStarSysUpdate));
    PatchRelCall(fl::exe::kSpacePostDrawCall, kPostDraw, reinterpret_cast<const void*>(&Hook_PostDrawScene));

    // 4. 3D HUD draw skip
    const uint8_t kHudCamBytes[10] = {0x51, 0x56, 0x8B, 0xF1, 0x8B, 0x86, 0xC0, 0x00, 0x00, 0x00};
    g_origHudCamDraw = reinterpret_cast<HudCamDrawFn>(
        InstallEntryDetour(fl::exe::kHudCameraDraw, 10, kHudCamBytes, reinterpret_cast<const void*>(&Hook_HudCameraDraw)));

    // 5. Cockpit mesh pass skip (when !Natural)
    const uint8_t kCockpitBytes[10] = {0xD9, 0x44, 0x24, 0x2C, 0xDC, 0x1D, 0x68, 0x8B, 0x5C, 0x00};
    if (void* stub = BuildCockpitHideStub())
        PatchJmp(fl::exe::kFirstPersonCockpitChk, 10, kCockpitBytes, stub);

    // 6. 2D Win3D HUD skip
    const uint8_t kWin3DLoopBytes[6] = {0x8B, 0x3D, 0xE8, 0xDB, 0x67, 0x00};
    if (void* stub = BuildWin3DLoopStub())
        PatchJmp(fl::exe::kWin3DDrawLoopHead, 6, kWin3DLoopBytes, stub);

    // 7. Overlay render right before Freelancer draws its cursor
    const uint8_t kMouseUpdateCall[5] = {0xE8, 0x73, 0x0C, 0xE8, 0xFF};
    PatchRelCall(fl::exe::kWin3DCallMouseUpdate, kMouseUpdateCall, reinterpret_cast<const void*>(&Hook_PreMouseFrameUpdate));

    // 8. Mouse wheel intercept
    const uint8_t kWheelBytes[8] = {0x85, 0xF6, 0x89, 0x35, 0x4C, 0x68, 0x61, 0x00};
    if (void* stub = BuildMouseWheelStub())
        PatchJmp(fl::exe::kMouseWheelHook, 8, kWheelBytes, stub);

    // 9. Cursor hide while recording
    const uint8_t kCursorBytes[5] = {0xA0, 0xDC, 0x07, 0x61, 0x00};
    if (void* stub = BuildCursorDrawStub())
        PatchJmp(fl::exe::kMouseCursorHook, 5, kCursorBytes, stub);

    // 10. Mouse click dispatch intercept (UI click consumption + LMB steering center)
    const uint8_t kKeyMapCall[5] = {0xE8, 0x75, 0x85, 0x15, 0x00};
    PatchRelCall(fl::exe::kMouseDispatchRouteCal, kKeyMapCall, reinterpret_cast<const void*>(&Hook_KeyMapRouteMouseEvent));

    // 11. Soundtrack override
    const uint8_t kMusicCmpBytes[6] = {0x39, 0x35, 0x5C, 0x99, 0x67, 0x00};
    if (void* stub = BuildMusicOverrideStub())
        PatchJmp(fl::exe::kStarSysMusicCmp, 6, kMusicCmpBytes, stub);

    // 12. Own ship sounds mute
    const uint8_t kSoundAttenBytes[5] = {0x56, 0x8B, 0x74, 0x24, 0x08};
    g_origSoundGetAtten = reinterpret_cast<SoundGetAttenFn>(
        InstallEntryDetour(fl::exe::kSoundSourceGetAtten, 5, kSoundAttenBytes, reinterpret_cast<const void*>(&Hook_SoundGetAttenuation)));

    // 13. NPC chatter mute
    const uint8_t kPlayLineBytes[7]  = {0x83, 0xEC, 0x18, 0x8A, 0x44, 0x24, 0x04};
    const uint8_t kTickVoiceBytes[6] = {0x81, 0xEC, 0x90, 0x00, 0x00, 0x00};
    g_origCommPlayLine = reinterpret_cast<CommPlayLineFn>(
        InstallEntryDetour(fl::exe::kCommPlayLine, 7, kPlayLineBytes, reinterpret_cast<const void*>(&Hook_CommPlayLine)));
    g_origCommTickVoice = reinterpret_cast<CommTickVoiceFn>(
        InstallEntryDetour(fl::exe::kCommTickVoice, 6, kTickVoiceBytes, reinterpret_cast<const void*>(&Hook_CommTickVoice)));

    // 14-17. Common.dll exported physics & AI hooks (Singleplayer flight controls)
    if (fl::g_api.pCEEngine_SimCtrl)
    {
        const uint8_t kEngBytes[5] = {0x83, 0xEC, 0x14, 0x53, 0x55};
        g_origEngineSimCtrl = reinterpret_cast<SimCtrlFn>(
            InstallEntryDetour(reinterpret_cast<uintptr_t>(fl::g_api.pCEEngine_SimCtrl), 5, kEngBytes,
                               reinterpret_cast<const void*>(&Hook_CEEngineSimCtrl)));
    }
    if (fl::g_api.pCSteering_SimCtrl)
    {
        const uint8_t kSteerBytes[5] = {0x83, 0xEC, 0x24, 0x53, 0x56};
        g_origSteeringSimCtrl = reinterpret_cast<SimCtrlFn>(
            InstallEntryDetour(reinterpret_cast<uintptr_t>(fl::g_api.pCSteering_SimCtrl), 5, kSteerBytes,
                               reinterpret_cast<const void*>(&Hook_CSteeringSimCtrl)));
    }
    if (fl::g_api.pCStrafeEngine_SimCtrl)
    {
        const uint8_t kStrafeBytes[6] = {0x83, 0xEC, 0x24, 0x56, 0x8B, 0xF1};
        g_origStrafeSimCtrl = reinterpret_cast<SimCtrlFn>(
            InstallEntryDetour(reinterpret_cast<uintptr_t>(fl::g_api.pCStrafeEngine_SimCtrl), 6, kStrafeBytes,
                               reinterpret_cast<const void*>(&Hook_CStrafeSimCtrl)));
    }
    if (fl::g_api.pCEqObj_IsTargetable)
    {
        const uint8_t kTargetBytes[7] = {0xF6, 0x81, 0xA0, 0x00, 0x00, 0x00, 0x01};
        g_origIsTargetable = reinterpret_cast<IsTargetableFn>(
            InstallEntryDetour(reinterpret_cast<uintptr_t>(fl::g_api.pCEqObj_IsTargetable), 7, kTargetBytes,
                               reinterpret_cast<const void*>(&Hook_CEqObjIsTargetable)));
    }

    return true;
}

void UninstallAll()
{
    video_mode::Stop();
    overlay_ui::Shutdown();

    if (g_hookedWnd && g_origWndProc)
    {
        SetWindowLongPtrA(g_hookedWnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_origWndProc));
        g_hookedWnd = nullptr;
        g_origWndProc = nullptr;
    }

    if (g_resetSlot && g_origReset)
    {
        DWORD oldProt = 0;
        if (VirtualProtect(g_resetSlot, sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt))
        {
            *g_resetSlot = reinterpret_cast<void*>(g_origReset);
            DWORD dummy = 0;
            VirtualProtect(g_resetSlot, sizeof(void*), oldProt, &dummy);
        }
    }
    if (g_createDevSlot && g_origCreateDevice)
    {
        DWORD oldProt = 0;
        if (VirtualProtect(g_createDevSlot, sizeof(void*), PAGE_EXECUTE_READWRITE, &oldProt))
        {
            *g_createDevSlot = reinterpret_cast<void*>(g_origCreateDevice);
            DWORD dummy = 0;
            VirtualProtect(g_createDevSlot, sizeof(void*), oldProt, &dummy);
        }
    }

    for (auto it = g_patches.rbegin(); it != g_patches.rend(); ++it)
    {
        DWORD oldProt = 0;
        if (VirtualProtect(reinterpret_cast<void*>(it->Address), it->Original.size(), PAGE_EXECUTE_READWRITE, &oldProt))
        {
            std::memcpy(reinterpret_cast<void*>(it->Address), it->Original.data(), it->Original.size());
            DWORD dummy = 0;
            VirtualProtect(reinterpret_cast<void*>(it->Address), it->Original.size(), oldProt, &dummy);
        }
    }
    g_patches.clear();

    if (g_codePage)
    {
        VirtualFree(g_codePage, 0, MEM_RELEASE);
        g_codePage = nullptr;
        g_codeUsed = 0;
    }
}

} // namespace fl_hooks
