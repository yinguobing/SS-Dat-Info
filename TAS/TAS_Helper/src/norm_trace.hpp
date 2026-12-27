#pragma once
#include "stdafx.h"
#include "log.hpp"
#include "fpu_safe_hook.hpp"
#include "safe_read.hpp"
#include "shared_state.hpp"

namespace normtrace {
#pragma pack(push, 1)
struct Entry {
    uint32_t tick;
    uint32_t thisPtr;
    uint32_t param2;
    uint32_t param3;
    uint32_t param4;
    uint32_t player;
    uint32_t param6;
    uint32_t param7;
    uint32_t param8;
    float player394;
    float player3A0;
    float player398;
    uint32_t player370;
    uint32_t auxObject;
    float auxDenominator;
    float param3At0c;
    uint32_t param3At10;
    float param3At14;
    uint32_t param4At38;
    uint32_t frameCount;
    uint32_t tickCount;
    float preTurn;
    float preDown;
    float preTilt;
    float preAux;
    float pre48;
    uint32_t preFlags;
};
#pragma pack(pop)

inline SafetyHookMid g_hook{};
inline HANDLE g_file = INVALID_HANDLE_VALUE;
inline uint32_t g_tick = 0;
inline TasSharedState* g_state = nullptr;

static float ReadF32(uint32_t address) {
    float value = 0.0f;
    return SafeCopy(address, &value, sizeof value) ? value : 0.0f;
}

static void OnNormUpdate(SafetyHookContext& ctx) {
    if (g_file == INVALID_HANDLE_VALUE) return;
    uint32_t args[7] = {};
    __try {
        auto* stack = reinterpret_cast<uint32_t*>((uintptr_t)ctx.esp);
        for (int i = 0; i < 7; ++i) args[i] = stack[i + 1];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    Entry e{};
    e.tick = g_tick++;
    e.thisPtr = (uint32_t)ctx.ecx;
    e.param2 = args[0];
    e.param3 = args[1];
    e.param4 = args[2];
    e.player = args[3];
    e.param6 = args[4];
    e.param7 = args[5];
    e.param8 = args[6];
    e.player394 = ReadF32(e.player + 0x394);
    e.player3A0 = ReadF32(e.player + 0x3A0);
    e.player398 = ReadF32(e.player + 0x398);
    e.player370 = SafeRead32(e.player + 0x370);
    e.auxObject = SafeRead32(e.player + 0x200);
    e.auxDenominator = e.auxObject >= 0x10000 ? ReadF32(e.auxObject + 0x58) : 0.0f;
    e.param3At0c = e.param3 >= 0x10000 ? ReadF32(e.param3 + 0x0c) : 0.0f;
    e.param3At10 = e.param3 >= 0x10000 ? SafeRead32(e.param3 + 0x10) : 0;
    e.param3At14 = e.param3 >= 0x10000 ? ReadF32(e.param3 + 0x14) : 0.0f;
    e.param4At38 = e.param4 >= 0x10000 ? SafeRead32(e.param4 + 0x38) : 0;
    e.frameCount = g_state ? g_state->frame_count : 0;
    e.tickCount = g_state ? g_state->tick_count : 0;
    e.preTurn = ReadF32(e.thisPtr + 0x38);
    e.preDown = ReadF32(e.thisPtr + 0x3c);
    e.preTilt = ReadF32(e.thisPtr + 0x40);
    e.preAux = ReadF32(e.thisPtr + 0x44);
    e.pre48 = ReadF32(e.thisPtr + 0x48);
    e.preFlags = SafeRead32(e.thisPtr + 0x34) & 0xffff;
    DWORD written = 0;
    WriteFile(g_file, &e, sizeof e, &written, nullptr);
}

inline bool Install(GameAddresses& addr, TasSharedState* state) {
    if (!addr.sg) return false;
    wchar_t path[1024] = {};
    if (GetEnvironmentVariableW(L"SSB_TAS_NORM_TRACE", path, 1024) == 0) return true;
    g_file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_file == INVALID_HANDLE_VALUE) {
        Log(std::format("Norm trace: cannot create file (error {})", GetLastError()));
        return true;
    }
    const char magic[8] = {'S', 'S', 'B', 'N', 'R', 'M', '0', '1'};
    const uint32_t size = sizeof(Entry);
    DWORD ignored = 0;
    WriteFile(g_file, magic, 8, &ignored, nullptr);
    WriteFile(g_file, &size, 4, &ignored, nullptr);
    g_hook = CreateMidHook<OnNormUpdate>((uint8_t*)addr.sg + 0x8AA10);
    g_state = state;
    Log(std::format("Norm trace: entry hook {:p} = {}, record {}",
                    (void*)((uint8_t*)addr.sg + 0x8AA10), (bool)g_hook, sizeof(Entry)));
    return true;
}

inline void Uninstall() {
    g_hook = {};
    g_state = nullptr;
    if (g_file != INVALID_HANDLE_VALUE) {
        CloseHandle(g_file);
        g_file = INVALID_HANDLE_VALUE;
    }
}
} // namespace normtrace
