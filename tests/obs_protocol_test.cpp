// Host test for the OBS protocol code: g++ -std=c++17 -Isrc tests/obs_protocol_test.cpp src/obs_protocol.cpp
#include "obs_protocol.h"

#include <cstdio>

using namespace obs_protocol;

static int g_failed = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAILED line %d: %s\n", __LINE__, #x); ++g_failed; } } while (0)

static std::string Hex(const std::string& s)
{
    std::string out;
    char b[3];
    for (unsigned char c : s) { std::snprintf(b, 3, "%02x", c); out += b; }
    return out;
}

int main()
{
    CHECK(Hex(Sha256("")) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(Hex(Sha256("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(Hex(Sha256(std::string(1000000, 'a'))) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    CHECK(Base64("") == "" && Base64("f") == "Zg==" && Base64("fo") == "Zm8=" && Base64("foobar") == "Zm9vYmFy");
    // Example from the obs-websocket protocol documentation, computed with Python's hashlib.
    CHECK(AuthString("supersecretpassword", "lM1GncleQOaCu9lT1yeUZhFYnqhsLLP1G5lAGo3ixaI=",
                     "+IxH4CnCiqpX1rM9scsNynZzbOe4KhDeYcTNS3PDaeY=") == "1Ct943GAT+6YQUUX47Ia/ncufilbe6+oD6lY+5kaCu4=");

    // Frames of every length class survive a round trip, also when they arrive byte by byte
    for (size_t n : {0u, 1u, 125u, 126u, 65535u, 65536u, 70000u})
    {
        std::string payload(n, 'x'), wire = MakeFrame(OpText, payload) + MakeFrame(OpPing, "p"), buf;
        Frame f;
        size_t cut = wire.size() - 9;
        buf = wire.substr(0, cut);
        CHECK(!TakeFrame(buf, f) || n == 0 || cut >= wire.size() - 7);
        buf = wire;
        CHECK(TakeFrame(buf, f) && f.Opcode == OpText && f.Final && f.Payload == payload);
        CHECK(TakeFrame(buf, f) && f.Opcode == OpPing && f.Payload == "p" && buf.empty());
        CHECK(!TakeFrame(buf, f));
    }
    CHECK(CloseCode(std::string("\x0f\xa9", 2) + "bye") == 4009 && CloseCode("") == 0);

    std::string js = R"({"d":{"eventData":{"outputActive":false,"outputPath":"C:\\Vid \"op\":9\/\u00fc\ud83d\ude00.mkv","outputState":"X"},"eventIntent":64},"op":5})";
    std::string s;
    CHECK(JsonInt(js, "op", -1) == 5);
    CHECK(JsonString(js, "outputPath", s) && s == "C:\\Vid \"op\":9/\xc3\xbc\xf0\x9f\x98\x80.mkv");
    CHECK(!JsonBool(js, "outputActive", true) && JsonBool(js, "missing", true));
    CHECK(!JsonString(R"({"outputPath":null})", "outputPath", s));
    CHECK(!JsonString(R"({"a":"open)", "a", s) && !JsonString(R"({"a":"\u12)", "a", s));

    std::puts(g_failed ? "obs_protocol: FAILED" : "obs_protocol: ok");
    return g_failed != 0;
}
