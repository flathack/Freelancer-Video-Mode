#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "obs_client.h"
#include "config.h"
#include "obs_protocol.h"
#include "text_util.h"

#include <atomic>
#include <mutex>
#include <vector>

namespace obs_client
{

namespace
{
    constexpr DWORD    kRetryMs         = 3000;
    constexpr DWORD    kHandshakeMs     = 3000;
    constexpr size_t   kMaxMessage      = 1u << 20;
    constexpr uint16_t kCloseAuthFailed = 4009;

    // Shared with the network thread. Deliberately never freed: Windows ends that thread at an
    // arbitrary point on process exit, so no destructor may touch this afterwards.
    struct Shared
    {
        std::mutex               Lock;
        Settings                 Config;
        Status                   Info;
        std::vector<std::string> Requests; // request types waiting to be sent
        HANDLE                   Wake = nullptr;
        std::atomic<bool>        Enabled{false};
        std::atomic<unsigned>    Generation{0}; // new number = drop the connection, use new settings
        std::atomic<State>       StateNow{State::Off};
        std::atomic<unsigned>    Version{0};
    };

    Shared& S()
    {
        static Shared* s = new Shared;
        return *s;
    }

    template <typename Fn>
    void Update(Fn&& change)
    {
        std::lock_guard<std::mutex> lock(S().Lock);
        change(S().Info);
        S().Info.Version = ++S().Version;
        S().StateNow = S().Info.Current;
    }

    void SetState(State st)
    {
        if (S().StateNow != st)
            Update([&](Status& i) { i.Current = st; });
    }

    // -----------------------------------------------------------------------
    // One connection to OBS
    // -----------------------------------------------------------------------
    class Connection
    {
    public:
        ~Connection()
        {
            if (m_sock != INVALID_SOCKET) closesocket(m_sock);
            if (m_event != WSA_INVALID_EVENT) WSACloseEvent(m_event);
        }

        // Runs until the connection ends or its generation is outdated.
        // Returns the state to show while waiting for the next attempt.
        State Run(const Settings& cfg, unsigned generation)
        {
            m_generation = generation;
            m_password   = cfg.PasswordUtf8;
            if (!Connect(cfg) || !Upgrade(cfg)) return State::Connecting;

            DWORD started = GetTickCount();
            while (Current())
            {
                if (!ReadMessages()) break;
                if (m_identified) SendRequests();
                else if (GetTickCount() - started > kHandshakeMs) break;
                Wait(250);
            }
            return m_final;
        }

    private:
        SOCKET      m_sock  = INVALID_SOCKET;
        WSAEVENT    m_event = WSA_INVALID_EVENT;
        unsigned    m_generation = 0;
        bool        m_identified = false;
        State       m_final = State::Connecting;
        std::string m_password;
        std::string m_in;      // raw bytes from the socket
        std::string m_message; // collected fragments of the current text message

        bool Current() const { return S().Enabled && S().Generation == m_generation; }

        void Wait(DWORD ms)
        {
            HANDLE h[2] = {m_event, S().Wake};
            WaitForMultipleObjects(2, h, FALSE, ms);
        }

        bool Connect(const Settings& cfg)
        {
            addrinfo hints{};
            hints.ai_family   = AF_INET;
            hints.ai_socktype = SOCK_STREAM;
            addrinfo* res = nullptr;
            if (getaddrinfo(cfg.Host.c_str(), std::to_string(cfg.Port).c_str(), &hints, &res) != 0 || !res)
                return false;
            m_sock  = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
            m_event = WSACreateEvent();
            bool ok = m_sock != INVALID_SOCKET && m_event != WSA_INVALID_EVENT &&
                      WSAEventSelect(m_sock, m_event, FD_CONNECT | FD_READ | FD_CLOSE) == 0; // also non-blocking
            if (ok && connect(m_sock, res->ai_addr, static_cast<int>(res->ai_addrlen)) != 0)
                ok = WSAGetLastError() == WSAEWOULDBLOCK && WaitConnected();
            freeaddrinfo(res);
            if (!ok) return false;
            BOOL noDelay = TRUE;
            setsockopt(m_sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&noDelay), sizeof(noDelay));
            return true;
        }

