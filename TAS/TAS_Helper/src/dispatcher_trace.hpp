#pragma once
#include "stdafx.h"
#include "log.hpp"
#include "game_addresses.hpp"
#include "fpu_safe_hook.hpp"
#include "safe_read.hpp"
#include "shared_state.hpp"
#include "held_keys.hpp"

namespace dispatchertrace {

#pragma pack(push, 1)
struct Entry {
    uint32_t tick;
    uint32_t contextThis;
    uint32_t argument1;
    uint32_t argument2;
    uint32_t argument3;
    uint32_t argument4;
    uint8_t argument2Prefix[104];
    uint8_t playerPrevious[104];
    uint8_t playerCurrent[104];
    uint32_t argument2Readable;
    uint32_t playerReadable;
    uint32_t frameCount;
    float postTurn;
    float postDown;
    float postTilt;
    float postAux;
    float post48;
    uint32_t postFlags;
    uint32_t currentState;
    uint32_t fromState;
    uint32_t toState;
    uint32_t blendFlag;
    float blendElapsed;
    uint32_t flipped;
    uint32_t landingLanded;
    float landingU;
    float landingTurn;
    float landingTargetU;
    int32_t tumbleSeq;
    float tumbleU;
    uint32_t tumbleFlag;
    float stanceU;
    uint32_t stanceFlag;
    float downValue;
    uint32_t downFlag;
    float ollieU;
    uint32_t ollieFlag;
    float pushU;
    float pushFlag;
    int32_t pushSeq;
    float pushMorphSpeed;
    int32_t trickId;
    int32_t trickPreviousId;
    int32_t trickPhase;
    float trickU;
    float trickPhaseTarget;
    float trickCachedBreakpoint;
    uint32_t trickSwitch;
    /// Address of the animation's TrickState slot, and whether it passed the
    /// pointer sanity check. The slot is read even when currentState != 6.
    uint32_t trickSlot;
    uint32_t trickValid;
};
#pragma pack(pop)

inline SafetyHookMid g_hook{};
inline SafetyHookMid g_blendHook{};
inline SafetyHookMid g_requestHook{};
inline HANDLE g_file = INVALID_HANDLE_VALUE;
inline HANDLE g_blendFile = INVALID_HANDLE_VALUE;
inline HANDLE g_requestFile = INVALID_HANDLE_VALUE;
inline uint32_t g_tick = 0;
inline uint32_t g_blendTick = 0;
inline uint32_t g_requestTick = 0;
inline uint32_t g_tumbleTick = 0;
inline SafetyHookMid g_tumbleHook{};
inline HANDLE g_tumbleFile = INVALID_HANDLE_VALUE;
inline uint32_t g_downTick = 0;
inline SafetyHookMid g_downHook{};
inline HANDLE g_downFile = INVALID_HANDLE_VALUE;
inline uint32_t g_pushTick = 0;
inline SafetyHookMid g_pushHook{};
inline HANDLE g_pushFile = INVALID_HANDLE_VALUE;
inline uint32_t g_ctrlTick = 0;
inline SafetyHookMid g_ctrlHook{};
inline HANDLE g_ctrlFile = INVALID_HANDLE_VALUE;
inline TasSharedState* g_state = nullptr;

#pragma pack(push, 1)
struct BlendEntry {
    uint32_t tick;
    uint32_t frameCount;
    uint32_t contextThis;
    uint32_t currentState;
    uint32_t fromState;
    uint32_t toState;
    uint32_t blendFlag;
    float blendElapsed;
    uint32_t flipped;
    uint8_t pose[104];
};
#pragma pack(pop)

#pragma pack(push, 1)
struct RequestEntry {
    uint32_t tick;
    uint32_t frameCount;
    uint32_t anim;
    uint32_t request;
    uint32_t input;
    uint32_t desiredState;
    int32_t tumbleDirection;
    uint32_t currentState;
    uint32_t fromState;
    uint32_t toState;
    float blendElapsed;
    int32_t requestAt84;
};
#pragma pack(pop)

#pragma pack(push, 1)
struct TumbleEntry {
    uint32_t tick;
    uint32_t frameCount;
    uint32_t thisPtr;
    uint32_t stack1;
    uint32_t stack2;
    uint32_t stack3;
    int32_t stack1At84;
    int32_t stack2At84;
    int32_t stack3At84;
};
#pragma pack(pop)

#pragma pack(push, 1)
struct DownEntry {
    uint32_t tick;
    uint32_t frameCount;
    uint32_t thisPtr;
    uint32_t inputPtr;
    uint32_t playerPtr;
    float speed394;
    float speedReference;
    float inputAt0c;
    float inputAt14;
    uint32_t inputAt10;
    uint32_t param7;
    uint32_t param8;
    float downValue;
    uint32_t downFlag;
};
#pragma pack(pop)

#pragma pack(push, 1)
struct PushEntry {
    uint32_t tick;
    uint32_t frameCount;
    uint32_t thisPtr;
    uint32_t stack1;
    uint32_t stack2;
    float input64;
    float input68;
    uint32_t flipped;
};
#pragma pack(pop)

#pragma pack(push, 1)
struct ControllerEntry {
    uint32_t tick;
    uint32_t frameCount;
    uint32_t controller;
    uint32_t owner;
    uint32_t inputObject;
    uint32_t rigid;
    uint32_t animation;
    uint32_t vtable;
    uint32_t getAxes;
    float axisStep;
    float inputAxis1;
    float inputAxis2;
    float accum64;
    float accum68;
    int32_t targetTrickId;
    uint32_t inputFlags;
    /// Controller state at FUN_10095f40 entry (the switch value at +0x18).
    uint32_t controllerState;
    /// Word at input_object+0x10; FUN_100970d0 checks its low byte before
    /// adding 8 to a grab trick id.
    uint32_t inputObject10;
    /// Controller branch flags read by FUN_10095f40 case6/case7.
    uint32_t controller94;
    uint32_t inputObject08;
    /// Low byte returned by FUN_1009be20 for the player and rigid objects.
    uint32_t owner370;
    uint32_t rigid370;
};
#pragma pack(pop)

static void OnControllerUpdate(SafetyHookContext& ctx) {
    uint32_t a[4] = {};
    __try {
        auto* stack = reinterpret_cast<uint32_t*>((uintptr_t)ctx.esp);
        for (int i = 0; i < 4; ++i) a[i] = stack[i + 1];
    } __except (EXCEPTION_EXECUTE_HANDLER) { return; }
    const uint32_t inputObject = a[1];
    const uint32_t vtable = SafeRead32(inputObject);
    const uint32_t inputFlags = SafeRead32(inputObject + 4);
    // Only the human player's input object carries the real Alt/Trick state.
    // The AI controllers use another vtable (0xeadc90). inputFlags bit 16 is
    // Shift (key0, sharpen / air posture); it is the separately recorded
    // INPUT_SHIFT bit and must not be mistaken for grab. Alt/Trick is bit 24.
    if (vtable == 0x46d80c) {
        heldkeys::g_grabObserved = (uint8_t)((inputFlags >> 24) & 1);
    }
    if (g_ctrlFile == INVALID_HANDLE_VALUE) return;
    ControllerEntry e{};
    e.tick = g_ctrlTick++;
    e.frameCount = g_state ? g_state->frame_count : 0;
    e.controller = (uint32_t)ctx.ecx;
    e.owner = a[0]; e.inputObject = inputObject; e.rigid = a[2]; e.animation = a[3];
    e.vtable = vtable;
    e.getAxes = SafeRead32(e.vtable + 0x1c);
    SafeCopy(e.inputObject + 0x18, &e.axisStep, sizeof e.axisStep);
    SafeCopy(e.inputObject + 0x1c, &e.inputAxis1, sizeof e.inputAxis1);
    SafeCopy(e.inputObject + 0x20, &e.inputAxis2, sizeof e.inputAxis2);
    SafeCopy(e.controller + 0x64, &e.accum64, sizeof e.accum64);
    SafeCopy(e.controller + 0x68, &e.accum68, sizeof e.accum68);
    e.targetTrickId = (int32_t)SafeRead32(e.controller + 0x6c);
    e.inputFlags = inputFlags;
    e.controllerState = SafeRead32(e.controller + 0x18);
    e.inputObject10 = SafeRead32(e.inputObject + 0x10);
    e.controller94 = SafeRead32(e.controller + 0x94) & 0xff;
    e.inputObject08 = SafeRead32(e.inputObject + 0x8) & 0xff;
    e.owner370 = SafeRead32(e.owner + 0x370) & 0xff;
    e.rigid370 = SafeRead32(e.rigid + 0x370) & 0xff;
    DWORD written = 0;
    WriteFile(g_ctrlFile, &e, sizeof e, &written, nullptr);
}

static void OnPushEnter(SafetyHookContext& ctx) {
    if (g_pushFile == INVALID_HANDLE_VALUE) return;
    uint32_t a[2] = {};
    __try {
        auto* stack = reinterpret_cast<uint32_t*>((uintptr_t)ctx.esp);
        a[0] = stack[1]; a[1] = stack[2];
    } __except (EXCEPTION_EXECUTE_HANDLER) { return; }
    PushEntry e{};
    e.tick = g_pushTick++;
    e.frameCount = g_state ? g_state->frame_count : 0;
    e.thisPtr = (uint32_t)ctx.ecx;
    e.stack1 = a[0]; e.stack2 = a[1];
    SafeCopy(a[1] + 0x64, &e.input64, sizeof e.input64);
    SafeCopy(a[1] + 0x68, &e.input68, sizeof e.input68);
    e.flipped = SafeRead32(a[1] + 0x39) & 0xff;
    DWORD written = 0;
    WriteFile(g_pushFile, &e, sizeof e, &written, nullptr);
}

static void OnDownUpdate(SafetyHookContext& ctx) {
    if (g_downFile == INVALID_HANDLE_VALUE) return;
    uint32_t a[7] = {};
    __try {
        auto* stack = reinterpret_cast<uint32_t*>((uintptr_t)ctx.esp);
        for (int i = 0; i < 7; ++i) a[i] = stack[i + 1];
    } __except (EXCEPTION_EXECUTE_HANDLER) { return; }
    DownEntry e{};
    e.tick = g_downTick++;
    e.frameCount = g_state ? g_state->frame_count : 0;
    e.thisPtr = (uint32_t)ctx.ecx;
    e.inputPtr = a[1];
    e.playerPtr = a[3];
    SafeCopy(e.playerPtr + 0x394, &e.speed394, sizeof e.speed394);
    e.speedReference = 10.0f;
    SafeCopy(e.inputPtr + 0xc, &e.inputAt0c, sizeof e.inputAt0c);
    SafeCopy(e.inputPtr + 0x14, &e.inputAt14, sizeof e.inputAt14);
    e.inputAt10 = SafeRead32(e.inputPtr + 0x10) & 0xff;
    e.param7 = a[5]; e.param8 = a[6];
    SafeCopy(e.thisPtr + 8, &e.downValue, sizeof e.downValue);
    e.downFlag = SafeRead32(e.thisPtr + 4) & 0xff;
    DWORD written = 0;
    WriteFile(g_downFile, &e, sizeof e, &written, nullptr);
}

static void OnTumbleEnter(SafetyHookContext& ctx) {
    if (g_tumbleFile == INVALID_HANDLE_VALUE) return;
    uint32_t args[3] = {};
    __try {
        auto* stack = reinterpret_cast<uint32_t*>((uintptr_t)ctx.esp);
        args[0] = stack[1]; args[1] = stack[2]; args[2] = stack[3];
    } __except (EXCEPTION_EXECUTE_HANDLER) { return; }
    TumbleEntry e{};
    e.tick = g_tumbleTick++;
    e.frameCount = g_state ? g_state->frame_count : 0;
    e.thisPtr = (uint32_t)ctx.ecx;
    e.stack1 = args[0]; e.stack2 = args[1]; e.stack3 = args[2];
    e.stack1At84 = (int32_t)SafeRead32(args[0] + 0x84);
    e.stack2At84 = (int32_t)SafeRead32(args[1] + 0x84);
    e.stack3At84 = (int32_t)SafeRead32(args[2] + 0x84);
    DWORD written = 0;
    WriteFile(g_tumbleFile, &e, sizeof e, &written, nullptr);
}

static void OnAnimationRequest(SafetyHookContext& ctx) {
    if (g_requestFile == INVALID_HANDLE_VALUE) return;
    uint32_t args[4] = {};
    __try {
        auto* stack = reinterpret_cast<uint32_t*>((uintptr_t)ctx.esp);
        for (int i = 0; i < 4; ++i) args[i] = stack[i + 1];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    RequestEntry e{};
    e.tick = g_requestTick++;
    e.frameCount = g_state ? g_state->frame_count : 0;
    e.anim = (uint32_t)ctx.ecx;
    e.request = args[1];
    e.input = args[2];
    e.desiredState = SafeRead32(e.request + 0x18);
    e.requestAt84 = (int32_t)SafeRead32(e.request + 0x84);
    e.tumbleDirection = (int32_t)SafeRead32(e.input + 0x84);
    e.currentState = SafeRead32(e.anim + 0x1b0);
    e.fromState = SafeRead32(e.anim + 0x1b4);
    e.toState = SafeRead32(e.anim + 0x1b8);
    SafeCopy(e.anim + 0x1bc, &e.blendElapsed, sizeof e.blendElapsed);
    DWORD written = 0;
    WriteFile(g_requestFile, &e, sizeof e, &written, nullptr);
}

static void OnBlendPose(SafetyHookContext& ctx) {
    if (g_blendFile == INVALID_HANDLE_VALUE) return;
    const uint32_t anim = (uint32_t)ctx.ebp;
    const uint32_t outPose = SafeRead32((uint32_t)ctx.esp + 0x48);
    BlendEntry e{};
    e.tick = g_blendTick++;
    e.frameCount = g_state ? g_state->frame_count : 0;
    e.contextThis = anim;
    e.currentState = SafeRead32(anim + 0x1b0);
    e.fromState = SafeRead32(anim + 0x1b4);
    e.toState = SafeRead32(anim + 0x1b8);
    e.blendFlag = SafeRead32(anim + 0x1ac) & 0xff;
    SafeCopy(anim + 0x1bc, &e.blendElapsed, sizeof e.blendElapsed);
    e.flipped = SafeRead32(anim + 0x284) & 0xff;
    SafeCopy(outPose, e.pose, sizeof e.pose);
    DWORD written = 0;
    WriteFile(g_blendFile, &e, sizeof e, &written, nullptr);
}

static void OnEntry(SafetyHookContext& ctx) {
    if (g_file == INVALID_HANDLE_VALUE) return;
    uint32_t args[4] = {};
    __try {
        auto* stack = reinterpret_cast<uint32_t*>((uintptr_t)ctx.esp);
        args[0] = stack[1];
        args[1] = stack[2];
        args[2] = stack[3];
        args[3] = stack[4];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return;
    }
    Entry e{};
    e.tick = g_tick++;
    e.contextThis = (uint32_t)ctx.ecx;
    e.argument1 = args[0];
    e.argument2 = args[1];
    e.argument3 = args[2];
    e.argument4 = args[3];
    e.argument2Readable = SafeCopy(e.argument2, e.argument2Prefix, sizeof e.argument2Prefix);
    const uint32_t player = g_state ? g_state->player_ptr : 0;
    const bool a = e.argument4 >= 0x1AC &&
                   SafeCopy(e.argument4 - 0x1AC, e.playerPrevious, sizeof e.playerPrevious);
    const bool b = SafeCopy(player + 0x1AC, e.playerCurrent, sizeof e.playerCurrent);
    e.playerReadable = a && b;
    e.frameCount = g_state ? g_state->frame_count : 0;
    DWORD written = 0;
    WriteFile(g_file, &e, sizeof e, &written, nullptr);
}

static void OnAfterUpdate(SafetyHookContext& ctx) {
    if (g_file == INVALID_HANDLE_VALUE || !g_state || !g_state->player_ptr) return;
    const uint32_t player = g_state->player_ptr;
    Entry e{};
    e.tick = g_tick++;
    e.contextThis = (uint32_t)ctx.ebp;
    e.argument1 = SafeRead32(player + 0x114);
    // d8b6 loads [esp+0x54] after three pushes, so once Update returns its
    // out_pose pointer is at the restored stack's [esp+0x48].
    e.argument2 = SafeRead32((uint32_t)ctx.esp + 0x48);
    e.argument3 = SafeRead32(player + 0x110);
    e.argument4 = SafeRead32(player + 0x1AC);
    e.argument2Readable = SafeCopy(e.argument2, e.argument2Prefix, sizeof e.argument2Prefix);
    // Capture all evaluated info_skin points. Runtime array order follows the
    // bone-config info_skin declaration: 14=rfoot, 15=lfoot, 16=board_triangle
    // (NOT the .skn storage order, where indices 14..16 are spine1..3).
    const uint32_t anim = SafeRead32(player + 0xA8);
    const uint32_t skinPoints = SafeRead32(anim + 0xDC);
    const uint32_t pointArray = skinPoints >= 0x10000 ? SafeRead32(skinPoints + 0x34) : 0;
    bool a = pointArray >= 0x10000 &&
             SafeCopy(pointArray, e.playerPrevious, sizeof e.playerPrevious);
    const bool b = pointArray >= 0x10000 &&
                   SafeCopy(pointArray + sizeof e.playerPrevious,
                            e.playerCurrent, sizeof e.playerCurrent);
    e.playerReadable = a && b;
    {
        const uint32_t normState = SafeRead32(e.contextThis + 0x17c);
        if (normState >= 0x10000) {
            auto readFloat = [&](uint32_t offset) {
                float value = 0.0f;
                SafeCopy(normState + offset, &value, sizeof value);
                return value;
            };
            e.postTurn = readFloat(0x38);
            e.postDown = readFloat(0x3c);
            e.postTilt = readFloat(0x40);
            e.postAux = readFloat(0x44);
            e.post48 = readFloat(0x48);
            e.postFlags = SafeRead32(normState + 0x34) & 0xffff;
        }
    }
    e.currentState = SafeRead32(e.contextThis + 0x1b0);
    e.fromState = SafeRead32(e.contextThis + 0x1b4);
    e.toState = SafeRead32(e.contextThis + 0x1b8);
    e.blendFlag = SafeRead32(e.contextThis + 0x1ac) & 0xff;
    e.flipped = SafeRead32(e.contextThis + 0x284) & 0xff;
    SafeCopy(e.contextThis + 0x1bc, &e.blendElapsed, sizeof e.blendElapsed);
    if (e.currentState == 8) {
        const uint32_t landing = SafeRead32(e.contextThis + 0x178 + 8 * 4);
        if (landing >= 0x10000) {
            e.landingLanded = SafeRead32(landing + 4) & 0xff;
            SafeCopy(landing + 8, &e.landingU, sizeof e.landingU);
            SafeCopy(landing + 0xc, &e.landingTurn, sizeof e.landingTurn);
            SafeCopy(landing + 0x14, &e.landingTargetU, sizeof e.landingTargetU);
        }
    }
    if (e.currentState == 2) {
        const uint32_t tumble = SafeRead32(e.contextThis + 0x178 + 2 * 4);
        if (tumble >= 0x10000) {
            e.tumbleSeq = (int32_t)SafeRead32(tumble + 8);
            SafeCopy(tumble + 4, &e.tumbleU, sizeof e.tumbleU);
            e.tumbleFlag = SafeRead32(tumble + 0x14) & 0xff;
        }
    }
    if (e.currentState == 9) {
        const uint32_t stance = SafeRead32(e.contextThis + 0x178 + 9 * 4);
        if (stance >= 0x10000) {
            SafeCopy(stance + 4, &e.stanceU, sizeof e.stanceU);
            e.stanceFlag = SafeRead32(stance + 0x14) & 0xff;
        }
    }
    if (e.currentState == 3) {
        const uint32_t down = SafeRead32(e.contextThis + 0x178 + 3 * 4);
        if (down >= 0x10000) {
            SafeCopy(down + 8, &e.downValue, sizeof e.downValue);
            e.downFlag = SafeRead32(down + 4) & 0xff;
        }
    }
    if (e.currentState == 4) {
        const uint32_t ollie = SafeRead32(e.contextThis + 0x178 + 4 * 4);
        if (ollie >= 0x10000) {
            SafeCopy(ollie + 4, &e.ollieU, sizeof e.ollieU);
            e.ollieFlag = SafeRead32(ollie + 8) & 0xff;
        }
    }
    if (e.currentState == 5) {
        const uint32_t push = SafeRead32(e.contextThis + 0x178 + 5 * 4);
        if (push >= 0x10000) {
            SafeCopy(push + 4, &e.pushU, sizeof e.pushU);
            SafeCopy(push + 8, &e.pushFlag, sizeof e.pushFlag);
            e.pushSeq = (int32_t)SafeRead32(push + 0xc);
            SafeCopy(push + 0x10, &e.pushMorphSpeed, sizeof e.pushMorphSpeed);
        }
    }
    // Read the TrickState slot regardless of currentState. The original may
    // keep updating the leaving state during a blend or landing preparation.
    e.trickSlot = SafeRead32(e.contextThis + 0x178 + 6 * 4);
    if (e.trickSlot >= 0x10000) {
        e.trickValid = 1;
        const uint32_t trick = e.trickSlot;
        e.trickId = (int32_t)SafeRead32(trick + 0xc);
        e.trickPreviousId = (int32_t)SafeRead32(trick + 0x10);
        e.trickPhase = (int32_t)SafeRead32(trick + 0x14);
        SafeCopy(trick + 4, &e.trickU, sizeof e.trickU);
        SafeCopy(trick + 0x18, &e.trickPhaseTarget, sizeof e.trickPhaseTarget);
        SafeCopy(trick + 0x1c, &e.trickCachedBreakpoint, sizeof e.trickCachedBreakpoint);
        e.trickSwitch = SafeRead32(trick + 8) & 0xff;
    }
    e.frameCount = g_state ? g_state->frame_count : 0;
    DWORD written = 0;
    WriteFile(g_file, &e, sizeof e, &written, nullptr);
}

inline bool Install(GameAddresses& addr, TasSharedState* state) {
    if (!addr.sg) return false;
    g_state = state;
    // The recorder needs the human Alt/Trick flag whether or not a trace file
    // is requested, so this hook is unconditional.
    g_ctrlHook = CreateMidHook<OnControllerUpdate>((uint8_t*)addr.sg + 0x95F40);
    Log(std::format("Grab observer: controller hook {:p} = {}",
                    (void*)((uint8_t*)addr.sg + 0x95F40), (bool)g_ctrlHook));
    wchar_t path[1024] = {};
    if (GetEnvironmentVariableW(L"SSB_TAS_DISPATCH_TRACE", path, 1024) == 0) return true;
    g_file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_file == INVALID_HANDLE_VALUE) {
        Log(std::format("Dispatcher trace: cannot create file (error {})", GetLastError()));
        return true;
    }
    const char magic[8] = {'S', 'S', 'B', 'P', 'D', '0', '0', '1'};
    const uint32_t size = sizeof(Entry);
    DWORD ignored = 0;
    WriteFile(g_file, magic, 8, &ignored, nullptr);
    WriteFile(g_file, &size, 4, &ignored, nullptr);
    g_hook = CreateMidHook<OnAfterUpdate>((uint8_t*)addr.sg + 0x8D8C7);
    wchar_t blendPath[1024] = {};
    if (GetEnvironmentVariableW(L"SSB_TAS_BLEND_TRACE", blendPath, 1024) != 0) {
        g_blendFile = CreateFileW(blendPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (g_blendFile != INVALID_HANDLE_VALUE) {
            const char blendMagic[8] = {'S', 'S', 'B', 'B', 'L', 'D', '0', '1'};
            const uint32_t blendSize = sizeof(BlendEntry);
            WriteFile(g_blendFile, blendMagic, 8, &ignored, nullptr);
            WriteFile(g_blendFile, &blendSize, 4, &ignored, nullptr);
            // After the transition branch has written its Pose and advanced
            // blendElapsed, before the next state's virtual call.
            g_blendHook = CreateMidHook<OnBlendPose>((uint8_t*)addr.sg + 0x8D852);
            Log(std::format("Blend trace: hook {:p} = {}, record {}",
                            (void*)((uint8_t*)addr.sg + 0x8D852), (bool)g_blendHook,
                            sizeof(BlendEntry)));
        }
    }
    wchar_t requestPath[1024] = {};
    if (GetEnvironmentVariableW(L"SSB_TAS_REQUEST_TRACE", requestPath, 1024) != 0) {
        g_requestFile = CreateFileW(requestPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                    CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (g_requestFile != INVALID_HANDLE_VALUE) {
            const char requestMagic[8] = {'S', 'S', 'B', 'R', 'E', 'Q', '0', '1'};
            const uint32_t requestSize = sizeof(RequestEntry);
            WriteFile(g_requestFile, requestMagic, 8, &ignored, nullptr);
            WriteFile(g_requestFile, &requestSize, 12 - 8, &ignored, nullptr);
            g_requestHook = CreateMidHook<OnAnimationRequest>((uint8_t*)addr.sg + 0x8D770);
            Log(std::format("Request trace: hook {:p} = {}, record {}",
                            (void*)((uint8_t*)addr.sg + 0x8D770), (bool)g_requestHook,
                            sizeof(RequestEntry)));
        }
    }
    wchar_t tumblePath[1024] = {};
    if (GetEnvironmentVariableW(L"SSB_TAS_TUMBLE_TRACE", tumblePath, 1024) != 0) {
        g_tumbleFile = CreateFileW(tumblePath, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                   CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (g_tumbleFile != INVALID_HANDLE_VALUE) {
            const char magic[8] = {'S', 'S', 'B', 'T', 'U', 'M', '0', '1'};
            const uint32_t size = sizeof(TumbleEntry);
            WriteFile(g_tumbleFile, magic, 8, &ignored, nullptr);
            WriteFile(g_tumbleFile, &size, 4, &ignored, nullptr);
            g_tumbleHook = CreateMidHook<OnTumbleEnter>((uint8_t*)addr.sg + 0x8A020);
            Log(std::format("Tumble trace: hook {:p} = {}, record {}",
                            (void*)((uint8_t*)addr.sg + 0x8A020), (bool)g_tumbleHook,
                            sizeof(TumbleEntry)));
        }
    }
    wchar_t downPath[1024] = {};
    if (GetEnvironmentVariableW(L"SSB_TAS_DOWN_TRACE", downPath, 1024) != 0) {
        g_downFile = CreateFileW(downPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (g_downFile != INVALID_HANDLE_VALUE) {
            const char magic[8] = {'S', 'S', 'B', 'D', 'N', '0', '0', '1'};
            const uint32_t size = sizeof(DownEntry);
            WriteFile(g_downFile, magic, 8, &ignored, nullptr);
            WriteFile(g_downFile, &size, 4, &ignored, nullptr);
            g_downHook = CreateMidHook<OnDownUpdate>((uint8_t*)addr.sg + 0x8B000);
            Log(std::format("Down trace: hook {:p} = {}, record {}",
                            (void*)((uint8_t*)addr.sg + 0x8B000), (bool)g_downHook,
                            sizeof(DownEntry)));
        }
    }
    wchar_t pushPath[1024] = {};
    if (GetEnvironmentVariableW(L"SSB_TAS_PUSH_TRACE", pushPath, 1024) != 0) {
        g_pushFile = CreateFileW(pushPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (g_pushFile != INVALID_HANDLE_VALUE) {
            const char magic[8] = {'S', 'S', 'B', 'P', 'S', 'H', '0', '1'};
            const uint32_t size = sizeof(PushEntry);
            WriteFile(g_pushFile, magic, 8, &ignored, nullptr);
            WriteFile(g_pushFile, &size, 4, &ignored, nullptr);
            g_pushHook = CreateMidHook<OnPushEnter>((uint8_t*)addr.sg + 0x8B280);
            Log(std::format("Push trace: hook {:p} = {}, record {}",
                            (void*)((uint8_t*)addr.sg + 0x8B280), (bool)g_pushHook,
                            sizeof(PushEntry)));
        }
    }
    wchar_t ctrlPath[1024] = {};
    if (GetEnvironmentVariableW(L"SSB_TAS_CTRL_TRACE", ctrlPath, 1024) != 0) {
        g_ctrlFile = CreateFileW(ctrlPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (g_ctrlFile != INVALID_HANDLE_VALUE) {
            const char magic[8] = {'S', 'S', 'B', 'C', 'T', 'R', '0', '1'};
            const uint32_t size = sizeof(ControllerEntry);
            WriteFile(g_ctrlFile, magic, 8, &ignored, nullptr);
            WriteFile(g_ctrlFile, &size, 4, &ignored, nullptr);
            Log(std::format("Controller trace: enabled (record {})",
                            sizeof(ControllerEntry)));
        }
    }
    Log(std::format("Dispatcher trace: post-Update hook {:p} = {}, record {}", (void*)((uint8_t*)addr.sg + 0x8D8C7), (bool)g_hook, sizeof(Entry)));
    return true;
}

inline void Uninstall() {
    g_hook = {};
    g_blendHook = {};
    g_requestHook = {};
    g_tumbleHook = {};
    if (g_tumbleFile != INVALID_HANDLE_VALUE) {
        CloseHandle(g_tumbleFile);
        g_tumbleFile = INVALID_HANDLE_VALUE;
    }
    g_downHook = {};
    if (g_downFile != INVALID_HANDLE_VALUE) {
        CloseHandle(g_downFile);
        g_downFile = INVALID_HANDLE_VALUE;
    }
    g_pushHook = {};
    if (g_pushFile != INVALID_HANDLE_VALUE) {
        CloseHandle(g_pushFile);
        g_pushFile = INVALID_HANDLE_VALUE;
    }
    g_ctrlHook = {};
    if (g_ctrlFile != INVALID_HANDLE_VALUE) {
        CloseHandle(g_ctrlFile);
        g_ctrlFile = INVALID_HANDLE_VALUE;
    }
    if (g_requestFile != INVALID_HANDLE_VALUE) {
        CloseHandle(g_requestFile);
        g_requestFile = INVALID_HANDLE_VALUE;
    }
    if (g_blendFile != INVALID_HANDLE_VALUE) {
        CloseHandle(g_blendFile);
        g_blendFile = INVALID_HANDLE_VALUE;
    }
    if (g_file != INVALID_HANDLE_VALUE) {
        CloseHandle(g_file);
        g_file = INVALID_HANDLE_VALUE;
    }
    g_state = nullptr;
}

}
