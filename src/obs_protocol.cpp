#include "obs_protocol.h"

#include <cstdlib>
#include <cstring>
#include <random>

namespace obs_protocol
{

namespace
{
    std::string RandomBytes(size_t n)
    {
        static std::random_device rd;
        std::string out(n, '\0');
        for (char& c : out) c = static_cast<char>(rd() & 0xFFu);
        return out;
    }

    uint32_t Rotr(uint32_t v, unsigned n) { return (v >> n) | (v << (32u - n)); }

    // Position of the first character of the value, or npos.
    size_t FindValue(const std::string& json, const char* key)
    {
        std::string pattern = std::string("\"") + key + "\"";
        for (size_t at = json.find(pattern); at != std::string::npos; at = json.find(pattern, at + 1))
        {
            // An escaped quote in front means that this is text inside another string.
            if (at > 0 && json[at - 1] == '\\') continue;
            size_t p = json.find_first_not_of(" \t\r\n", at + pattern.size());
            if (p == std::string::npos || json[p] != ':') continue;
            return json.find_first_not_of(" \t\r\n", p + 1);
        }
        return std::string::npos;
    }

    void AppendUtf8(std::string& out, uint32_t cp)
    {
        if (cp < 0x80)
            out += static_cast<char>(cp);
        else if (cp < 0x800)
        {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
        else if (cp < 0x10000)
        {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
        else
        {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    bool Hex4(const std::string& s, size_t at, uint32_t& out)
    {
        if (at + 4 > s.size()) return false;
        std::string digits = s.substr(at, 4);
        char* end = nullptr;
        out = static_cast<uint32_t>(std::strtoul(digits.c_str(), &end, 16));
        return end == digits.c_str() + 4;
    }
}

std::string UpgradeRequest(const std::string& host, int port)
{
    return "GET / HTTP/1.1\r\n"
           "Host: " + host + ":" + std::to_string(port) + "\r\n"
           "Upgrade: websocket\r\n"
           "Connection: Upgrade\r\n"
           "Sec-WebSocket-Key: " + Base64(RandomBytes(16)) + "\r\n"
           "Sec-WebSocket-Version: 13\r\n"
           "Sec-WebSocket-Protocol: obswebsocket.json\r\n\r\n";
}

std::string MakeFrame(uint8_t opcode, const std::string& payload)
{
    std::string out;
    out += static_cast<char>(0x80 | opcode);
    size_t n = payload.size();
    if (n < 126)
        out += static_cast<char>(0x80 | n);
    else
    {
        bool wide = n > 0xFFFF;
        out += static_cast<char>(0x80 | (wide ? 127 : 126));
        for (int shift = wide ? 56 : 8; shift >= 0; shift -= 8)
            out += static_cast<char>((static_cast<uint64_t>(n) >> shift) & 0xFF);
    }
    std::string mask = RandomBytes(4);
    out += mask;
    for (size_t i = 0; i < n; ++i)
        out += static_cast<char>(payload[i] ^ mask[i & 3]);
    return out;
}

bool TakeFrame(std::string& buffer, Frame& out)
{
    auto byte = [&](size_t i) { return static_cast<uint8_t>(buffer[i]); };
    if (buffer.size() < 2) return false;
    uint64_t len = byte(1) & 0x7F;
    size_t   pos = 2;
    size_t   ext = (len == 126) ? 2 : (len == 127) ? 8 : 0;
    if (buffer.size() < pos + ext) return false;
    if (ext)
    {
        len = 0;
        for (size_t i = 0; i < ext; ++i) len = (len << 8) | byte(pos + i);
        pos += ext;
    }
    bool   masked  = (byte(1) & 0x80) != 0;
    size_t maskPos = pos;
    if (masked) pos += 4;
    if (buffer.size() < pos || buffer.size() - pos < len) return false;

    out.Final   = (byte(0) & 0x80) != 0;
    out.Opcode  = byte(0) & 0x0F;
    out.Payload = buffer.substr(pos, static_cast<size_t>(len));
    if (masked)
        for (size_t i = 0; i < out.Payload.size(); ++i)
            out.Payload[i] = static_cast<char>(out.Payload[i] ^ buffer[maskPos + (i & 3)]);
    buffer.erase(0, pos + static_cast<size_t>(len));
    return true;
}

uint16_t CloseCode(const std::string& payload)
{
    if (payload.size() < 2) return 0;
    return static_cast<uint16_t>((static_cast<uint8_t>(payload[0]) << 8) | static_cast<uint8_t>(payload[1]));
}

std::string Sha256(const std::string& data)
{
    static const uint32_t K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};

    std::string msg = data;
    msg += static_cast<char>(0x80);
    while (msg.size() % 64 != 56) msg += '\0';
    uint64_t bits = static_cast<uint64_t>(data.size()) * 8;
    for (int shift = 56; shift >= 0; shift -= 8) msg += static_cast<char>((bits >> shift) & 0xFF);

    for (size_t block = 0; block < msg.size(); block += 64)
    {
        uint32_t w[64];
        for (size_t i = 0; i < 16; ++i)
        {
            w[i] = 0;
            for (size_t b = 0; b < 4; ++b)
                w[i] = (w[i] << 8) | static_cast<uint8_t>(msg[block + i * 4 + b]);
        }
        for (int i = 16; i < 64; ++i)
        {
            uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t v[8];
        std::memcpy(v, h, sizeof(v));
        for (int i = 0; i < 64; ++i)
        {
            uint32_t s1 = Rotr(v[4], 6) ^ Rotr(v[4], 11) ^ Rotr(v[4], 25);
            uint32_t ch = (v[4] & v[5]) ^ (~v[4] & v[6]);
            uint32_t t1 = v[7] + s1 + ch + K[i] + w[i];
            uint32_t s0 = Rotr(v[0], 2) ^ Rotr(v[0], 13) ^ Rotr(v[0], 22);
            uint32_t mj = (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]);
            uint32_t t2 = s0 + mj;
            for (int k = 7; k > 0; --k) v[k] = v[k - 1];
            v[4] += t1;
            v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; ++i) h[i] += v[i];
    }

    std::string out;
    for (uint32_t word : h)
        for (int shift = 24; shift >= 0; shift -= 8) out += static_cast<char>((word >> shift) & 0xFF);
    return out;
}

std::string Base64(const std::string& data)
{
    static const char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t i = 0; i < data.size(); i += 3)
    {
        size_t   have = data.size() - i;
        uint32_t v = static_cast<uint32_t>(static_cast<uint8_t>(data[i])) << 16;
        if (have > 1) v |= static_cast<uint32_t>(static_cast<uint8_t>(data[i + 1])) << 8;
        if (have > 2) v |= static_cast<uint8_t>(data[i + 2]);
        out += kAlphabet[(v >> 18) & 63];
        out += kAlphabet[(v >> 12) & 63];
        out += have > 1 ? kAlphabet[(v >> 6) & 63] : '=';
        out += have > 2 ? kAlphabet[v & 63] : '=';
    }
    return out;
}

std::string AuthString(const std::string& password, const std::string& salt, const std::string& challenge)
{
    return Base64(Sha256(Base64(Sha256(password + salt)) + challenge));
}

std::string Identify(const std::string& auth)
{
    // eventSubscriptions 64 = Outputs (recording started / stopped)
    std::string out = "{\"op\":1,\"d\":{\"rpcVersion\":1,\"eventSubscriptions\":64";
    if (!auth.empty()) out += ",\"authentication\":\"" + auth + "\"";
    return out + "}}";
}

std::string Request(const std::string& type)
{
    return "{\"op\":6,\"d\":{\"requestType\":\"" + type + "\",\"requestId\":\"" + type + "\"}}";
}

bool JsonString(const std::string& json, const char* key, std::string& out)
{
    size_t p = FindValue(json, key);
    if (p == std::string::npos || json[p] != '"') return false;
    std::string text;
    for (++p; p < json.size(); ++p)
    {
        char c = json[p];
        if (c == '"')
        {
            out = std::move(text);
            return true;
        }
        if (c != '\\')
        {
            text += c;
            continue;
        }
        if (++p >= json.size()) return false;
        switch (json[p])
        {
        case 'n': text += '\n'; break;
        case 't': text += '\t'; break;
        case 'r': text += '\r'; break;
        case 'b': text += '\b'; break;
        case 'f': text += '\f'; break;
        case 'u':
        {
            uint32_t cp = 0, low = 0;
            if (!Hex4(json, p + 1, cp)) return false;
            p += 4;
            if (cp >= 0xD800 && cp < 0xDC00 && json.compare(p + 1, 2, "\\u") == 0 && Hex4(json, p + 3, low) &&
                low >= 0xDC00 && low < 0xE000)
            {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                p += 6;
            }
            AppendUtf8(text, cp);
            break;
        }
        default: text += json[p]; break; // \" \\ \/
        }
    }
    return false;
}

bool JsonBool(const std::string& json, const char* key, bool fallback)
{
    size_t p = FindValue(json, key);
    if (p == std::string::npos) return fallback;
    if (json.compare(p, 4, "true") == 0) return true;
    if (json.compare(p, 5, "false") == 0) return false;
    return fallback;
}

int JsonInt(const std::string& json, const char* key, int fallback)
{
    size_t p = FindValue(json, key);
    if (p == std::string::npos) return fallback;
    const char* start = json.c_str() + p;
    char* end = nullptr;
    long v = std::strtol(start, &end, 10);
    return end == start ? fallback : static_cast<int>(v);
}

} // namespace obs_protocol
