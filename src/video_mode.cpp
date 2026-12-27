#include "video_mode.h"
#include "fl_addresses.h"
#include "camera_path.h"
#include "free_camera.h"
#include "path_store.h"
#include "rotation.h"
#include "soundtrack.h"
#include "config.h"
#include "i18n.h"
#include "obs_client.h"
#include "overlay_ui.h"
#include "screenshot.h"
#include "text_util.h"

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
    constexpr int   kSpaceTickMaxFrames = 3;
    constexpr int   kPhotoSettleFrames  = 3;    // until HUD, lights and camera have changed
    constexpr DWORD kObsStopTimeoutMs   = 500;
    constexpr DWORD kToastMs            = 4500;
    constexpr DWORD kObsStartWaitMs     = 3000; // a camera path waits this long for the recording to begin
    constexpr float kMultiplayerRange   = 2000.f;  // the own camera stays near the ship, it must not be a scout
    constexpr float kResumeRange        = 10000.f; // go on editing at the last point, if it is not further away
    constexpr float kEditorResponse     = 10.f;
    constexpr float kLevelSpeed         = 2.5f;    // rad/s, tilting back after flying over the ship
    constexpr DWORD kObsAbortMs         = 15000;   // no longer our recording after this time
    constexpr int   kGuideStepsPerPart  = 24;      // corners of the drawn path between two points
    constexpr int   kGuideStepsMax      = 600;

    constexpr int   kSpeeds[]    = {0, 100, 200, 300, 500, 1000, 1500, 2000, 3000, 4000, 5000};
    constexpr int   kRates[]     = {100, 75, 50, 25, 125, 150};
    constexpr int   kStrength[]  = {100, 75, 50, 25, 10, 0};
    constexpr int   kRange[]     = {100, 125, 150, 200, 300, 60, 75};
    constexpr int   kElevation[] = {12, 25, 45, 70, -30, -12, 0};
    constexpr int   kOrbit[]     = {0, 3, 6, 12, 24, -24, -12, -6, -3};
    constexpr int   kDurations[] = {3, 5, 8, 10, 15, 20, 30, 45, 60, 90, 120, 180, 300};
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

    // Free camera and camera path. Their poses are relative to a frame: the star system or the ship.
    bool g_editing = false; // points are being set, nothing is filmed
    free_camera::Camera g_freeCam;
    bool  g_freeLookAtShip = false;
    int   g_lookX = 0, g_lookY = 0; // mouse movement not used yet
    camera_path::Pose g_frame;
    bool  g_frameInit = false;
    path_store::Path   g_path;
    camera_path::Curve g_curve;
    unsigned g_pathSystem = 0;  // what is loaded: system, 0 = relative to the ship
    int      g_pathSlot   = -1; // -1 = nothing
    float    g_pathTime   = 0.f;
    DWORD    g_shotSince  = 0;
    float    g_aim[4] = {1.f, 0.f, 0.f, 0.f}; // looking at the ship, relative to the frame
    camera_path::Pose g_view;   // the last camera shown, to draw the path into the picture
    float    g_viewSlope  = 1.f; // half the picture width at a distance of 1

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
    int   g_framesSinceSpaceTick = 0;

    // Screenshots
    bool g_photo        = false; // short shot without HUD that ends itself after the picture
    int  g_photoFrames  = 0;
    bool g_captureFrame = false; // read back the current frame as soon as it is drawn
    int  g_photosSaved  = 0;     // not announced yet

    // OBS
    bool     g_obsBooted    = false;
    bool     g_obsStarted   = false; // the running recording was started by us
    bool     g_obsRuns      = false; // ... and OBS has confirmed it
    DWORD    g_obsAbortSince = 0;
    bool     g_obsAbort     = false; // stopped before OBS had begun: stop as soon as it reports the start
    bool     g_closing      = false; // user has stopped, waiting for OBS
    DWORD    g_closingSince = 0;
    unsigned g_obsVersion   = 0;
    unsigned g_obsFailures  = 0;
    unsigned g_obsSaved     = 0;

    // Short message, only visible while not filming
    std::wstring g_toast;
    bool         g_toastError = false;
    DWORD        g_toastSince = 0; // 0 = not shown yet

    // Audio mute (read from audio thread)
    std::atomic<long> g_silentInstance{-1};

    // Ship lights saved state
    void* g_darkShip = nullptr;
    std::vector<unsigned short> g_litIds;

    // NPC watcher (safe against target destruction)
    fl::BaseWatcher g_focus;
    bool g_focusInit = false;
    unsigned g_previewTargetId = 0;

    template <class T, size_t N>
    void StepIdx(int& idx, const T (&)[N], int dir)
    {
        idx = (idx + dir + static_cast<int>(N)) % static_cast<int>(N);
    }

    // Next or previous value of a rising list, also from a value between two entries
    template <size_t N>
    int StepSorted(const int (&list)[N], int value, int dir)
    {
        auto first = std::begin(list), last = std::end(list);
        if (dir > 0)
        {
            auto it = std::upper_bound(first, last, value);
            return it == last ? *first : *it;
        }
        auto it = std::lower_bound(first, last, value);
        return *(it == first ? last - 1 : it - 1);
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

    void ShowToast(std::wstring text, bool isError)
    {
        g_toast = std::move(text);
        g_toastError = isError;
        g_toastSince = 0;
    }

    void ConnectObs()
    {
        config::ReloadObs();
        obs_client::Settings s;
        s.Host = config::g_cfg.ObsHost;
        s.Port = config::g_cfg.ObsPort;
        s.PasswordUtf8 = text_util::ToUtf8(text_util::ToWide(config::g_cfg.ObsPassword, CP_ACP));
        obs_client::Enable(s);
    }

    const wchar_t* ObsStateText(obs_client::State st)
    {
        const auto& S = i18n::Get(config::g_cfg.Language);
        switch (st)
        {
        case obs_client::State::Connecting:   return S.ObsConnecting;
        case obs_client::State::NeedPassword: return S.ObsNeedPassword;
        case obs_client::State::BadPassword:  return S.ObsBadPassword;
        case obs_client::State::Ready:        return S.ObsReady;
        case obs_client::State::Recording:    return S.ObsRecording;
        case obs_client::State::Saving:       return S.ObsSaving;
        default:                              return S.ObsHint;
        }
    }

    void EndObsRecording()
    {
        if (!g_obsStarted) return;
        g_obsStarted = false;
        g_obsAbort = obs_client::GetState() != obs_client::State::Recording;
        g_obsAbortSince = GetTickCount();
        obs_client::StopRecord();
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

        g_ui.PathPoints = static_cast<int>(g_path.Points.size());
        g_ui.PathSoft   = g_path.Soft;
        g_ui.LookAtShip = g_ui.Mode == PathView ? g_path.LookAtShip : g_freeLookAtShip;
        if (g_ui.PathPoints > 0)
            std::swprintf(buf, 64, L"%d \u00B7 %d %ls", g_ui.PathSlot + 1, g_ui.PathPoints,
                          g_ui.PathPoints == 1 ? S.PathPoint : S.PathPoints);
        else
            std::swprintf(buf, 64, L"%d \u00B7 %ls", g_ui.PathSlot + 1, S.PathEmpty);
        g_ui.PathText = buf;
        std::swprintf(buf, 64, L"%d s", g_path.Seconds);
        g_ui.PathTimeText = buf;

        obs_client::State obs = obs_client::GetState();
        g_ui.ObsEnabled = config::g_cfg.ObsEnabled;
        g_ui.ObsGood    = obs == obs_client::State::Ready || obs == obs_client::State::Recording ||
                          obs == obs_client::State::Saving;
        g_ui.ObsText    = ObsStateText(obs);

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

    // The free camera and the path do not follow a ship like the other modes
    bool OwnCamera() { return !g_ui.Natural && (g_ui.Mode == FreeView || g_ui.Mode == PathView); }

    // A real shot, no screenshot and no setting of points
    bool Filming() { return g_active.load(std::memory_order_relaxed) && !g_photo && !g_editing; }

    void BeginShot()
    {
        if ((OwnCamera() || (g_ui.Mode == ChaseView && !g_ui.Natural)) && fl::IsFirstPersonCameraCurrent())
        {
            fl::SwitchSpaceCameraMode("third_person");
            g_restoreCockpit = true;
        }
        g_active.store(true, std::memory_order_release);
        g_camInit = false;
        g_phase = 0.f;
        g_frameInit = false;
        g_pathTime = 0.f;
        g_shotSince = GetTickCount();
        g_lookX = g_lookY = 0;
        g_ui.ConfirmDelete = false;
        if (!g_photo) CenterVideoCursor();
        ++g_uiVersion;
    }

    // NPC camera: remember the ship selected in the scanner. Opens the panel if there is none.
    bool PrepareNpcCamera()
    {
        if (g_ui.Mode != NpcView || g_ui.Natural) return true;
        void* target = SelectedNpcObjRW();
        if (!target)
        {
            g_ui.PanelOpen = true;
            g_ui.Tab = TabCamera;
            ShowToast(i18n::Get(config::g_cfg.Language).SelectNpc, true);
            SyncUiStrings();
            return false;
        }
        if (g_focusInit && fl::g_api.BaseWatcher_Set)
        {
            const void* watchable = reinterpret_cast<const char*>(target) + fl::exe::kObjRW_WatchableOffset;
            fl::g_api.BaseWatcher_Set(&g_focus, watchable);
        }
        return true;
    }

    void PollScreenshots()
    {
        const auto& S = i18n::Get(config::g_cfg.Language);
        screenshot::Result r;
        while (screenshot::PopResult(r))
        {
            if (!r.Ok)
            {
                ShowToast(S.ShotFailed, true);
                continue;
            }
            ++g_photosSaved;
            if (g_photosSaved == 1)
                ShowToast(std::wstring(S.ShotSaved) + r.FileName, false);
            else
                ShowToast(std::to_wstring(g_photosSaved) + S.ShotsSaved, false);
        }
    }

    void PollObs()
    {
        // The start we wanted to undo never came. A recording from now on was started by the user
        if (g_obsAbort && GetTickCount() - g_obsAbortSince > kObsAbortMs)
            g_obsAbort = false;
        if (!g_obsBooted)
        {
            // Not in Init(): that runs inside DllMain, where threads must not be started
            g_obsBooted = true;
            if (config::g_cfg.ObsEnabled) ConnectObs();
        }
        if (obs_client::GetVersion() == g_obsVersion) return;

        const auto& S = i18n::Get(config::g_cfg.Language);
        obs_client::Status st = obs_client::GetStatus();
        g_obsVersion = st.Version;
        if (g_obsAbort && st.Current == obs_client::State::Recording)
        {
            g_obsAbort = false;
            obs_client::StopRecord();
        }
        if (g_obsStarted && st.Current == obs_client::State::Recording)
        {
            g_obsRuns = true;
        }
        else if (g_obsStarted && g_obsRuns)
        {
            // Stopped in OBS, or OBS is gone. The next recording is none of our business
            g_obsStarted = false;
            if (st.Current == obs_client::State::Connecting)
            {
                if (g_active) Stop();
                ShowToast(S.ObsLost, true);
            }
        }
        if (st.StartFailures != g_obsFailures)
        {
            g_obsFailures = st.StartFailures;
            g_obsStarted = false;
            g_obsAbort = false;
            if (g_active) Stop();
            ShowToast(S.ObsStartFailed, true);
        }
        if (st.SavedCount != g_obsSaved)
        {
            g_obsSaved = st.SavedCount;
            ShowToast(std::wstring(S.ObsSaved) + st.SavedFile, false);
        }
        SyncUiStrings();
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

    camera_path::Pose ToWorld(const camera_path::Pose& local)
    {
        camera_path::Pose out;
        rotation::Rotate(g_frame.Rot, local.Pos, out.Pos);
        for (int k = 0; k < 3; ++k) out.Pos[k] += g_frame.Pos[k];
        rotation::Multiply(g_frame.Rot, local.Rot, out.Rot);
        return out;
    }

    camera_path::Pose ToLocal(const camera_path::Pose& world)
    {
        camera_path::Pose out;
        float back[4], way[3];
        rotation::Conjugate(g_frame.Rot, back);
        for (int k = 0; k < 3; ++k) way[k] = world.Pos[k] - g_frame.Pos[k];
        rotation::Rotate(back, way, out.Pos);
        rotation::Multiply(back, world.Rot, out.Rot);
        return out;
    }

    float DistanceTo(const camera_path::Pose& pose, const fl::Vec3& p)
    {
        float dx = pose.Pos[0] - p.x, dy = pose.Pos[1] - p.y, dz = pose.Pos[2] - p.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    }

    // The star system stands still, the ship takes the camera along (its turns as soft as set)
    void UpdateFrame(const void* shipObj, const fl::Vec3& shipPos, float dt)
    {
        if (!g_ui.AttachShip)
        {
            g_frame = camera_path::Pose{};
            return;
        }
        const auto& M = *reinterpret_cast<const fl::Matrix3*>(
            reinterpret_cast<const char*>(shipObj) + fl::exe::kCObject_OrientOffset);
        float rot[4];
        rotation::MatToQuat(&M.m[0][0], rot);
        float resp = g_frameInit ? kResponse[g_ui.Smooth] : 0.f;
        float alpha = resp > 0.f ? 1.f - std::exp(-resp * std::max(dt, 0.f)) : 1.f;
        rotation::Slerp(g_frame.Rot, rot, alpha, g_frame.Rot);
        g_frame.Pos[0] = shipPos.x;
        g_frame.Pos[1] = shipPos.y;
        g_frame.Pos[2] = shipPos.z;
        g_frameInit = true;
    }

    void RebuildCurve()
    {
        g_curve.Build(g_path.Points, g_path.LookAtShip);
    }

    void SavePath()
    {
        if (g_pathSlot < 0) return;
        if (!path_store::Save(g_pathSystem, g_pathSlot, g_path))
            ShowToast(i18n::Get(config::g_cfg.Language).PathNotSaved, true);
    }

    // Load the path that belongs to the current star system and the settings in the panel
    void SelectPath()
    {
        unsigned system = g_ui.AttachShip ? 0 : fl::GetPlayerSystem();
        int slot = (g_ui.AttachShip || system) ? g_ui.PathSlot : -1;
        if (system == g_pathSystem && slot == g_pathSlot) return;
        g_pathSystem = system;
        g_pathSlot   = slot;
        g_path = slot >= 0 ? path_store::Load(system, slot) : path_store::Path{};
        RebuildCurve();
        SyncUiStrings();
    }

    free_camera::Input ReadFreeCameraInput()
    {
        free_camera::Input in;
        in.LookRight = static_cast<float>(g_lookX);
        in.LookDown  = static_cast<float>(g_lookY);
        g_lookX = g_lookY = 0;
        if (GetForegroundWindow() != fl::GetGameWindow()) return in;
        auto axis = [](int plus, int minus)
        {
            return ((GetAsyncKeyState(plus) & 0x8000) ? 1.f : 0.f) - ((GetAsyncKeyState(minus) & 0x8000) ? 1.f : 0.f);
        };
        in.Forward = axis('W', 'S');
        in.Right   = axis('D', 'A');
        in.Up      = axis('E', 'Q');
        in.Roll    = axis(VK_RIGHT, VK_LEFT);
        in.Fast    = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        return in;
    }

    // The free camera begins at the last point when setting points, else at the game's camera
    void PlaceFreeCamera(const fl::Vec3& shipPos)
    {
        if (g_editing && !g_path.Points.empty())
        {
            const camera_path::Pose& last = g_path.Points.back();
            float range = IsSinglePlayer() ? kResumeRange : kMultiplayerRange;
            if (g_ui.AttachShip || DistanceTo(last, shipPos) <= range)
            {
                g_freeCam.Reset(last, false);
                return;
            }
        }
        camera_path::Pose game;
        std::memcpy(game.Pos, g_origPos, sizeof(game.Pos));
        rotation::MatToQuat(g_origMat, game.Rot);
        g_freeCam.Reset(ToLocal(game), !g_photo); // a screenshot shows exactly what the player sees
    }

    // Time of the path, waiting at the first point until OBS really records
    float AdvancePath(float dt)
    {
        float now = g_pathTime;
        bool waiting = g_obsStarted && obs_client::GetState() != obs_client::State::Recording &&
                       GetTickCount() - g_shotSince < kObsStartWaitMs;
        if (!waiting) g_pathTime += std::clamp(dt, 0.f, 0.1f);
        return std::min(now / static_cast<float>(g_path.Seconds), 1.f);
    }

    void ApplyOwnCamera(fl::SpaceCamera* cam, void* playerRW, float dt)
    {
        const void* shipObj = fl::ObjRW_CObject(playerRW);
        if (!shipObj)
        {
            Stop();
            return;
        }
        bool byHand = g_editing || g_ui.Mode == FreeView;
        if (!byHand && g_curve.Empty()) return; // a screenshot without any point: the game's camera

        g_modifiedCam = cam;
        std::memcpy(g_origMat, cam->World, sizeof(g_origMat));
        std::memcpy(g_origPos, cam->WorldPos, sizeof(g_origPos));

        const fl::Vec3 shipPos = fl::ObjRW_GetPosition(playerRW);
        UpdateFrame(shipObj, shipPos, dt);

        camera_path::Pose local;
        bool finished = false;
        if (byHand)
        {
            if (g_camInit)
                g_freeCam.Update(ReadFreeCameraInput(), dt, g_editing ? kEditorResponse : kResponse[g_ui.Smooth]);
            else
                PlaceFreeCamera(shipPos);
            local = g_freeCam.Get();
        }
        else
        {
            float t = AdvancePath(dt);
            local = g_curve.At(g_path.Soft ? camera_path::Ease(t) : t);
            finished = t >= 1.f;
        }

        camera_path::Pose world = ToWorld(local);
        float away = DistanceTo(world, shipPos);
        if (away > kMultiplayerRange && !IsSinglePlayer())
        {
            const float center[3] = {shipPos.x, shipPos.y, shipPos.z};
            for (int k = 0; k < 3; ++k)
                world.Pos[k] = center[k] + (world.Pos[k] - center[k]) * (kMultiplayerRange / away);
            if (byHand) g_freeCam.MoveTo(ToLocal(world).Pos);
        }
        if (g_ui.LookAtShip && !g_editing)
        {
            // Calculated relative to the frame, so that the horizon tilts along with the ship
            camera_path::Pose ship, here = ToLocal(world);
            ship.Pos[0] = shipPos.x;
            ship.Pos[1] = shipPos.y;
            ship.Pos[2] = shipPos.z;
            ship = ToLocal(ship);
            const float toShip[3] = {ship.Pos[0] - here.Pos[0], ship.Pos[1] - here.Pos[1], ship.Pos[2] - here.Pos[2]};
            const float up[3] = {0.f, 1.f, 0.f};
            if (!g_camInit && !rotation::LookAlong(toShip, up, g_aim))
                std::memcpy(g_aim, here.Rot, sizeof(g_aim));
            rotation::LookAlongSmooth(toShip, up, g_aim, kLevelSpeed * std::clamp(dt, 0.f, 0.1f), g_aim);
            rotation::Multiply(g_frame.Rot, g_aim, world.Rot);
            if (byHand) g_freeCam.Aim(g_aim);
        }
        g_camInit = true;

        rotation::QuatToMat(world.Rot, cam->World);
        std::memcpy(cam->WorldPos, world.Pos, sizeof(world.Pos));
        cam->bViewDirty = 1;
        g_view = world;
        g_viewSlope = std::tan(cam->HalfFovXDeg * kDegToRad);

        if (finished && g_ui.PathEndsVideo && !g_photo && !g_closing) RequestStop();
    }

    // Position in the picture of a pose given relative to the frame
    GuidePoint Project(const camera_path::Pose& local)
    {
        GuidePoint out;
        camera_path::Pose world = ToWorld(local);
        float back[4], way[3];
        rotation::Conjugate(g_view.Rot, back);
        for (int k = 0; k < 3; ++k) way[k] = world.Pos[k] - g_view.Pos[k];
        rotation::Rotate(back, way, way);
        float depth = -way[2];
        if (depth < 1.f || g_viewSlope < 1e-3f) return out;
        float w = static_cast<float>(fl::GetSurfaceWidth()), h = static_cast<float>(fl::GetSurfaceHeight());
        float pixels = w * 0.5f / (depth * g_viewSlope);
        out.X = w * 0.5f + way[0] * pixels;
        out.Y = h * 0.5f - way[1] * pixels;
        out.Visible = std::fabs(out.X) < 20000.f && std::fabs(out.Y) < 20000.f;
        return out;
    }

    // Camera path: refuse to start without points or, in multiplayer, far away from the own ship
    bool PreparePath()
    {
        if (g_ui.Mode != PathView || g_ui.Natural) return true;
        const auto& S = i18n::Get(config::g_cfg.Language);
        SelectPath();
        const wchar_t* problem = g_path.Points.empty() ? S.PathNeedsPoints : nullptr;
        if (!g_ui.AttachShip && !IsSinglePlayer())
        {
            const fl::Vec3& ship = fl::ObjRW_GetPosition(fl::GetPlayerObjRW());
            for (const camera_path::Pose& p : g_path.Points)
                if (DistanceTo(p, ship) > kMultiplayerRange) problem = S.PathTooFar;
        }
        if (!problem) return true;
        g_ui.PanelOpen = true;
        g_ui.Tab = TabCamera;
        ShowToast(problem, true);
        SyncUiStrings();
        return false;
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
        if (OwnCamera())
        {
            ApplyOwnCamera(cam, playerRW, dt);
            return;
        }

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
            rotation::MatToQuat(basis, targetQ);
        }
        else
        {
            rotation::MatToQuat(g_origMat, targetQ);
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
        rotation::Slerp(prev, targetQ, alpha, g_rotation);
        rotation::QuatToMat(g_rotation, cam->World);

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
    EndObsRecording();
    g_closing = false;
    g_photo   = false;
    g_editing = false;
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
            fl::SwitchSpaceCameraMode("first_person");
    }

    if (wasActive)
        ++g_uiVersion;
}

void RequestStop()
{
    if (!g_active) return;
    if (g_obsStarted && !g_closing)
    {
        EndObsRecording();
        g_closing = true;
        g_closingSince = GetTickCount();
        return;
    }
    Stop();
}

void TakeScreenshot()
{
    if (g_photo) return;
    if (g_active || !g_inFlight)
    {
        g_captureFrame = true; // while filming, on bases and in menus: the picture as it is
        return;
    }
    g_ui.NpcLost = false;
    if (!PrepareNpcCamera()) return;
    g_photo = true;
    g_photoFrames = 0;
    BeginShot();
}

static void StartShot(bool withObs)
{
    if (g_active || !g_inFlight) return;
    void* ship = fl::GetPlayerShipObject();
    if (!ship) return;

    g_ui.HelpOpen = false;
    g_ui.PickerOpen = false;
    g_ui.NpcLost = false;

    // Rather refuse than let somebody fly a whole scene that nobody records
    obs_client::State obs = obs_client::GetState();
    withObs = withObs && config::g_cfg.ObsEnabled;
    if (withObs && obs != obs_client::State::Ready && obs != obs_client::State::Recording)
    {
        g_ui.PanelOpen = true;
        g_ui.Tab = TabCapture;
        SyncUiStrings();
        ShowToast(ObsStateText(obs), true);
        return;
    }

    if (!PrepareNpcCamera() || !PreparePath()) return;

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

    g_obsAbort = false;
    if (withObs && obs == obs_client::State::Ready) // else already recording by hand
    {
        g_obsStarted = true;
        g_obsRuns = false;
        obs_client::StartRecord();
    }
}

void Start()
{
    StartShot(true);
}

void QuickStart()
{
    if (g_active) RequestStop();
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
    PollObs();
    PollScreenshots();
    DWORD now = GetTickCount();
    if (g_closing && (obs_client::GetState() != obs_client::State::Recording || now - g_closingSince > kObsStopTimeoutMs))
        Stop();

    if (!g_inFlight && !g_active) return;
    // Space state is over once several frames came without it. The time alone is not enough:
    // a single long frame (loading, shader compilation) must not end a running shot.
    ++g_framesSinceSpaceTick;
    bool leftSpace = g_framesSinceSpaceTick > kSpaceTickMaxFrames && now - g_lastSpaceTick > kSpaceTickTimeoutMs;
    if (!fl::GetPlayerShipObject() || leftSpace)
    {
        if (g_active) Stop();
        g_inFlight = false;
    }
}

void OnFrameDrawn(flvm_d3d8::IDirect3DDevice8* dev)
{
    if (!g_captureFrame) return;
    g_captureFrame = false;
    if (!screenshot::Capture(dev))
        ShowToast(i18n::Get(config::g_cfg.Language).ShotFailed, true);
    if (g_photo) Stop();
}

void OnSpaceFrame(float dt)
{
    g_lastSpaceTick = GetTickCount();
    g_framesSinceSpaceTick = 0;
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
    {
        UpdateNpcPreview();
        SelectPath();
    }

    UpdateLights((g_active && !g_ui.Lights) ? playerShip : nullptr);

    void* playerRW = (Filming() && !g_ui.Sound) ? fl::GetPlayerObjRW() : nullptr;
    g_silentInstance.store(playerRW ? fl::ObjRW_GetIndex(playerRW) : -1, std::memory_order_relaxed);

    if (g_active)
    {
        // Guard against missed button-up after Alt+Tab
        if (g_steering && !fl::IsPrimaryMouseButtonDown())
            g_steering = false;

        int mx = fl::GetCursorX();
        int my = fl::GetCursorY();
        float scale = overlay_ui::Scale();
        bool reveal = !g_steering && !g_photo && mx >= 0 && my >= 0 &&
                      static_cast<float>(mx) < kExitRevealWidth * scale && static_cast<float>(my) < kExitRevealHeight * scale;
        if (reveal != g_revealExit)
        {
            g_revealExit = reveal;
            ++g_uiVersion;
        }
        ApplyCamera(cam, dt);
        if (g_active && g_photo && ++g_photoFrames >= kPhotoSettleFrames)
            g_captureFrame = true;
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
bool MuteChatter() { return Filming() && !g_ui.Chatter; }

uint32_t SelectedScore()
{
    if (!Filming() || g_ui.Track <= 0) return 0;
    const auto& tracks = soundtrack::Tracks();
    return (g_ui.Track <= static_cast<int>(tracks.size())) ? tracks[g_ui.Track - 1].Id : 0;
}

bool FlownByHand()
{
    return g_active.load(std::memory_order_relaxed) && OwnCamera() && !g_photo && (g_editing || g_ui.Mode == FreeView);
}

void FreeCameraKey(unsigned vk)
{
    if (!g_editing) return;
    if (vk == VK_RETURN)
    {
        if (!g_camInit) return;
        if (g_path.Points.size() >= path_store::kMaxPoints) return;
        g_path.Points.push_back(g_freeCam.Get());
    }
    else if (vk == VK_BACK && !g_path.Points.empty())
    {
        g_path.Points.pop_back();
    }
    else
    {
        return;
    }
    RebuildCurve();
    SavePath();
    SyncUiStrings();
}

void ReadFreeCameraMouse()
{
    if (!FlownByHand()) return;
    // Freelancer adds up the movement in the position of its cursor. Take it from there and put
    // the cursor back, so that it never reaches a border and the ship is not steered.
    int cx = fl::GetSurfaceWidth() / 2;
    int cy = fl::GetSurfaceHeight() / 2;
    g_lookX += fl::GetCursorX() - cx;
    g_lookY += fl::GetCursorY() - cy;
    fl::SetSoftwareCursor(cx, cy);
}

void SteeringButton(bool down)
{
    if (g_steering == down || !Filming()) return;
    g_steering = down;
    CenterVideoCursor();
}

bool HandleMouseWheel(int notches)
{
    if (notches && FlownByHand())
    {
        g_freeCam.ChangeSpeed(notches);
        return true;
    }
    if (!notches || !Filming() || !IsSinglePlayer() || fl::IsDockingCameraCurrent())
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

bool GetToast(std::wstring& text, bool& isError)
{
    if (g_toast.empty() || (g_active && !g_editing)) return false; // never inside a shot
    DWORD now = GetTickCount();
    if (g_toastSince == 0) g_toastSince = now ? now : 1;
    if (now - g_toastSince > kToastMs)
    {
        g_toast.clear();
        g_photosSaved = 0;
        return false;
    }
    text = g_toast;
    isError = g_toastError;
    return true;
}

bool GetPathEditor(std::wstring& status, std::vector<GuidePoint>& curve, std::vector<GuidePoint>& points)
{
    curve.clear();
    points.clear();
    if (!g_editing || !g_camInit) return false;

    const auto& S = i18n::Get(config::g_cfg.Language);
    wchar_t buf[96];
    std::swprintf(buf, 96, L"%ls: %d%ls  \u00B7  %ls: %.0f m/s", S.PointsSet, static_cast<int>(g_path.Points.size()),
                  g_path.Points.size() >= path_store::kMaxPoints ? L" (max.)" : L"", S.CameraSpeed,
                  static_cast<double>(g_freeCam.Speed()));
    status = buf;

    for (const camera_path::Pose& p : g_path.Points) points.push_back(Project(p));
    if (points.size() > 1)
    {
        int steps = std::min(static_cast<int>(points.size() - 1) * kGuideStepsPerPart, kGuideStepsMax);
        for (int i = 0; i <= steps; ++i)
            curve.push_back(Project(g_curve.At(static_cast<float>(i) / static_cast<float>(steps))));
    }
    return true;
}

void OnAction(const char* action, int dir, int index)
{
    if (!action) return;
    if (std::strcmp(action, "stop") == 0)
    {
        RequestStop();
        return;
    }
    if (g_active || !fl::GetPlayerShipObject()) return;

    g_ui.NpcLost = false;
    bool deleteConfirmed = g_ui.ConfirmDelete;
    g_ui.ConfirmDelete = false;

    if (std::strcmp(action, "photo") == 0)
    {
        TakeScreenshot();
        return;
    }

    if (std::strcmp(action, "start") == 0)
    {
        Start();
        return;
    }
    else if (std::strcmp(action, "path_preview") == 0)
    {
        StartShot(false);
        return;
    }
    else if (std::strcmp(action, "path_edit") == 0)
    {
        if (!g_inFlight || !OwnCamera()) return;
        SelectPath();
        g_editing = true;
        BeginShot();
        return;
    }
    else if (std::strcmp(action, "path_delete") == 0)
    {
        g_ui.ConfirmDelete = !deleteConfirmed && !g_path.Points.empty();
        if (deleteConfirmed && g_pathSlot >= 0)
        {
            path_store::Delete(g_pathSystem, g_pathSlot);
            g_path = path_store::Path{};
            RebuildCurve();
        }
    }
    else if (std::strcmp(action, "path_slot") == 0)
    {
        g_ui.PathSlot = (g_ui.PathSlot + dir + path_store::kSlots) % path_store::kSlots;
        SelectPath();
    }
    else if (std::strcmp(action, "path_time") == 0)
    {
        g_path.Seconds = StepSorted(kDurations, g_path.Seconds, dir);
        SavePath();
    }
    else if (std::strcmp(action, "path_soft") == 0) { g_path.Soft = !g_path.Soft; SavePath(); }
    else if (std::strcmp(action, "path_end") == 0)  { g_ui.PathEndsVideo = !g_ui.PathEndsVideo; }
    else if (std::strcmp(action, "attach") == 0)
    {
        g_ui.AttachShip = !g_ui.AttachShip;
        SelectPath();
    }
    else if (std::strcmp(action, "look_at") == 0)
    {
        if (g_ui.Mode == PathView)
        {
            g_path.LookAtShip = !g_path.LookAtShip;
            RebuildCurve();
            SavePath();
        }
        else
        {
            g_freeLookAtShip = !g_freeLookAtShip;
        }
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
    else if (std::strcmp(action, "tab_capture") == 0) { g_ui.Tab = TabCapture; g_ui.PickerOpen = g_ui.HelpOpen = false; }
    else if (std::strcmp(action, "obs") == 0)
    {
        config::SaveObsEnabled(!config::g_cfg.ObsEnabled);
        if (config::g_cfg.ObsEnabled) ConnectObs();
        else obs_client::Disable();
    }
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
        g_ui.AttachShip = g_freeLookAtShip = false;
        g_ui.PathEndsVideo = true;
        g_ui.Track = g_ui.Page = 0;
    }
    else if (IsSinglePlayer())
    {
        if (std::strcmp(action, "speed") == 0)
        {
            g_ui.Speed = StepSorted(kSpeeds, g_ui.Speed, dir);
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
