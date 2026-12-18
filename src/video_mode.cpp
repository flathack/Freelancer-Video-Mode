#include "video_mode.h"
#include "fl_addresses.h"
#include "soundtrack.h"
#include "config.h"
#include "i18n.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace video_mode
{

namespace
{
    constexpr float kDegToRad           = 0.01745329252f;
    constexpr float kTwoPi              = 6.283185307f;
    constexpr int   kExitRevealWidth    = 108;
    constexpr int   kExitRevealHeight   = 90;
    constexpr DWORD kSpaceTickTimeoutMs = 250;

    constexpr int   kSpeeds[]    = {0, 100, 200, 300, 500, 1000, 1500, 2000, 3000, 4000, 5000};
    constexpr int   kRates[]     = {100, 75, 50, 25, 125, 150};
    constexpr int   kStrength[]  = {100, 75, 50, 25, 10, 0};
    constexpr int   kRange[]     = {100, 125, 150, 200, 300, 60, 75};
    constexpr int   kElevation[] = {12, 25, 45, 70, -30, -12, 0};
    constexpr int   kOrbit[]     = {0, 3, 6, 12, 24, -24, -12, -6, -3};
    constexpr float kResponse[]  = {7.f, 4.f, 2.f, 14.f, 0.f};

    UiState  g_ui;
    uint32_t g_uiVersion = 1;

    std::atomic<bool> g_active{false};
    bool g_steering       = false;
    bool g_revealExit     = false;
    bool g_camInit        = false;
    bool g_inFlight       = false;
    bool g_restoreCockpit = false;
    float g_phase         = 0.f;

    float g_rotation[4]   = {1.f, 0.f, 0.f, 0.f};
    float g_origMat[9]    = {};
    float g_origPos[3]    = {};
    fl::SpaceCamera* g_modifiedCam = nullptr;

    // Flight control state (Singleplayer only)
    std::atomic<void*>    g_subject{nullptr};
    std::atomic<unsigned> g_shipId{0};
    bool     g_disabledCollisions = false;
    bool     g_protectedByUs      = false;
    bool     g_startedCruise      = false;
    float    g_priorThrottle      = 0.f;

    // Active physics multipliers (read by Common.dll hooks across client/server threads)
    std::atomic<const void*> g_physSubject{nullptr};
    std::atomic<float>       g_physCruise{0.f};
    std::atomic<float>       g_physTurn{1.f};
    std::atomic<float>       g_physSide{1.f};
    std::atomic<float>       g_physVert{1.f};
    std::atomic<bool>        g_npcStealth{false};

    DWORD g_lastSpaceTick = 0;

    // Audio mute (read from audio thread)
    std::atomic<long> g_silentInstance{-1};

    // Ship lights saved state
    void* g_darkShip = nullptr;
    std::vector<unsigned short> g_litIds;

    // NPC watcher (safe against target destruction)
    fl::BaseWatcher g_focus;
    bool g_focusInit = false;
    unsigned g_previewTargetId = 0;

    // Quaternion math (matching REM exactly)
    void MatToQuat(const float M[9], float Q[4])
    {
        float Tr = M[0] + M[4] + M[8];
        if (Tr > 0.0f)
        {
            float S = std::sqrt(Tr + 1.0f) * 2.0f;
            Q[0] = 0.25f * S;
            Q[1] = (M[7] - M[5]) / S;
            Q[2] = (M[2] - M[6]) / S;
            Q[3] = (M[3] - M[1]) / S;
        }
        else if (M[0] > M[4] && M[0] > M[8])
        {
            float S = std::sqrt(1.0f + M[0] - M[4] - M[8]) * 2.0f;
            Q[0] = (M[7] - M[5]) / S;
            Q[1] = 0.25f * S;
            Q[2] = (M[1] + M[3]) / S;
            Q[3] = (M[2] + M[6]) / S;
        }
        else if (M[4] > M[8])
        {
            float S = std::sqrt(1.0f + M[4] - M[0] - M[8]) * 2.0f;
            Q[0] = (M[2] - M[6]) / S;
            Q[1] = (M[1] + M[3]) / S;
            Q[2] = 0.25f * S;
            Q[3] = (M[5] + M[7]) / S;
        }
        else
        {
            float S = std::sqrt(1.0f + M[8] - M[0] - M[4]) * 2.0f;
            Q[0] = (M[3] - M[1]) / S;
            Q[1] = (M[2] + M[6]) / S;
            Q[2] = (M[5] + M[7]) / S;
            Q[3] = 0.25f * S;
        }
    }

    void QuatToMat(const float Q[4], float M[9])
    {
        float W = Q[0], X = Q[1], Y = Q[2], Z = Q[3];
        M[0] = 1.f - 2.f * (Y * Y + Z * Z);
        M[1] = 2.f * (X * Y - Z * W);
        M[2] = 2.f * (X * Z + Y * W);
        M[3] = 2.f * (X * Y + Z * W);
        M[4] = 1.f - 2.f * (X * X + Z * Z);
        M[5] = 2.f * (Y * Z - X * W);
        M[6] = 2.f * (X * Z - Y * W);
        M[7] = 2.f * (Y * Z + X * W);
        M[8] = 1.f - 2.f * (X * X + Y * Y);
    }

    void Slerp(const float A[4], const float B0[4], float T, float Out[4])
    {
        float B[4] = {B0[0], B0[1], B0[2], B0[3]};
        float D = A[0] * B[0] + A[1] * B[1] + A[2] * B[2] + A[3] * B[3];
        if (D < 0.0f)
        {
            D = -D;
            for (float& v : B) v = -v;
        }
        if (D > 1.0f) D = 1.0f;
        float Wa = 1.0f - T, Wb = T;
        if (D < 0.9995f)
        {
            float Th = std::acos(D);
            float S  = std::sin(Th);
            if (S > 1e-6f)
            {
                Wa = std::sin((1.0f - T) * Th) / S;
                Wb = std::sin(T * Th) / S;
            }
        }
        float L = 0.0f;
        for (int k = 0; k < 4; ++k)
        {
            Out[k] = A[k] * Wa + B[k] * Wb;
            L += Out[k] * Out[k];
        }
        L = std::sqrt(L);
        float inv = (L > 1e-6f) ? (1.0f / L) : 1.0f;
        for (int k = 0; k < 4; ++k) Out[k] *= inv;
    }

    template <class T, size_t N>
    void StepIdx(int& idx, const T (&)[N], int dir)
    {
        idx = (idx + dir + static_cast<int>(N)) % static_cast<int>(N);
    }

    bool IsSinglePlayer()
    {
        return fl::g_api.SinglePlayer && fl::g_api.SinglePlayer();
    }

    unsigned ShipIdOf(const void* cobj)
    {
        if (!cobj) return 0;
        return *reinterpret_cast<const unsigned*>(reinterpret_cast<const char*>(cobj) + fl::exe::kCSimple_IdOffset);
    }

    unsigned OwnerPlayerOf(const void* cobj)
    {
        if (!cobj) return 0;
        return *reinterpret_cast<const unsigned*>(reinterpret_cast<const char*>(cobj) + fl::exe::kCSimple_OwnerPlayerOff);
    }

    void* BodyPtrOf(const void* cobj)
    {
        if (!cobj) return nullptr;
        return *reinterpret_cast<void* const*>(reinterpret_cast<const char*>(cobj) + fl::exe::kCObject_BodyPtrOffset);
    }

    bool IsShipClass(const void* cobj)
    {
        if (!cobj) return false;
        unsigned cls = *reinterpret_cast<const unsigned*>(reinterpret_cast<const char*>(cobj) + fl::exe::kCObject_ClassOffset);
        return (cls & fl::exe::kShipClassMask) == fl::exe::kShipClassMask;
    }

    void CenterVideoCursor()
    {
        int w = fl::GetSurfaceWidth();
        int h = fl::GetSurfaceHeight();
        if (w <= 0 || h <= 0) return;
        int cx = w / 2;
        int cy = h / 2;
        fl::SetSoftwareCursor(cx, cy);
        HWND wnd = fl::GetGameWindow();
        if (wnd && GetForegroundWindow() == wnd)
        {
            POINT pt{cx, cy};
            if (ClientToScreen(wnd, &pt))
                SetCursorPos(pt.x, pt.y);
        }
        fl::QueueMouseMoveEvent();
    }

    template <typename Visitor>
    void ForEachShipLight(void* ship, Visitor&& visit)
    {
        if (!ship || !fl::g_api.CEquipTraverser_Ctor || !fl::g_api.CEquipManager_Traverse ||
            !fl::g_api.CELightEquip_Cast)
            return;

        void* mgr = reinterpret_cast<char*>(ship) + fl::exe::kCEqObj_EquipMgrOffset;
        fl::EquipTraverser walk{};
        fl::g_api.CEquipTraverser_Ctor(&walk, 1);
        while (void* eq = fl::g_api.CEquipManager_Traverse(mgr, walk))
        {
            if (void* light = fl::g_api.CELightEquip_Cast(eq))
                visit(light);
        }
    }

    void UpdateLights(void* ship)
    {
        if (g_darkShip == ship) return;

        // Re-enable only the lights that were originally active on our previously darkened ship
        if (g_darkShip && fl::GetPlayerShipObject() == g_darkShip &&
            fl::g_api.CEquip_GetID && fl::g_api.CEquip_Activate)
        {
            ForEachShipLight(g_darkShip, [](void* light)
            {
                unsigned short id = fl::g_api.CEquip_GetID(light);
                if (std::find(g_litIds.begin(), g_litIds.end(), id) != g_litIds.end())
                    fl::g_api.CEquip_Activate(light, true);
            });
        }

        g_darkShip = ship;
        g_litIds.clear();
        if (!ship || !fl::g_api.CEquip_IsActive || !fl::g_api.CEquip_GetID || !fl::g_api.CEquip_Activate)
            return;

        ForEachShipLight(ship, [](void* light)
        {
            if (fl::g_api.CEquip_IsActive(light))
            {
                g_litIds.push_back(fl::g_api.CEquip_GetID(light));
                fl::g_api.CEquip_Activate(light, false);
            }
        });
    }

    const void* ValidNpcShip(void* objRW)
    {
        if (!objRW) return nullptr;
        void* obj = fl::ObjRW_CObject(objRW);
        if (!obj || !IsShipClass(obj)) return nullptr;
        if (obj == fl::GetPlayerShipObject()) return nullptr;
        if (OwnerPlayerOf(obj) != 0) return nullptr;
        if (fl::ObjRW_IsDying(objRW)) return nullptr;
        if (fl::g_api.CEqObj_IsCloaked && fl::g_api.CEqObj_IsCloaked(obj)) return nullptr;
        return obj;
    }

    void* SelectedNpcObjRW()
    {
        void* player = fl::GetPlayerShipObject();
        if (!player || !fl::g_api.CShip_GetTarget) return nullptr;
        void* target = fl::g_api.CShip_GetTarget(player);
        return ValidNpcShip(target) ? target : nullptr;
    }

    std::wstring ReadShipName(const void* ship, unsigned id)
    {
        if (ship && fl::g_api.CShip_GetName)
        {
            unsigned ids = fl::g_api.CShip_GetName(ship);
            if (ids)
            {
                wchar_t buf[128] = {};
                if (fl::GetIdsStringW(ids, buf, 127) > 0 && buf[0])
                    return buf;
            }
        }
        wchar_t fallback[32];
        std::swprintf(fallback, 32, L"NPC #%u", id);
        return fallback;
    }

    void SetGodMode(unsigned shipId, bool enable)
    {
        fl::g_api.RefreshServer();
        if (!fl::g_api.Server_SetInvincible || !IsSinglePlayer() || !shipId)
            return;

        if (enable)
        {
            // Never overwrite an already-invincible mission ship
            bool already = false, fromPlayers = false;
            float maxLoss = 1.0f;
            if (fl::g_api.Server_GetInvincible &&
                fl::g_api.Server_GetInvincible(shipId, already, fromPlayers, maxLoss) == 0 && already)
            {
                g_protectedByUs = false;
                return;
            }
            if (fl::g_api.Server_SetInvincible(shipId, true, false, 0.0f) == 0)
                g_protectedByUs = true;
        }
        else if (g_protectedByUs)
        {
            fl::g_api.Server_SetInvincible(shipId, false, false, 1.0f);
            g_protectedByUs = false;
        }
    }

    void ApplyPhysicsSettings()
    {
        void* subj = g_subject.load(std::memory_order_relaxed);
        if (!subj || !IsSinglePlayer())
        {
            g_physSubject.store(nullptr, std::memory_order_release);
            g_physCruise.store(0.f, std::memory_order_relaxed);
            g_physTurn.store(1.f, std::memory_order_relaxed);
            g_physSide.store(1.f, std::memory_order_relaxed);
            g_physVert.store(1.f, std::memory_order_relaxed);
            return;
        }
        g_physCruise.store(static_cast<float>(g_ui.Speed), std::memory_order_relaxed);
        g_physTurn.store(kRates[g_ui.Rate] * 0.01f, std::memory_order_relaxed);
        g_physSide.store(kStrength[g_ui.Side] * 0.01f, std::memory_order_relaxed);
        g_physVert.store(kStrength[g_ui.Vertical] * 0.01f, std::memory_order_relaxed);
        g_physSubject.store(subj, std::memory_order_release);

        if (g_ui.Speed > 0 && !fl::GetPlayerEngineCruiseActive())
        {
            if (!g_startedCruise)
                g_priorThrottle = fl::GetLastPlayerThrottle();
            g_startedCruise = true;
            fl::SetPlayerCruise(true);
        }
    }

    void SyncUiStrings()
    {
        const auto& S = i18n::Get(config::g_cfg.Language);
        wchar_t buf[64];

        if (g_ui.Speed > 0)
        {
            std::swprintf(buf, 64, L"%d m/s", g_ui.Speed);
            g_ui.SpeedText = buf;
        }
        else
        {
            g_ui.SpeedText = S.Auto;
        }

        std::swprintf(buf, 64, L"%d%%", kRates[g_ui.Rate]);
        g_ui.RateText = buf;
        std::swprintf(buf, 64, L"%d%%", kStrength[g_ui.Side]);
        g_ui.SideText = buf;
        std::swprintf(buf, 64, L"%d%%", kStrength[g_ui.Vertical]);
        g_ui.VerticalText = buf;
        std::swprintf(buf, 64, L"%d%%", kRange[g_ui.Distance]);
        g_ui.DistanceText = buf;
        std::swprintf(buf, 64, L"%d\u00B0", kElevation[g_ui.Height]);
        g_ui.HeightText = buf;

        if (kOrbit[g_ui.Spin] != 0)
        {
            std::swprintf(buf, 64, L"%d\u00B0/s", kOrbit[g_ui.Spin]);
            g_ui.SpinText = buf;
        }
        else
        {
            g_ui.SpinText = S.Off;
        }

        const wchar_t* views[4] = {S.ViewBehind, S.ViewRight, S.ViewFront, S.ViewLeft};
        g_ui.AngleText = views[g_ui.Angle % 4];

        const wchar_t* damps[5] = {S.DampNormal, S.DampSoft, S.DampCinematic, S.DampQuick, S.Off};
        g_ui.SmoothText = damps[g_ui.Smooth % 5];

        if (g_ui.PanelOpen && (g_ui.Tab == TabAudio || g_ui.PickerOpen))
        {
            const auto& tracks = soundtrack::Tracks();
            int count = static_cast<int>(tracks.size());
            int pages = std::max(1, (count + 7) / 8);
            if (g_ui.Page >= pages) g_ui.Page = 0;
            g_ui.SongTitle = (g_ui.Track > 0 && g_ui.Track <= count) ? tracks[g_ui.Track - 1].Label : S.SystemDefault;
            std::swprintf(buf, 64, L"%d / %d", g_ui.Page + 1, pages);
            g_ui.PagesText = buf;
        }
        else if (g_ui.Track == 0)
        {
            g_ui.SongTitle = S.SystemDefault;
            g_ui.PagesText = L"1 / 1";
        }

        ++g_uiVersion;
    }

    void UpdateNpcPreview()
    {
        void* target = (g_ui.Mode == NpcView && g_ui.PanelOpen && !g_active) ? SelectedNpcObjRW() : nullptr;
        unsigned id = target ? fl::ObjRW_GetID(target) : 0;
        if (id == g_previewTargetId) return;
        g_previewTargetId = id;
        if (target)
        {
            g_ui.TargetName = ReadShipName(fl::ObjRW_CObject(target), id);
            g_ui.NpcLost = false;
        }
        else
        {
            g_ui.TargetName.clear();
        }
        ++g_uiVersion;
    }

    void BeginShot()
    {
        if (g_ui.Mode == ChaseView && !g_ui.Natural && fl::IsFirstPersonCameraCurrent())
        {
            fl::SwitchSpaceCameraMode("third_person", fl::GetPlayerObjRW());
            g_restoreCockpit = true;
        }
        g_active.store(true, std::memory_order_release);
        g_camInit = false;
        g_phase = 0.f;
        CenterVideoCursor();
        ++g_uiVersion;
    }

    // Build ship-local chase/orbit orientation matrix (columns: right, up, back).
    // The camera looks along -Z, so +Z always points away from the subject.
    void ComputeChaseBasis(const void* shipObj, float dt, float outBasis[9])
    {
        float stepDt = std::clamp(dt, 0.f, 0.1f);
        g_phase = std::fmod(g_phase + kOrbit[g_ui.Spin] * kDegToRad * stepDt, kTwoPi);
        float yaw   = g_ui.Angle * 90.f * kDegToRad + g_phase;
        float pitch = kElevation[g_ui.Height] * kDegToRad;
        float s = std::sin(yaw), c = std::cos(yaw), u = std::sin(pitch), v = std::cos(pitch);

        const auto& M = *reinterpret_cast<const fl::Matrix3*>(
            reinterpret_cast<const char*>(shipObj) + fl::exe::kCObject_OrientOffset);
        for (int i = 0; i < 3; ++i)
        {
            float back = s * M.m[i][0] + c * M.m[i][2];
            outBasis[i * 3 + 0] = c * M.m[i][0] - s * M.m[i][2];
            outBasis[i * 3 + 1] = v * M.m[i][1] - u * back;
            outBasis[i * 3 + 2] = v * back + u * M.m[i][1];
        }
    }

    void ApplyCamera(fl::SpaceCamera* cam, float dt)
    {
        if (!g_active) return;
        void* playerRW = fl::GetPlayerObjRW();
        if (!playerRW || !cam || fl::IsDockingCameraCurrent() ||
            (cam != fl::GetTurretCamera() && cam != fl::GetThirdPersonCamera() && cam != fl::GetFirstPersonCamera()))
        {
            Stop();
            return;
        }
        if (g_ui.Natural) return;

        void* watchedRW = nullptr;
        if (g_ui.Mode == NpcView)
        {
            if (g_focus.Target)
                watchedRW = reinterpret_cast<char*>(const_cast<void*>(g_focus.Target)) - fl::exe::kObjRW_WatchableOffset;

            if (!ValidNpcShip(watchedRW))
            {
                Stop();
                g_ui.NpcLost = true;
                g_ui.PanelOpen = true;
                g_ui.Tab = TabCamera;
                SyncUiStrings();
                return;
            }
        }

        void* shipObj = (g_ui.Mode == NpcView) ? fl::ObjRW_CObject(watchedRW) : fl::ObjRW_CObject(playerRW);
        if (!shipObj)
        {
            Stop();
            return;
        }

        g_modifiedCam = cam;
        std::memcpy(g_origMat, cam->World, sizeof(g_origMat));
        std::memcpy(g_origPos, cam->WorldPos, sizeof(g_origPos));

        float targetQ[4];
        if (g_ui.Mode != PilotView)
        {
            float basis[9];
            ComputeChaseBasis(shipObj, dt, basis);
            MatToQuat(basis, targetQ);
        }
        else
        {
            MatToQuat(g_origMat, targetQ);
        }

        if (!g_camInit)
        {
            std::memcpy(g_rotation, targetQ, sizeof(g_rotation));
            g_camInit = true;
        }

        float prev[4];
        std::memcpy(prev, g_rotation, sizeof(prev));
        float resp = kResponse[g_ui.Smooth];
        float alpha = (resp > 0.f) ? (1.f - std::exp(-resp * std::max(dt, 0.f))) : 1.f;
        Slerp(prev, targetQ, alpha, g_rotation);
        QuatToMat(g_rotation, cam->World);

        fl::Vec3 center{};
        float radius = fl::g_api.CObject_GetPhysicalRadiusR
                           ? fl::g_api.CObject_GetPhysicalRadiusR(shipObj, center)
                           : 10.f;
        const fl::Vec3& p = fl::ObjRW_GetPosition((g_ui.Mode == NpcView) ? watchedRW : playerRW);
        float origin[3] = {p.x, p.y, p.z};

        // Positive offset moves the eye along -Z (just ahead of the ship hull in Pilot view);
        // negative offset pulls the eye back along +Z (behind the subject in Chase / NPC views).
        float offset = std::max(radius, 1.f) * 1.25f + 4.f;
        if (g_ui.Mode != PilotView)
            offset = -std::max(30.f, radius * 3.8f) * kRange[g_ui.Distance] * 0.01f;

        for (int i = 0; i < 3; ++i)
            cam->WorldPos[i] = origin[i] - cam->World[i * 3 + 2] * offset;
        cam->bViewDirty = 1;
    }
} // namespace

void Init()
{
    g_ui.ButtonVisible = config::g_cfg.ShowButton;
    g_ui.SinglePlayer  = IsSinglePlayer();
    if (!g_focusInit && fl::g_api.BaseWatcher_Ctor)
    {
        fl::g_api.BaseWatcher_Ctor(&g_focus);
        g_focusInit = true;
    }
    SyncUiStrings();
}

void Shutdown()
{
    Stop();
    if (g_focusInit && fl::g_api.BaseWatcher_Dtor)
    {
        fl::g_api.BaseWatcher_Set(&g_focus, nullptr);
        fl::g_api.BaseWatcher_Dtor(&g_focus);
        g_focusInit = false;
    }
}

void Stop()
{
    RestoreCamera();
    UpdateLights(nullptr);
    g_npcStealth.store(false, std::memory_order_release);
    g_silentInstance.store(-1, std::memory_order_relaxed);

    if (g_focusInit && g_focus.Target && fl::g_api.BaseWatcher_Set)
        fl::g_api.BaseWatcher_Set(&g_focus, nullptr);

    void* subj = g_subject.load(std::memory_order_relaxed);
    unsigned sid = g_shipId.load(std::memory_order_relaxed);
    if (subj)
    {
        g_physSubject.store(nullptr, std::memory_order_release);
        g_physCruise.store(0.f, std::memory_order_relaxed);
        g_physTurn.store(1.f, std::memory_order_relaxed);
        g_physSide.store(1.f, std::memory_order_relaxed);
        g_physVert.store(1.f, std::memory_order_relaxed);

        SetGodMode(sid, false);

        void* curShip = fl::GetPlayerShipObject();
        if (subj == curShip && sid == ShipIdOf(subj))
        {
            bool tradelane = fl::g_api.CShip_IsUsingTradelane && fl::g_api.CShip_IsUsingTradelane(subj);
            if (g_disabledCollisions && BodyPtrOf(subj) && !fl::IsDockingCameraCurrent() && !tradelane)
            {
                if (fl::g_api.CObject_EnableCollisionsR)
                    fl::g_api.CObject_EnableCollisionsR(subj, true);
            }
            if (g_startedCruise && fl::GetPlayerEngineCruiseActive() && !fl::IsDockingCameraCurrent() && !tradelane)
            {
                fl::SetPlayerCruise(false);
                fl::SetPlayerThrottle(g_priorThrottle);
            }
        }
        g_subject.store(nullptr, std::memory_order_release);
        g_shipId.store(0, std::memory_order_release);
        g_disabledCollisions = false;
        g_startedCruise      = false;
    }

    bool wasActive = g_active.exchange(false, std::memory_order_acq_rel);
    g_steering   = false;
    g_revealExit = false;
    g_camInit    = false;

    if (g_restoreCockpit)
    {
        g_restoreCockpit = false;
        fl::SetSpaceCameraPlayerPreference(0);
        if (fl::GetPlayerShipObject() && fl::GetActiveSpaceCamera() == fl::GetThirdPersonCamera())
            fl::SwitchSpaceCameraMode("first_person", nullptr);
    }

    if (wasActive)
        ++g_uiVersion;
}

void Start()
{
    if (g_active || !g_inFlight) return;
    void* ship = fl::GetPlayerShipObject();
    if (!ship) return;

    g_ui.HelpOpen = false;
    g_ui.PickerOpen = false;
    g_ui.NpcLost = false;

    if (g_ui.Mode == NpcView && !g_ui.Natural)
    {
        void* target = SelectedNpcObjRW();
        if (!target)
        {
            g_ui.PanelOpen = true;
            g_ui.Tab = TabCamera;
            SyncUiStrings();
            return;
        }
        if (g_focusInit && fl::g_api.BaseWatcher_Set)
        {
            const void* watchable = reinterpret_cast<const char*>(target) + fl::exe::kObjRW_WatchableOffset;
            fl::g_api.BaseWatcher_Set(&g_focus, watchable);
        }
    }

    if (IsSinglePlayer() && (g_ui.Speed || g_ui.Rate || g_ui.Side || g_ui.Vertical || g_ui.Ghost || g_ui.God || g_ui.Hidden))
    {
        unsigned sid = ShipIdOf(ship);
        g_subject.store(ship, std::memory_order_release);
        g_shipId.store(sid, std::memory_order_release);
        if (g_ui.God)
            SetGodMode(sid, true);
        if (g_ui.Hidden)
            g_npcStealth.store(true, std::memory_order_release);
        ApplyPhysicsSettings();
        if (g_ui.Ghost && BodyPtrOf(ship) && fl::g_api.PhySys_GetCollisionState &&
            fl::g_api.PhySys_GetCollisionState(ship) && fl::g_api.CObject_EnableCollisionsR)
        {
            fl::g_api.CObject_EnableCollisionsR(ship, false);
            g_disabledCollisions = true;
        }
    }

    BeginShot();
}

void QuickStart()
{
    if (g_active) Stop();
    else Start();
}

void ToggleButtonVisible()
{
    g_ui.ButtonVisible = !g_ui.ButtonVisible;
    if (!g_ui.ButtonVisible)
    {
        g_ui.PanelOpen  = false;
        g_ui.HelpOpen   = false;
        g_ui.PickerOpen = false;
    }
    ++g_uiVersion;
}

void OnRenderTick()
{
    if (!g_inFlight && !g_active) return;
    DWORD now = GetTickCount();
    if (!fl::GetPlayerShipObject() || (now - g_lastSpaceTick > kSpaceTickTimeoutMs))
    {
        if (g_active) Stop();
        g_inFlight = false;
    }
}

void OnSpaceFrame(float dt)
{
    g_lastSpaceTick = GetTickCount();
    fl::SpaceCamera* cam = fl::GetActiveSpaceCamera();
    void* playerShip     = fl::GetPlayerShipObject();
    bool validCam = cam && (cam == fl::GetFirstPersonCamera() ||
                            cam == fl::GetThirdPersonCamera() ||
                            cam == fl::GetTurretCamera());
    bool modalUp  = fl::NnMainButtonHasActivePanel() || fl::IsLetterboxVisible() || fl::IsDockingCameraCurrent();

    g_inFlight = (playerShip != nullptr) && validCam && (!modalUp || g_active);

    if (!playerShip || !validCam || fl::IsDockingCameraCurrent() || fl::IsLetterboxVisible())
    {
        if (g_active) Stop();
        g_inFlight = false;
    }

    bool sp = IsSinglePlayer();
    if (g_ui.SinglePlayer != sp)
    {
        g_ui.SinglePlayer = sp;
        if (!sp)
        {
            g_ui.Speed = g_ui.Rate = g_ui.Side = g_ui.Vertical = 0;
            g_ui.Ghost = g_ui.God = g_ui.Hidden = false;
        }
        SyncUiStrings();
    }

    void* subj = g_subject.load(std::memory_order_relaxed);
    unsigned sid = g_shipId.load(std::memory_order_relaxed);
    if (subj)
    {
        bool tradelane = fl::g_api.CShip_IsUsingTradelane && fl::g_api.CShip_IsUsingTradelane(subj);
        if (!sp || subj != playerShip || sid != ShipIdOf(subj) || tradelane || fl::IsDockingCameraCurrent())
        {
            Stop();
        }
        else if (g_ui.Ghost && BodyPtrOf(subj) && fl::g_api.PhySys_GetCollisionState &&
                 fl::g_api.PhySys_GetCollisionState(subj) && fl::g_api.CObject_EnableCollisionsR)
        {
            fl::g_api.CObject_EnableCollisionsR(subj, false);
            g_disabledCollisions = true;
        }
    }

    if (g_inFlight && !g_active)
        UpdateNpcPreview();

    UpdateLights((g_active && !g_ui.Lights) ? playerShip : nullptr);

    void* playerRW = (g_active && !g_ui.Sound) ? fl::GetPlayerObjRW() : nullptr;
    g_silentInstance.store(playerRW ? fl::ObjRW_GetIndex(playerRW) : -1, std::memory_order_relaxed);

    if (g_active)
    {
        // Guard against missed button-up after Alt+Tab
        if (g_steering && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0)
            g_steering = false;

        int mx = fl::GetCursorX();
        int my = fl::GetCursorY();
        bool reveal = !g_steering && mx >= 0 && my >= 0 && mx < kExitRevealWidth && my < kExitRevealHeight;
        if (reveal != g_revealExit)
        {
            g_revealExit = reveal;
            ++g_uiVersion;
        }
        ApplyCamera(cam, dt);
    }
    else
    {
        g_revealExit = false;
    }
}

void RestoreCamera()
{
    if (!g_modifiedCam) return;
    std::memcpy(g_modifiedCam->World, g_origMat, sizeof(g_origMat));
    std::memcpy(g_modifiedCam->WorldPos, g_origPos, sizeof(g_origPos));
    g_modifiedCam->bViewDirty = 1;
    g_modifiedCam = nullptr;
}

bool Recording()   { return g_active.load(std::memory_order_acquire); }
bool InFlight()    { return g_inFlight; }
bool KeepView()    { return g_active.load(std::memory_order_relaxed) && g_ui.Natural; }
bool ShowExit()    { return g_revealExit; }
bool MuteChatter() { return g_active.load(std::memory_order_relaxed) && !g_ui.Chatter; }

uint32_t SelectedScore()
{
    if (!g_active || g_ui.Track <= 0) return 0;
    const auto& tracks = soundtrack::Tracks();
    return (g_ui.Track <= static_cast<int>(tracks.size())) ? tracks[g_ui.Track - 1].Id : 0;
}

void SteeringButton(bool down)
{
    if (g_steering == down) return;
    g_steering = down;
    CenterVideoCursor();
}

bool HandleMouseWheel(int notches)
{
    if (!notches || !g_active || !IsSinglePlayer() || fl::IsDockingCameraCurrent())
        return false;
    void* pilot = fl::GetPlayerShipObject();
    if (!pilot) return false;
    if (fl::g_api.CShip_IsUsingTradelane && fl::g_api.CShip_IsUsingTradelane(pilot))
        return false;
    void* subj = g_subject.load(std::memory_order_relaxed);
    if (subj && subj != pilot)
        return false;

    int step = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? 1 :
               (GetAsyncKeyState(VK_CONTROL) & 0x8000) ? 250 : 25;
    int cur = g_ui.Speed ? g_ui.Speed : 300;
    g_ui.Speed = std::clamp(cur + std::clamp(notches, -5000, 5000) * step, 1, 5000);

    if (!subj)
    {
        g_subject.store(pilot, std::memory_order_release);
        g_shipId.store(ShipIdOf(pilot), std::memory_order_release);
    }
    ApplyPhysicsSettings();
    SyncUiStrings();
    return true;
}

bool ShouldMuteSoundSource(void* soundSource)
{
    long silent = g_silentInstance.load(std::memory_order_relaxed);
    if (silent == -1 || silent == 0 || !soundSource)
        return false;

    uintptr_t vtAddr = *reinterpret_cast<const uintptr_t*>(soundSource);
    if (vtAddr == fl::exe::kVtableThrusterSound)
    {
        void* shipRW = *reinterpret_cast<void* const*>(
            reinterpret_cast<const char*>(soundSource) + fl::exe::kThrusterSound_ShipOffset);
        return shipRW && fl::ObjRW_GetIndex(shipRW) == silent;
    }

    // Virtual slot kSoundSlotAttachHandle: FSoundSource::GetAttachHandle() -> -1 for 2D, engine instance id for 3D
    using GetAttachFn = long(FL_THISCALL*)(void*);
    void** vt = reinterpret_cast<void**>(vtAddr);
    long attach = reinterpret_cast<GetAttachFn>(vt[fl::exe::kSoundSlotAttachHandle])(soundSource);
    return attach == silent;
}

bool ShouldHideFromAI(const void* eqObj)
{
    if (!g_npcStealth.load(std::memory_order_acquire) || !eqObj)
        return false;
    void* subj = g_subject.load(std::memory_order_acquire);
    unsigned sid = g_shipId.load(std::memory_order_acquire);
    if (!subj || !sid) return false;
    // Hide ONLY the singleplayer server-side twin (same object ID, different pointer from client ship)
    return (eqObj != subj) && (ShipIdOf(eqObj) == sid);
}

float CruiseTargetSpeed(const void* ship)
{
    const void* subj = g_physSubject.load(std::memory_order_acquire);
    if (!subj || ship != subj) return 0.f;
    return g_physCruise.load(std::memory_order_relaxed);
}

float SteeringRateScale(const void* ship)
{
    const void* subj = g_physSubject.load(std::memory_order_acquire);
    if (!subj || ship != subj) return 1.f;
    return g_physTurn.load(std::memory_order_relaxed);
}

float StrafeForceScale(const void* ship, bool vertical)
{
    const void* subj = g_physSubject.load(std::memory_order_acquire);
    if (!subj || ship != subj) return 1.f;
    return vertical ? g_physVert.load(std::memory_order_relaxed) : g_physSide.load(std::memory_order_relaxed);
}

const UiState& GetUiState() { return g_ui; }
uint32_t GetUiVersion()     { return g_uiVersion; }

void OnAction(const char* action, int dir, int index)
{
    if (!action) return;
    if (std::strcmp(action, "stop") == 0)
    {
        Stop();
        return;
    }
    if (g_active || !fl::GetPlayerShipObject()) return;

    g_ui.NpcLost = false;

    if (std::strcmp(action, "start") == 0)
    {
        Start();
        return;
    }
    else if (std::strcmp(action, "panel") == 0)
    {
        g_ui.PanelOpen  = !g_ui.PanelOpen;
        g_ui.HelpOpen   = false;
        g_ui.PickerOpen = false;
    }
    else if (std::strcmp(action, "help") == 0)
    {
        g_ui.HelpOpen   = !g_ui.HelpOpen;
        g_ui.PickerOpen = false;
        g_ui.PanelOpen  = true;
    }
    else if (std::strcmp(action, "tab_camera") == 0) { g_ui.Tab = TabCamera; g_ui.PickerOpen = g_ui.HelpOpen = false; }
    else if (std::strcmp(action, "tab_audio") == 0)  { g_ui.Tab = TabAudio;  g_ui.PickerOpen = g_ui.HelpOpen = false; }
    else if (std::strcmp(action, "tab_flight") == 0) { g_ui.Tab = TabFlight; g_ui.PickerOpen = g_ui.HelpOpen = false; }
    else if (std::strcmp(action, "natural") == 0)    { g_ui.Natural = !g_ui.Natural; g_ui.Mode = PilotView; }
    else if (std::strcmp(action, "lights") == 0)     { g_ui.Lights = !g_ui.Lights; }
    else if (std::strcmp(action, "sound") == 0)      { g_ui.Sound = !g_ui.Sound; }
    else if (std::strcmp(action, "chatter") == 0)    { g_ui.Chatter = !g_ui.Chatter; }
    else if (std::strcmp(action, "picker") == 0)
    {
        g_ui.PickerOpen = !g_ui.PickerOpen;
        g_ui.Page = g_ui.Track ? (g_ui.Track - 1) / 8 : 0;
    }
    else if (std::strcmp(action, "page") == 0)
    {
        int pages = std::max(1, (static_cast<int>(soundtrack::Tracks().size()) + 7) / 8);
        g_ui.Page = (g_ui.Page + dir + pages) % pages;
    }
    else if (std::strcmp(action, "track_default") == 0)
    {
        g_ui.Track = 0;
        g_ui.PickerOpen = false;
    }
    else if (std::strcmp(action, "track") == 0)
    {
        int idx = g_ui.Page * 8 + index;
        if (idx >= 0 && idx < static_cast<int>(soundtrack::Tracks().size()))
            g_ui.Track = idx + 1;
        g_ui.PickerOpen = false;
    }
    else if (std::strcmp(action, "follow") == 0 && !g_ui.Natural)
    {
        g_ui.Mode = (g_ui.Mode + dir + ShotCount) % ShotCount;
    }
    else if (std::strcmp(action, "angle") == 0)     { g_ui.Angle = (g_ui.Angle + dir + 4) % 4; }
    else if (std::strcmp(action, "distance") == 0)  { StepIdx(g_ui.Distance, kRange, dir); }
    else if (std::strcmp(action, "height") == 0)    { StepIdx(g_ui.Height, kElevation, dir); }
    else if (std::strcmp(action, "spin") == 0)      { StepIdx(g_ui.Spin, kOrbit, dir); }
    else if (std::strcmp(action, "smoothing") == 0) { StepIdx(g_ui.Smooth, kResponse, dir); }
    else if (std::strcmp(action, "reset") == 0)
    {
        g_ui.Angle = g_ui.Distance = g_ui.Height = g_ui.Spin = g_ui.Smooth = 0;
        g_ui.Speed = g_ui.Rate = g_ui.Side = g_ui.Vertical = 0;
        g_ui.Mode = PilotView;
        g_ui.Ghost = g_ui.God = g_ui.Hidden = false;
        g_ui.Sound = g_ui.Lights = g_ui.Chatter = true;
        g_ui.Natural = false;
        g_ui.Track = g_ui.Page = 0;
    }
    else if (IsSinglePlayer())
    {
        if (std::strcmp(action, "speed") == 0)
        {
            auto first = std::begin(kSpeeds), last = std::end(kSpeeds);
            auto it = (dir > 0) ? std::upper_bound(first, last, g_ui.Speed)
                                : std::lower_bound(first, last, g_ui.Speed);
            g_ui.Speed = (dir > 0) ? (it == last ? 0 : *it)
                                   : *(it == first ? last - 1 : it - 1);
        }
        else if (std::strcmp(action, "rate") == 0)     { StepIdx(g_ui.Rate, kRates, dir); }
        else if (std::strcmp(action, "side") == 0)     { StepIdx(g_ui.Side, kStrength, dir); }
        else if (std::strcmp(action, "vertical") == 0) { StepIdx(g_ui.Vertical, kStrength, dir); }
        else if (std::strcmp(action, "hidden") == 0)   { g_ui.Hidden = !g_ui.Hidden; }
        else if (std::strcmp(action, "ghost") == 0)    { g_ui.Ghost  = !g_ui.Ghost; }
        else if (std::strcmp(action, "god") == 0)      { g_ui.God    = !g_ui.God; }
    }

    SyncUiStrings();
}

} // namespace video_mode
