#pragma once

#include "d3d8_mini.h"

#include <cstdint>
#include <string>
#include <vector>

namespace video_mode
{

enum ShotMode
{
    PilotView = 0,
    ChaseView = 1,
    NpcView   = 2,
    FreeView  = 3, // flown by hand
    PathView  = 4, // flies along the points set before
    ShotCount = 5
};

enum TabId
{
    TabCamera = 0,
    TabAudio  = 1,
    TabFlight = 2,
    TabCapture = 3
};

struct UiState
{
    bool ButtonVisible = true;
    bool PanelOpen     = false;
    bool HelpOpen      = false;
    bool PickerOpen    = false;
    TabId Tab          = TabCamera;

    bool SinglePlayer  = true;
    bool Natural       = false;
    int  Mode          = PilotView;
    int  Angle         = 0;
    int  Distance      = 0;
    int  Height        = 0;
    int  Spin          = 0;
    int  Smooth        = 0;
    bool Lights        = true;

    // Free camera and camera path
    int  PathSlot      = 0;     // every star system and the ship have several paths
    int  PathPoints    = 0;
    bool AttachShip    = false; // the camera moves along with the own ship
    bool LookAtShip    = false; // of the free camera or of the path, depending on the mode
    bool PathSoft      = true;  // soft start and stop
    bool PathEndsVideo = true;
    bool ConfirmDelete = false;

    bool Sound         = true;
    bool Chatter       = true;
    int  Track         = 0; // 0 = System default, 1..N = soundtrack::Tracks()[Track-1]
    int  Page          = 0;

    int  Speed         = 0; // 0 = Auto, else 1..5000 m/s
    int  Rate          = 0;
    int  Side          = 0;
    int  Vertical      = 0;
    bool Hidden        = false; // NPC stealth
    bool Ghost         = false;
    bool God           = false;

    // OBS connection as shown in the capture tab
    bool ObsEnabled    = false;
    bool ObsGood       = false;
    std::wstring ObsText;

    bool NpcLost       = false;
    std::wstring TargetName;

    // Formatted display strings
    std::wstring SpeedText;
    std::wstring RateText;
    std::wstring SideText;
    std::wstring VerticalText;
    std::wstring AngleText;
    std::wstring DistanceText;
    std::wstring HeightText;
    std::wstring SpinText;
    std::wstring SmoothText;
    std::wstring PathText;
    std::wstring PathTimeText;
    std::wstring SongTitle;
    std::wstring PagesText;
};

// One corner of the path preview on the screen
struct GuidePoint
{
    float X = 0.f, Y = 0.f; // pixels
    bool  Visible = false;  // in front of the camera
};

void Init();
void Shutdown();

void OnSpaceFrame(float dt);
void OnRenderTick();
void OnFrameDrawn(flvm_d3d8::IDirect3DDevice8* dev);
void RestoreCamera();
void Stop();        // immediately, for every reason outside the user's control
void RequestStop(); // by the user: keeps the HUD hidden until OBS has stopped recording
void Start();
void TakeScreenshot();
void QuickStart();
void ToggleButtonVisible();

bool Recording();
bool InFlight();
bool KeepView();
bool ShowExit();
bool MuteChatter();
uint32_t SelectedScore();

// Free camera: while it is flown by hand, keys and mouse belong to it instead of the ship
bool FlownByHand();
void FreeCameraKey(unsigned vk);
void ReadFreeCameraMouse(); // right after Freelancer has read the mouse

void SteeringButton(bool down);
bool HandleMouseWheel(int notches);
bool ShouldMuteSoundSource(void* soundSource);
bool ShouldHideFromAI(const void* eqObj);

float CruiseTargetSpeed(const void* ship);
float SteeringRateScale(const void* ship);
float StrafeForceScale(const void* ship, bool vertical);

// UI actions
const UiState& GetUiState();
uint32_t GetUiVersion();
bool GetToast(std::wstring& text, bool& isError); // false = nothing to show right now
bool GetPathEditor(std::wstring& status, std::vector<GuidePoint>& curve, std::vector<GuidePoint>& points);
void OnAction(const char* action, int dir = 1, int index = 0);

} // namespace video_mode