        bool WaitConnected()
        {
            DWORD started = GetTickCount();
            while (Current() && GetTickCount() - started < kHandshakeMs)
            {
                fd_set writable, failed;
                FD_ZERO(&writable);
                FD_ZERO(&failed);
                FD_SET(m_sock, &writable);
                FD_SET(m_sock, &failed);
                timeval tv{0, 100000};
                int n = select(0, nullptr, &writable, &failed, &tv);
                if (n < 0 || FD_ISSET(m_sock, &failed)) return false;
                if (n > 0) return true;
            }
            return false;
        }

        bool SendAll(const std::string& data)
        {
            size_t sent = 0;
            DWORD started = GetTickCount();
            while (sent < data.size())
            {
                int n = send(m_sock, data.data() + sent, static_cast<int>(data.size() - sent), 0);
                if (n > 0)
                    sent += static_cast<size_t>(n);
                else if (WSAGetLastError() != WSAEWOULDBLOCK || GetTickCount() - started > kHandshakeMs)
                    return false;
                else
                    Sleep(5);
            }
            return true;
        }

        // Appends everything available to m_in. Returns false once the connection is gone.
        bool Receive()
        {
            WSAResetEvent(m_event);
            char buf[4096];
            for (;;)
            {
                int n = recv(m_sock, buf, sizeof(buf), 0);
                if (n > 0)
                {
                    m_in.append(buf, static_cast<size_t>(n));
                    if (m_in.size() > kMaxMessage) return false;
                    continue;
                }
                return n < 0 && WSAGetLastError() == WSAEWOULDBLOCK;
            }
        }

        bool Upgrade(const Settings& cfg)
        {
            if (!SendAll(obs_protocol::UpgradeRequest(cfg.Host, cfg.Port))) return false;
            DWORD started = GetTickCount();
            while (Current() && GetTickCount() - started < kHandshakeMs)
            {
                bool open = Receive();
                size_t end = m_in.find("\r\n\r\n");
                if (end != std::string::npos)
                {
                    bool ok = m_in.compare(0, 12, "HTTP/1.1 101") == 0;
                    m_in.erase(0, end + 4);
                    return ok;
                }
                if (!open) return false;
                Wait(100);
            }
            return false;
        }

        bool ReadMessages()
        {
            bool open = Receive();
            obs_protocol::Frame f;
            while (obs_protocol::TakeFrame(m_in, f))
            {
                switch (f.Opcode)
                {
                case obs_protocol::OpText:
                case obs_protocol::OpContinuation:
                    m_message += f.Payload;
                    if (m_message.size() > kMaxMessage) return false;
                    if (f.Final)
                    {
                        bool ok = OnMessage(m_message);
                        m_message.clear();
                        if (!ok) return false;
                    }
                    break;
                case obs_protocol::OpPing:
                    if (!SendAll(obs_protocol::MakeFrame(obs_protocol::OpPong, f.Payload))) return false;
                    break;
                case obs_protocol::OpClose:
                    if (obs_protocol::CloseCode(f.Payload) == kCloseAuthFailed)
                        m_final = State::BadPassword;
                    return false;
                default:
                    break;
                }
            }
            return open;
        }

        bool SendText(const std::string& json)
        {
            return SendAll(obs_protocol::MakeFrame(obs_protocol::OpText, json));
        }

        void SendRequests()
        {
            std::vector<std::string> todo;
            {
                std::lock_guard<std::mutex> lock(S().Lock);
                todo.swap(S().Requests);
            }
            for (const auto& type : todo)
                SendText(obs_protocol::Request(type));
        }

        bool OnMessage(const std::string& json)
        {
            using namespace obs_protocol;
            switch (JsonInt(json, "op", -1))
            {
            case 0: // Hello
            {
                std::string challenge, salt, auth;
                if (JsonString(json, "challenge", challenge) && JsonString(json, "salt", salt))
                {
                    if (m_password.empty())
                    {
                        m_final = State::NeedPassword;
                        return false;
                    }
                    auth = AuthString(m_password, salt, challenge);
                }
                return SendText(Identify(auth));
            }
            case 2: // Identified
                m_identified = true;
                return SendText(Request("GetRecordStatus"));
            case 5: // Event
                OnEvent(json);
                return true;
            case 7: // Response
                OnResponse(json);
                return true;
            default:
                return true;
            }
        }

