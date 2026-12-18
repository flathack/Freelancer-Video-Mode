#include "soundtrack.h"
#include "fl_addresses.h"
#include "config.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <unordered_set>

namespace soundtrack
{

namespace
{
    std::vector<Track> g_tracks;
    bool g_loaded = false;

    std::string Trim(const std::string& s)
    {
        size_t a = 0;
        while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
        size_t b = s.size();
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
        return s.substr(a, b - a);
    }

    std::string Lower(std::string s)
    {
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }

    std::wstring FormatLabel(const std::string& nick)
    {
        std::string base = nick;
        if (base.size() > 6 && Lower(base.substr(0, 6)) == "music_")
            base = base.substr(6);

        std::wstring out;
        bool capNext = true;
        for (char ch : base)
        {
            if (ch == '_' || ch == '-')
            {
                out.push_back(L' ');
                capNext = true;
            }
            else
            {
                unsigned char uc = static_cast<unsigned char>(ch);
                out.push_back(static_cast<wchar_t>(capNext ? std::toupper(uc) : std::tolower(uc)));
                capNext = false;
            }
        }
        return out;
    }

    void ParseMusicIni(const std::string& path, std::unordered_set<unsigned>& seen)
    {
        std::ifstream f(path);
        if (!f.is_open()) return;

        bool inSound = false;
        std::string nick, type, file;
        bool streamer = false;

        auto flush = [&]()
        {
            if (!inSound || nick.empty()) return;
            std::string lnick = Lower(nick);
            if (lnick == "music_null" || lnick.find("null") != std::string::npos) return;
            if (Lower(type) == "music" && (streamer || !file.empty()))
            {
                unsigned id = fl::g_api.CreateID ? fl::g_api.CreateID(nick.c_str()) : 0;
                if (id && seen.insert(id).second)
                {
                    Track t;
                    t.Id = id;
                    t.Nickname = nick;
                    t.Label = FormatLabel(nick);
                    g_tracks.push_back(std::move(t));
                }
            }
        };

        std::string line;
        bool firstLine = true;
        while (std::getline(f, line))
        {
            if (firstLine)
            {
                firstLine = false;
                // Strip optional UTF-8 BOM so line 1 "[Sound]" is never skipped
                if (line.size() >= 3 &&
                    static_cast<unsigned char>(line[0]) == 0xEF &&
                    static_cast<unsigned char>(line[1]) == 0xBB &&
                    static_cast<unsigned char>(line[2]) == 0xBF)
                {
                    line.erase(0, 3);
                }
            }
            size_t semi = line.find(';');
            if (semi != std::string::npos) line.resize(semi);
            line = Trim(line);
            if (line.empty()) continue;

            if (line.front() == '[' && line.back() == ']')
            {
                flush();
                std::string sec = Lower(Trim(line.substr(1, line.size() - 2)));
                inSound = (sec == "sound");
                nick.clear();
                type.clear();
                file.clear();
                streamer = false;
                continue;
            }

            if (!inSound) continue;
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = Lower(Trim(line.substr(0, eq)));
            std::string v = Trim(line.substr(eq + 1));
            if (k == "nickname") nick = v;
            else if (k == "type") type = v;
            else if (k == "file") file = v;
            else if (k == "streamer") streamer = (Lower(v) == "true" || v == "1");
        }
        flush();
    }
}

void LoadIfNeeded()
{
    if (g_loaded) return;
    g_loaded = true;

    std::unordered_set<unsigned> seen;

    // 1. Try Freelancer's configured [Freelancer] data path (inline char[0x104] at g_display.data_path.Text)
    const char* dataPathPtr = reinterpret_cast<const char*>(fl::exe::kDisplayDataPath);
    std::string exeDir = config::GetDllDirectory();

    if (dataPathPtr && dataPathPtr[0] != '\0')
    {
        size_t len = 0;
        while (len < 260 && dataPathPtr[len] != '\0') ++len;
        std::string dp(dataPathPtr, len);
        // Relative to EXE dir if not absolute (drive letter or UNC path)
        bool isAbsolute = dp.size() >= 2 && (dp[1] == ':' || (dp[0] == '\\' && dp[1] == '\\'));
        if (isAbsolute)
            ParseMusicIni(dp + "\\AUDIO\\music.ini", seen);
        else if (!exeDir.empty())
            ParseMusicIni(exeDir + "\\" + dp + "\\AUDIO\\music.ini", seen);
        else
            ParseMusicIni(dp + "\\AUDIO\\music.ini", seen);
    }

    // 2. Fallback to standard ..\DATA\AUDIO\music.ini
    if (g_tracks.empty())
    {
        if (!exeDir.empty())
            ParseMusicIni(exeDir + "\\..\\DATA\\AUDIO\\music.ini", seen);
        ParseMusicIni("..\\DATA\\AUDIO\\music.ini", seen);
    }

    std::sort(g_tracks.begin(), g_tracks.end(), [](const Track& a, const Track& b)
    {
        return a.Label < b.Label;
    });
}

const std::vector<Track>& Tracks()
{
    LoadIfNeeded();
    return g_tracks;
}

} // namespace soundtrack
