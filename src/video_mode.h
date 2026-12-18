#pragma once

#include <cstdint>
#include <string>

namespace video_mode
{

enum ShotMode
{
    PilotView = 0,
    ChaseView = 1,
    NpcView   = 2,
    ShotCount = 3
};

enum TabId
{
    TabCamera = 0,
    TabAudio  = 1,
    TabFlight = 2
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
    std::wstring SongTitle;
    std::wstring PagesText;
};

void Init();
void Shutdown();

void OnSpaceFrame(float dt);
void OnRenderTick();
void RestoreCamera();
void Stop();
void Start();
void QuickStart();
void ToggleButtonVisible();

bool Recording();
bool InFlight();
bool KeepView();
bool ShowExit();
bool MuteChatter();
uint32_t SelectedScore();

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
void OnAction(const char* action, int dir = 1, int index = 0);

} // namespace video_mode
