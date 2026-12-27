#pragma once

#include <cstdint>
#include <string>

// Pure text and byte handling for WebSocket (RFC 6455) and obs-websocket 5, free of any Windows
// API so that it can be tested on its own (tests/obs_protocol_test.cpp).
namespace obs_protocol
{

enum Opcode : uint8_t
{
    OpContinuation = 0x0,
    OpText         = 0x1,
    OpClose        = 0x8,
    OpPing         = 0x9,
    OpPong         = 0xA
};

struct Frame
{
    uint8_t     Opcode = 0;
    bool        Final  = true;
    std::string Payload;
};

std::string UpgradeRequest(const std::string& host, int port);
std::string MakeFrame(uint8_t opcode, const std::string& payload); // masked, as clients must send it
bool        TakeFrame(std::string& buffer, Frame& out);            // removes one complete frame from the front
uint16_t    CloseCode(const std::string& payload);

std::string Sha256(const std::string& data); // 32 raw bytes
std::string Base64(const std::string& data);
std::string AuthString(const std::string& password, const std::string& salt, const std::string& challenge);

std::string Identify(const std::string& auth);
std::string Request(const std::string& type);

// Look up the first "key": value in a JSON text. Quotes inside JSON strings are always escaped,
// so the pattern can only match real keys. Enough for the flat messages used here.
bool JsonString(const std::string& json, const char* key, std::string& out); // UTF-8
bool JsonBool(const std::string& json, const char* key, bool fallback);
int  JsonInt(const std::string& json, const char* key, int fallback);

} // namespace obs_protocol
