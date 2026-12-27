#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <format>
#include "log.hpp"
#include "shared_state.hpp"
#include "game_addresses.hpp"
#include "safe_read.hpp"

namespace ticktelemetry {

inline constexpr char kFileMagic[8] = {'S', 'S', 'B', 'T', 'E', 'L', '0', '1'};
inline constexpr uint32_t kFileVersion = 1;
inline constexpr uint32_t kAnimPrefixBytes = 0x300;
inline constexpr uint32_t kMorphPrefixBytes = 0x100;

inline constexpr uint32_t kFlagPlayerCom = 1u << 0;
inline constexpr uint32_t kFlagPlayerPreviousCom = 1u << 1;
inline constexpr uint32_t kFlagRigPointer = 1u << 2;
inline constexpr uint32_t kFlagRigPose = 1u << 3;
inline constexpr uint32_t kFlagRigVelocity = 1u << 4;
inline constexpr uint32_t kFlagRigPreviousCom = 1u << 5;
inline constexpr uint32_t kFlagRigBoardCopy = 1u << 6;
inline constexpr uint32_t kFlagRigBoardCopyOrigin = 1u << 7;
inline constexpr uint32_t kFlagAnimPointer = 1u << 8;
inline constexpr uint32_t kFlagAnimBoard = 1u << 9;
inline constexpr uint32_t kFlagAnimBoardOrigin = 1u << 10;
inline constexpr uint32_t kFlagAnimPrefix = 1u << 11;
inline constexpr uint32_t kFlagAnimState = 1u << 12;
inline constexpr uint32_t kFlagGripObjectPointer = 1u << 13;
inline constexpr uint32_t kFlagGripScale = 1u << 14;
inline constexpr uint32_t kFlagPoseFramePointer = 1u << 15;
inline constexpr uint32_t kFlagPoseFramePrefix = 1u << 16;
inline constexpr uint32_t kFlagPoseControllerPointer = 1u << 17;
inline constexpr uint32_t kFlagPoseControllerPrefix = 1u << 18;

inline constexpr uint32_t kPlayerRigPointer = 0x110;
inline constexpr uint32_t kPlayerPoseFramePointer = 0x114;
inline constexpr uint32_t kPlayerPoseControllerPointer = 0x118;
inline constexpr uint32_t kPlayerAnimPointer = 0xA8;
inline constexpr uint32_t kPlayerPreviousCom = 0x104;

inline constexpr uint32_t kRigBoardCopyMatrix = 0x1B4;
inline constexpr uint32_t kRigBoardCopyOrigin = 0x1D8;
inline constexpr uint32_t kRigGripObjectPointer = 0x1F4;
inline constexpr uint32_t kRigVelocity = 0x208;
inline constexpr uint32_t kRigComAndOrientation = 0x288;
inline constexpr uint32_t kRigOrientation = 0x294;
inline constexpr uint32_t kRigPreviousCom = 0x3B4;

inline constexpr uint32_t kAnimBoardMatrix = 0x1E4;
inline constexpr uint32_t kAnimBoardOrigin = 0x208;
inline constexpr uint32_t kAnimStateBlending = 0x1AC;
inline constexpr uint32_t kAnimStateCurrent = 0x1B0;
inline constexpr uint32_t kAnimStatePrevious = 0x1B4;
inline constexpr uint32_t kAnimStateTarget = 0x1B8;
inline constexpr uint32_t kAnimStateBlendElapsed = 0x1BC;
inline constexpr uint32_t kGripScale = 0x38;

#pragma pack(push, 1)
struct FileHeader {
    char magic[8];
    uint32_t version;
    uint32_t recordSize;
};

struct Record {
    uint32_t tick;
    uint32_t flags;
    uint32_t inputMask;
    uint32_t playerPointer;
    uint32_t rigPointer;
    uint32_t animPointer;
    uint32_t poseFramePointer;
    uint32_t poseControllerPointer;
    uint32_t gripObjectPointer;
    float playerCom[3];
    float playerPreviousCom[3];
    float rigCom[3];
    float rigPreviousCom[3];
    float rigVelocity[3];
    float rigOrientation[9];
    float rigBoardCopy[9];
    float rigBoardCopyOrigin[3];
    float animBoard[9];
    float animBoardOrigin[3];
    float gripScale;
    uint32_t animStateCurrent;
    uint32_t animStatePrevious;
    uint32_t animStateTarget;
    float animStateBlendElapsed;
    uint32_t animStateBlending;
    uint8_t animPrefix[kAnimPrefixBytes];
    uint8_t poseFramePrefix[kMorphPrefixBytes];
    uint8_t poseControllerPrefix[kMorphPrefixBytes];
};
#pragma pack(pop)

static_assert(sizeof(FileHeader) == 16);
static_assert(sizeof(Record) == 1532);

inline HANDLE g_file = INVALID_HANDLE_VALUE;
inline bool g_opened = false;
inline bool g_failed = false;
inline uint64_t g_recordsWritten = 0;

inline Record Capture(const TasSharedState* s, uint32_t tick, uint8_t inputMask) {
    Record record{};
    record.tick = tick;
    record.inputMask = inputMask;
    record.playerPointer = s->player_ptr;
    const uint32_t player = record.playerPointer;
    if (player < 0x10000) return record;

    if (SafeCopy(player + GameAddresses::PLAYER_X, record.playerCom, sizeof record.playerCom)) {
        record.flags |= kFlagPlayerCom;
    }
    if (SafeCopy(player + kPlayerPreviousCom, record.playerPreviousCom,
                 sizeof record.playerPreviousCom)) {
        record.flags |= kFlagPlayerPreviousCom;
    }

    record.rigPointer = SafeRead32(player + kPlayerRigPointer);
    const uint32_t rig = record.rigPointer;
    if (rig >= 0x10000) {
        record.flags |= kFlagRigPointer;
        if (SafeCopy(rig + kRigComAndOrientation, record.rigCom, sizeof record.rigCom) &&
            SafeCopy(rig + kRigOrientation, record.rigOrientation,
                     sizeof record.rigOrientation)) {
            record.flags |= kFlagRigPose;
        }
        if (SafeCopy(rig + kRigVelocity, record.rigVelocity, sizeof record.rigVelocity)) {
            record.flags |= kFlagRigVelocity;
        }
        if (SafeCopy(rig + kRigPreviousCom, record.rigPreviousCom,
                     sizeof record.rigPreviousCom)) {
            record.flags |= kFlagRigPreviousCom;
        }
        if (SafeCopy(rig + kRigBoardCopyMatrix, record.rigBoardCopy,
                     sizeof record.rigBoardCopy)) {
            record.flags |= kFlagRigBoardCopy;
        }
        if (SafeCopy(rig + kRigBoardCopyOrigin, record.rigBoardCopyOrigin,
                     sizeof record.rigBoardCopyOrigin)) {
            record.flags |= kFlagRigBoardCopyOrigin;
        }
        record.gripObjectPointer = SafeRead32(rig + kRigGripObjectPointer);
        if (record.gripObjectPointer >= 0x10000) {
            record.flags |= kFlagGripObjectPointer;
            if (SafeCopy(record.gripObjectPointer + kGripScale, &record.gripScale,
                         sizeof record.gripScale)) {
                record.flags |= kFlagGripScale;
            }
        }
    }

    record.animPointer = SafeRead32(player + kPlayerAnimPointer);
    const uint32_t anim = record.animPointer;
    if (anim >= 0x10000) {
        record.flags |= kFlagAnimPointer;
        if (SafeCopy(anim + kAnimBoardMatrix, record.animBoard, sizeof record.animBoard)) {
            record.flags |= kFlagAnimBoard;
        }
        if (SafeCopy(anim + kAnimBoardOrigin, record.animBoardOrigin,
                     sizeof record.animBoardOrigin)) {
            record.flags |= kFlagAnimBoardOrigin;
        }
        if (SafeCopy(anim, record.animPrefix, sizeof record.animPrefix)) {
            record.flags |= kFlagAnimPrefix | kFlagAnimState;
            std::memcpy(&record.animStateCurrent, record.animPrefix + kAnimStateCurrent, 4);
            std::memcpy(&record.animStatePrevious, record.animPrefix + kAnimStatePrevious, 4);
            std::memcpy(&record.animStateTarget, record.animPrefix + kAnimStateTarget, 4);
            std::memcpy(&record.animStateBlendElapsed,
                        record.animPrefix + kAnimStateBlendElapsed, 4);
            record.animStateBlending = record.animPrefix[kAnimStateBlending];
        }
    }

    record.poseFramePointer = SafeRead32(player + kPlayerPoseFramePointer);
    if (record.poseFramePointer >= 0x10000) {
        record.flags |= kFlagPoseFramePointer;
        if (SafeCopy(record.poseFramePointer, record.poseFramePrefix,
                     sizeof record.poseFramePrefix)) {
            record.flags |= kFlagPoseFramePrefix;
        }
    }
    record.poseControllerPointer = SafeRead32(player + kPlayerPoseControllerPointer);
    if (record.poseControllerPointer >= 0x10000) {
        record.flags |= kFlagPoseControllerPointer;
        if (SafeCopy(record.poseControllerPointer, record.poseControllerPrefix,
                     sizeof record.poseControllerPrefix)) {
            record.flags |= kFlagPoseControllerPrefix;
        }
    }
    return record;
}

inline bool WriteAll(HANDLE file, const void* data, DWORD bytes) {
    const auto* cursor = static_cast<const uint8_t*>(data);
    while (bytes > 0) {
        DWORD written = 0;
        if (!WriteFile(file, cursor, bytes, &written, nullptr) || written == 0) return false;
        cursor += written;
        bytes -= written;
    }
    return true;
}

inline void Close() {
    if (g_file != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(g_file);
        CloseHandle(g_file);
        Log(std::format("Telemetry: closed after {} records ({} bytes each)", g_recordsWritten,
                        sizeof(Record)));
    }
    g_file = INVALID_HANDLE_VALUE;
    g_opened = false;
    g_failed = false;
    g_recordsWritten = 0;
}

inline void Open() {
    g_opened = true;
    wchar_t path[32768] = {};
    const DWORD length = GetEnvironmentVariableW(L"SSB_TAS_TELEMETRY", path, 32768);
    if (length == 0 || length >= 32768) return;
    g_file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g_file == INVALID_HANDLE_VALUE) {
        g_failed = true;
        Log(std::format("Telemetry: cannot create output (Win32 error {})", GetLastError()));
        return;
    }
    FileHeader header{};
    std::memcpy(header.magic, kFileMagic, sizeof header.magic);
    header.version = kFileVersion;
    header.recordSize = sizeof(Record);
    if (!WriteAll(g_file, &header, sizeof header)) {
        g_failed = true;
        Log(std::format("Telemetry: header write failed (Win32 error {})", GetLastError()));
        CloseHandle(g_file);
        g_file = INVALID_HANDLE_VALUE;
        return;
    }
    Log(std::format("Telemetry: writing v{} records ({} bytes each, anim prefix {}, morph prefix {})",
                    kFileVersion, sizeof(Record), kAnimPrefixBytes, kMorphPrefixBytes));
}

inline void Write(const TasSharedState* s, uint32_t tick, uint8_t inputMask) {
    if (g_failed) return;
    if (!g_opened) Open();
    if (g_file == INVALID_HANDLE_VALUE) return;
    const Record record = Capture(s, tick, inputMask);
    if (!WriteAll(g_file, &record, sizeof record)) {
        g_failed = true;
        Log(std::format("Telemetry: record write failed at tick {} (Win32 error {})", tick,
                        GetLastError()));
        CloseHandle(g_file);
        g_file = INVALID_HANDLE_VALUE;
        return;
    }
    g_recordsWritten++;
}

}