        void OnEvent(const std::string& json)
        {
            using namespace obs_protocol;
            std::string type, state;
            if (!JsonString(json, "eventType", type) || type != "RecordStateChanged") return;
            JsonString(json, "outputState", state);
            if (state == "OBS_WEBSOCKET_OUTPUT_STARTED")
                SetState(State::Recording);
            else if (state == "OBS_WEBSOCKET_OUTPUT_STOPPING")
                SetState(State::Saving);
            else if (state == "OBS_WEBSOCKET_OUTPUT_STOPPED")
            {
                std::string path;
                JsonString(json, "outputPath", path);
                Update([&](Status& i)
                {
                    i.Current = State::Ready;
                    ++i.SavedCount;
                    i.SavedFile = text_util::FileName(text_util::ToWide(path, CP_UTF8));
                });
            }
        }

        void OnResponse(const std::string& json)
        {
            using namespace obs_protocol;
            std::string type;
            if (!JsonString(json, "requestType", type)) return;
            bool ok = JsonBool(json, "result", false);
            if (type == "GetRecordStatus")
                SetState(JsonBool(json, "outputActive", false) ? State::Recording : State::Ready);
            else if (type == "StartRecord" && !ok)
                Update([](Status& i) { ++i.StartFailures; });
        }
    };

    DWORD WINAPI NetworkThread(void*)
    {
        WSADATA wsa;
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return 0;
        for (;;)
        {
            if (!S().Enabled)
            {
                SetState(State::Off);
                WaitForSingleObject(S().Wake, INFINITE);
                continue;
            }
            unsigned generation = S().Generation;
            Settings cfg;
            {
                std::lock_guard<std::mutex> lock(S().Lock);
                cfg = S().Config;
                S().Requests.clear();
            }
            State after;
            {
                Connection c;
                after = c.Run(cfg, generation);
            }
            if (!S().Enabled || S().Generation != generation) continue;
            SetState(after);

            // A wrong password does not get better by retrying (and OBS would log every attempt).
            DWORD pause = (after == State::Connecting) ? kRetryMs : INFINITE;
            DWORD started = GetTickCount();
            while (S().Enabled && S().Generation == generation)
            {
                DWORD gone = GetTickCount() - started;
                if (pause != INFINITE && gone >= pause) break;
                WaitForSingleObject(S().Wake, pause == INFINITE ? INFINITE : pause - gone);
            }
        }
    }

    void Queue(const char* request)
    {
        State st = S().StateNow;
        if (st != State::Ready && st != State::Recording) return;
        {
            std::lock_guard<std::mutex> lock(S().Lock);
            S().Requests.emplace_back(request);
        }
        SetEvent(S().Wake);
    }
} // namespace

void Enable(const Settings& settings)
{
    Shared& s = S();
    {
        std::lock_guard<std::mutex> lock(s.Lock);
        s.Config = settings;
    }
    SetState(State::Connecting);
    ++s.Generation;
    s.Enabled = true;
    if (s.Wake)
    {
        SetEvent(s.Wake);
        return;
    }
    s.Wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (!s.Wake) return;
    config::PinModule();
    if (HANDLE t = CreateThread(nullptr, 0, &NetworkThread, nullptr, 0, nullptr))
        CloseHandle(t);
}

void Disable()
{
    S().Enabled = false;
    ++S().Generation;
    SetState(State::Off);
    if (S().Wake) SetEvent(S().Wake);
}

void StartRecord() { Queue("StartRecord"); }
void StopRecord()  { Queue("StopRecord"); }

Status GetStatus()
{
    std::lock_guard<std::mutex> lock(S().Lock);
    return S().Info;
}

State    GetState()   { return S().StateNow; }
unsigned GetVersion() { return S().Version; }

} // namespace obs_client
