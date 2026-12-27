#pragma once

#include <string>

// Small obs-websocket 5 client (built into OBS Studio 28 and newer). All networking happens on
// a background thread, every function here returns immediately.
namespace obs_client
{

enum class State
{
    Off,
    Connecting,    // not reachable (yet), retried every few seconds
    NeedPassword,  // OBS asks for a password but VideoMode.ini has none
    BadPassword,
    Ready,
    Recording,
    Saving         // recording stopped, OBS is still finishing the file
};

struct Status
{
    State        Current = State::Off;
    unsigned     Version = 0;      // changes with every update
    unsigned     StartFailures = 0; // counts refused StartRecord requests
    unsigned     SavedCount = 0;    // counts finished recordings
    std::wstring SavedFile;         // file name of the last finished recording
};

struct Settings
{
    std::string Host;
    int         Port = 4455;
    std::string PasswordUtf8;
};

void Enable(const Settings& settings); // also reconnects with changed settings
void Disable();                        // does not stop a running recording

void StartRecord();
void StopRecord();

Status   GetStatus();
State    GetState();
unsigned GetVersion();

} // namespace obs_client
