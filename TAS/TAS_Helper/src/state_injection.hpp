#pragma once
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <string>
#include <format>
#include "stdafx.h"
#include "log.hpp"
#include "safe_read.hpp"
#include "shared_state.hpp"

namespace stateinject {

inline constexpr uint32_t kSeedVersion = 1;
inline constexpr uint32_t kSeedSize = 320;
inline constexpr char kSeedMagic[8] = {'S', 'S', 'B', 'S', 'E', 'E', 'D', '1'};

enum SeedFlag : uint32_t {
    HAS_COM = 1u << 0,
    HAS_PREV_COM = 1u << 1,
    HAS_VELOCITY = 1u << 2,
    HAS_ORIENTATION = 1u << 3,
    HAS_OMEGA = 1u << 4,
    HAS_MOMENTUM = 1u << 5,
    HAS_ANGULAR_MOMENTUM = 1u << 6,
    HAS_PREV_MOMENTUM = 1u << 7,
    HAS_PREV_ORIENTATION = 1u << 8,
    HAS_BOARD_ORIGIN = 1u << 9,
    HAS_BOARD_MATRIX = 1u << 10,
    HAS_ANIM_BOARD_ORIGIN = 1u << 11,
    HAS_ANIM_BOARD_MATRIX = 1u << 12,
    HAS_CONTACT_FLAGS = 1u << 13,
    CLEAR_CONTACTS = 1u << 14,
};

#pragma pack(push, 1)
struct Seed {
    char magic[8];
    uint32_t version;
    uint32_t flags;
    uint32_t reserved;
    float com[3];
    float prev_com[3];
    float velocity[3];
    float orientation[9];
    float omega[3];
    float momentum[3];
    float angular_momentum[3];
    float prev_momentum[3];
    float prev_orientation[9];
    float board_origin[3];
    float board_matrix[9];
    float anim_board_origin[3];
    float anim_board_matrix[9];
    float ride_height;
    uint32_t contact_flags;
    uint32_t reserved2[10];
};
#pragma pack(pop)
static_assert(sizeof(Seed) == kSeedSize, "SSBSEED1 layout changed");

inline constexpr uint32_t kPlayerCom = 0xF8;
inline constexpr uint32_t kPlayerPreviousCom = 0x104;
inline constexpr uint32_t kPlayerAnimPointer = 0xA8;
inline constexpr uint32_t kPlayerRigPointer = 0x110;

inline constexpr uint32_t kRigBoardCopyMatrix = 0x1B4;
inline constexpr uint32_t kRigBoardCopyOrigin = 0x1D8;
inline constexpr uint32_t kRigVelocity = 0x208;
inline constexpr uint32_t kRigOmega = 0x214;
inline constexpr uint32_t kRigMass = 0x238;
inline constexpr uint32_t kRigCom = 0x288;
inline constexpr uint32_t kRigOrientation = 0x294;
inline constexpr uint32_t kRigMomentum = 0x2B8;
inline constexpr uint32_t kRigAngularMomentum = 0x2C4;
inline constexpr uint32_t kRigDt = 0x2D4;
inline constexpr uint32_t kRigPreviousCom = 0x328;
inline constexpr uint32_t kRigPreviousOrientation = 0x334;
inline constexpr uint32_t kRigPreviousMomentum = 0x358;
inline constexpr uint32_t kRigPreviousAngularMomentum = 0x364;
inline constexpr uint32_t kRigContactFlags = 0x370;
inline constexpr uint32_t kRigComCopy = 0x3B4;

inline constexpr uint32_t kAnimBoardMatrix = 0x1E4;
inline constexpr uint32_t kAnimBoardOrigin = 0x208;

inline constexpr uint32_t kDefaultRideHeightMillimeters = 550;

inline bool Finite(const float* p, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        if (!std::isfinite(p[i])) return false;
    }
    return true;
}

inline double Magnitude(const float v[3]) {
    return std::sqrt((double)v[0] * v[0] + (double)v[1] * v[1] + (double)v[2] * v[2]);
}

inline double Distance(const float a[3], const float b[3]) {
    const double dx = (double)a[0] - b[0];
    const double dy = (double)a[1] - b[1];
    const double dz = (double)a[2] - b[2];
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline bool ValidOrientation(const float o[9]) {
    if (!Finite(o, 9)) return false;
    double c[3][3] = {};
    for (int col = 0; col < 3; ++col) {
        for (int row = 0; row < 3; ++row) c[col][row] = o[row * 3 + col];
    }
    for (int col = 0; col < 3; ++col) {
        const double len = c[col][0] * c[col][0] + c[col][1] * c[col][1] + c[col][2] * c[col][2];
        if (std::fabs(len - 1.0) > 0.05) return false;
    }
    for (int a = 0; a < 3; ++a) {
        for (int b = a + 1; b < 3; ++b) {
            const double d =
                c[a][0] * c[b][0] + c[a][1] * c[b][1] + c[a][2] * c[b][2];
            if (std::fabs(d) > 0.05) return false;
        }
    }
    const double det =
        c[0][0] * (c[1][1] * c[2][2] - c[1][2] * c[2][1]) -
        c[1][0] * (c[0][1] * c[2][2] - c[0][2] * c[2][1]) +
        c[2][0] * (c[0][1] * c[1][2] - c[0][2] * c[1][1]);
    return det > 0.9;
}

inline std::string Narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0,
                                      nullptr, nullptr);
    if (n <= 0) return {};
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}

inline std::wstring ModuleDirectory() {
    wchar_t exe[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return L".";
    std::wstring path(exe, n);
    const size_t sep = path.find_last_of(L"\\/");
    return sep == std::wstring::npos ? std::wstring(L".") : path.substr(0, sep);
}

inline std::wstring EnvPath(const wchar_t* name, const wchar_t* fallback) {
    wchar_t buf[32768] = {};
    const DWORD n = GetEnvironmentVariableW(name, buf, 32768);
    if (n > 0 && n < 32768) return std::wstring(buf, n);
    return ModuleDirectory() + L"\\" + fallback;
}

inline std::wstring SeedPath() { return EnvPath(L"SSB_TAS_SEED", L"TAS_seed.seed"); }
inline std::wstring SnapshotPath() { return EnvPath(L"SSB_TAS_SNAPSHOT", L"TAS_snapshot.seed"); }

inline bool ReadFileExact(const std::wstring& path, void* dst, uint32_t bytes,
                          uint32_t* win32Error = nullptr) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        if (win32Error) *win32Error = GetLastError();
        return false;
    }
    LARGE_INTEGER size{};
    bool ok = GetFileSizeEx(h, &size) && size.QuadPart == (LONGLONG)bytes;
    if (!ok && win32Error) *win32Error = ERROR_FILE_INVALID;
    DWORD got = 0;
    if (ok) {
        ok = ReadFile(h, dst, bytes, &got, nullptr) && got == bytes;
        if (!ok && win32Error) *win32Error = GetLastError();
    }
    CloseHandle(h);
    return ok;
}

inline bool WriteFileExact(const std::wstring& path, const void* src, uint32_t bytes,
                           uint32_t* win32Error = nullptr) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        if (win32Error) *win32Error = GetLastError();
        return false;
    }
    DWORD wrote = 0;
    bool ok = WriteFile(h, src, bytes, &wrote, nullptr) && wrote == bytes;
    if (ok) FlushFileBuffers(h);
    if (!ok && win32Error) *win32Error = GetLastError();
    CloseHandle(h);
    return ok;
}

inline bool SafeWrite(uint32_t dst, const void* src, uint32_t bytes) {
    if (dst < 0x10000) return false;
    __try {
        std::memcpy((void*)(uintptr_t)dst, src, bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

inline bool ValidateSeed(const Seed& seed, std::string* error) {
    auto fail = [&](const char* message) {
        if (error) *error = message;
        return false;
    };
    if (std::memcmp(seed.magic, kSeedMagic, sizeof seed.magic) != 0) {
        return fail("bad magic (expected SSBSEED1)");
    }
    if (seed.version != kSeedVersion) return fail("unsupported seed version");
    if ((seed.flags & (HAS_COM | HAS_ORIENTATION)) != (HAS_COM | HAS_ORIENTATION)) {
        return fail("seed must provide COM and orientation");
    }
    if (!Finite(seed.com, 3)) return fail("COM is not finite");
    if (!ValidOrientation(seed.orientation)) return fail("orientation is not a proper rotation");
    if ((seed.flags & HAS_PREV_COM) && !Finite(seed.prev_com, 3)) {
        return fail("previous COM is not finite");
    }
    if (seed.flags & HAS_VELOCITY) {
        if (!Finite(seed.velocity, 3)) return fail("velocity is not finite");
        if (Magnitude(seed.velocity) > 150.0) return fail("velocity is out of range");
    }
    if ((seed.flags & HAS_OMEGA) && (!Finite(seed.omega, 3) || Magnitude(seed.omega) > 100.0)) {
        return fail("angular velocity is invalid");
    }
    if ((seed.flags & HAS_PREV_ORIENTATION) && !ValidOrientation(seed.prev_orientation)) {
        return fail("previous orientation is not a proper rotation");
    }
    if ((seed.flags & HAS_MOMENTUM) && !Finite(seed.momentum, 3)) {
        return fail("momentum is not finite");
    }
    if ((seed.flags & HAS_ANGULAR_MOMENTUM) && !Finite(seed.angular_momentum, 3)) {
        return fail("angular momentum is not finite");
    }
    if ((seed.flags & HAS_PREV_MOMENTUM) && !Finite(seed.prev_momentum, 3)) {
        return fail("previous momentum is not finite");
    }
    if ((seed.flags & HAS_BOARD_ORIGIN) && !Finite(seed.board_origin, 3)) {
        return fail("board origin is not finite");
    }
    if ((seed.flags & HAS_BOARD_MATRIX) && !ValidOrientation(seed.board_matrix)) {
        return fail("board matrix is not a proper rotation");
    }
    if ((seed.flags & HAS_ANIM_BOARD_ORIGIN) && !Finite(seed.anim_board_origin, 3)) {
        return fail("animated board origin is not finite");
    }
    if ((seed.flags & HAS_ANIM_BOARD_MATRIX) && !ValidOrientation(seed.anim_board_matrix)) {
        return fail("animated board matrix is not a proper rotation");
    }
    return true;
}

inline bool LoadSeed(const std::wstring& path, Seed& out, std::string* error) {
    out = Seed{};
    uint32_t err = 0;
    if (!ReadFileExact(path, &out, sizeof out, &err)) {
        if (error) {
            if (err == ERROR_FILE_INVALID) {
                *error = std::format("seed '{}' is not exactly {} bytes", Narrow(path), kSeedSize);
            } else {
                *error = std::format("cannot read seed '{}' (Win32 error {})", Narrow(path), err);
            }
        }
        return false;
    }
    return ValidateSeed(out, error);
}

inline std::string SeedSummary(const Seed& seed) {
    return std::format("com=({:.3f},{:.3f},{:.3f}) vel=({:.3f},{:.3f},{:.3f}) flags=0x{:X}",
                       seed.com[0], seed.com[1], seed.com[2], seed.velocity[0], seed.velocity[1],
                       seed.velocity[2], seed.flags);
}

inline bool ApplySeed(TasSharedState* s, const Seed& seed, std::string* error) {
    if (!ValidateSeed(seed, error)) return false;
    const uint32_t player = s ? s->player_ptr : 0;
    if (player < 0x10000) {
        if (error) *error = "player pointer is null";
        return false;
    }
    const uint32_t rig = SafeRead32(player + kPlayerRigPointer);
    if (rig < 0x10000) {
        if (error) *error = "rig pointer is null";
        return false;
    }
    const uint32_t anim = SafeRead32(player + kPlayerAnimPointer);

    float mass = 50.0f;
    float dt = 0.01f;
    SafeCopy(rig + kRigMass, &mass, sizeof mass);
    SafeCopy(rig + kRigDt, &dt, sizeof dt);
    if (!(mass > 0.1f && mass < 1000.0f)) mass = 50.0f;
    if (!(dt > 0.0001f && dt < 0.1f)) dt = 0.01f;

    float velocity[3] = {0.0f, 0.0f, 0.0f};
    if (seed.flags & HAS_VELOCITY) std::memcpy(velocity, seed.velocity, sizeof velocity);

    float prevCom[3];
    if (seed.flags & HAS_PREV_COM) {
        std::memcpy(prevCom, seed.prev_com, sizeof prevCom);
    } else {
        for (int i = 0; i < 3; ++i) prevCom[i] = seed.com[i] - velocity[i] * dt;
    }

    float omega[3] = {0.0f, 0.0f, 0.0f};
    if (seed.flags & HAS_OMEGA) std::memcpy(omega, seed.omega, sizeof omega);

    float momentum[3];
    if (seed.flags & HAS_MOMENTUM) {
        std::memcpy(momentum, seed.momentum, sizeof momentum);
    } else {
        for (int i = 0; i < 3; ++i) momentum[i] = mass * velocity[i];
    }

    float angularMomentum[3] = {0.0f, 0.0f, 0.0f};
    if (seed.flags & HAS_ANGULAR_MOMENTUM) {
        std::memcpy(angularMomentum, seed.angular_momentum, sizeof angularMomentum);
    }

    float prevMomentum[3];
    if (seed.flags & HAS_PREV_MOMENTUM) {
        std::memcpy(prevMomentum, seed.prev_momentum, sizeof prevMomentum);
    } else {
        std::memcpy(prevMomentum, momentum, sizeof prevMomentum);
    }

    float prevOrientation[9];
    if (seed.flags & HAS_PREV_ORIENTATION) {
        std::memcpy(prevOrientation, seed.prev_orientation, sizeof prevOrientation);
    } else {
        std::memcpy(prevOrientation, seed.orientation, sizeof prevOrientation);
    }

    float boardOrigin[3];
    if (seed.flags & HAS_BOARD_ORIGIN) {
        std::memcpy(boardOrigin, seed.board_origin, sizeof boardOrigin);
    } else {
        const float ride = seed.ride_height > 0.0f ? seed.ride_height : 0.55f;
        if (!(ride >= 0.05f && ride <= 3.0f)) {
            if (error) *error = "ride height is out of range";
            return false;
        }
        const float down[3] = {seed.orientation[1], seed.orientation[4], seed.orientation[7]};
        for (int i = 0; i < 3; ++i) boardOrigin[i] = seed.com[i] + down[i] * ride;
    }

    float boardMatrix[9];
    if (seed.flags & HAS_BOARD_MATRIX) {
        std::memcpy(boardMatrix, seed.board_matrix, sizeof boardMatrix);
    } else {
        std::memcpy(boardMatrix, seed.orientation, sizeof boardMatrix);
    }

    float animBoardOrigin[3];
    if (seed.flags & HAS_ANIM_BOARD_ORIGIN) {
        std::memcpy(animBoardOrigin, seed.anim_board_origin, sizeof animBoardOrigin);
    } else {
        std::memcpy(animBoardOrigin, boardOrigin, sizeof animBoardOrigin);
    }

    float animBoardMatrix[9];
    if (seed.flags & HAS_ANIM_BOARD_MATRIX) {
        std::memcpy(animBoardMatrix, seed.anim_board_matrix, sizeof animBoardMatrix);
    } else {
        std::memcpy(animBoardMatrix, boardMatrix, sizeof animBoardMatrix);
    }

    struct Write {
        uint32_t address;
        const void* data;
        uint32_t bytes;
    };
    Write writes[24];
    size_t count = 0;
    auto add = [&](uint32_t address, const void* data, uint32_t bytes) {
        writes[count++] = Write{address, data, bytes};
    };
    add(player + kPlayerCom, seed.com, sizeof seed.com);
    add(player + kPlayerPreviousCom, prevCom, sizeof prevCom);
    add(rig + kRigCom, seed.com, sizeof seed.com);
    add(rig + kRigPreviousCom, prevCom, sizeof prevCom);
    add(rig + kRigComCopy, seed.com, sizeof seed.com);
    add(rig + kRigOrientation, seed.orientation, sizeof seed.orientation);
    add(rig + kRigPreviousOrientation, prevOrientation, sizeof prevOrientation);
    add(rig + kRigVelocity, velocity, sizeof velocity);
    add(rig + kRigOmega, omega, sizeof omega);
    add(rig + kRigMomentum, momentum, sizeof momentum);
    add(rig + kRigAngularMomentum, angularMomentum, sizeof angularMomentum);
    add(rig + kRigPreviousMomentum, prevMomentum, sizeof prevMomentum);
    add(rig + kRigPreviousAngularMomentum, angularMomentum, sizeof angularMomentum);
    add(rig + kRigBoardCopyMatrix, boardMatrix, sizeof boardMatrix);
    add(rig + kRigBoardCopyOrigin, boardOrigin, sizeof boardOrigin);
    if (seed.flags & HAS_CONTACT_FLAGS) {
        add(rig + kRigContactFlags, &seed.contact_flags, sizeof seed.contact_flags);
    } else if (seed.flags & CLEAR_CONTACTS) {
        const uint32_t cleared = 0;
        add(rig + kRigContactFlags, &cleared, sizeof cleared);
    }
    if (anim >= 0x10000) {
        add(anim + kAnimBoardMatrix, animBoardMatrix, sizeof animBoardMatrix);
        add(anim + kAnimBoardOrigin, animBoardOrigin, sizeof animBoardOrigin);
    }

    for (size_t i = 0; i < count; ++i) {
        if (!SafeWrite(writes[i].address, writes[i].data, writes[i].bytes)) {
            if (error) {
                *error = std::format("memory write failed at 0x{:08X}", writes[i].address);
            }
            return false;
        }
    }
    return true;
}

inline bool CaptureSeed(TasSharedState* s, Seed& seed, std::string* error) {
    auto fail = [&](const char* message) {
        if (error) *error = message;
        return false;
    };
    seed = Seed{};
    std::memcpy(seed.magic, kSeedMagic, sizeof seed.magic);
    seed.version = kSeedVersion;
    seed.reserved = 0;
    seed.ride_height = (float)kDefaultRideHeightMillimeters / 1000.0f;

    const uint32_t player = s ? s->player_ptr : 0;
    if (player < 0x10000) return fail("player pointer is null");
    const uint32_t rig = SafeRead32(player + kPlayerRigPointer);
    if (rig < 0x10000) return fail("rig pointer is null");
    const uint32_t anim = SafeRead32(player + kPlayerAnimPointer);

    if (!SafeCopy(player + kPlayerCom, seed.com, sizeof seed.com)) {
        return fail("cannot read player COM");
    }
    seed.flags |= HAS_COM;
    if (SafeCopy(player + kPlayerPreviousCom, seed.prev_com, sizeof seed.prev_com) &&
        Finite(seed.prev_com, 3)) {
        seed.flags |= HAS_PREV_COM;
    }
    if (SafeCopy(rig + kRigVelocity, seed.velocity, sizeof seed.velocity) &&
        Finite(seed.velocity, 3) && Magnitude(seed.velocity) <= 150.0) {
        seed.flags |= HAS_VELOCITY;
    }
    if (!SafeCopy(rig + kRigOrientation, seed.orientation, sizeof seed.orientation)) {
        return fail("cannot read rig orientation");
    }
    seed.flags |= HAS_ORIENTATION;
    if (SafeCopy(rig + kRigPreviousOrientation, seed.prev_orientation,
                 sizeof seed.prev_orientation) &&
        ValidOrientation(seed.prev_orientation)) {
        seed.flags |= HAS_PREV_ORIENTATION;
    }
    if (SafeCopy(rig + kRigOmega, seed.omega, sizeof seed.omega) &&
        Finite(seed.omega, 3) && Magnitude(seed.omega) <= 100.0) {
        seed.flags |= HAS_OMEGA;
    }
    if (SafeCopy(rig + kRigMomentum, seed.momentum, sizeof seed.momentum) &&
        Finite(seed.momentum, 3)) {
        seed.flags |= HAS_MOMENTUM;
    }
    if (SafeCopy(rig + kRigAngularMomentum, seed.angular_momentum,
                 sizeof seed.angular_momentum) &&
        Finite(seed.angular_momentum, 3)) {
        seed.flags |= HAS_ANGULAR_MOMENTUM;
    }
    if (SafeCopy(rig + kRigPreviousMomentum, seed.prev_momentum,
                 sizeof seed.prev_momentum) &&
        Finite(seed.prev_momentum, 3)) {
        seed.flags |= HAS_PREV_MOMENTUM;
    }

    float boardMatrix[9] = {};
    float boardOrigin[3] = {};
    float animMatrix[9] = {};
    float animOrigin[3] = {};
    const bool haveBoardMatrix =
        SafeCopy(rig + kRigBoardCopyMatrix, boardMatrix, sizeof boardMatrix) &&
        ValidOrientation(boardMatrix);
    const bool haveBoardOrigin =
        SafeCopy(rig + kRigBoardCopyOrigin, boardOrigin, sizeof boardOrigin) &&
        Finite(boardOrigin, 3) && Distance(boardOrigin, seed.com) >= 0.05 &&
        Distance(boardOrigin, seed.com) <= 3.0;
    const bool haveAnimMatrix =
        anim >= 0x10000 &&
        SafeCopy(anim + kAnimBoardMatrix, animMatrix, sizeof animMatrix) &&
        ValidOrientation(animMatrix);
    const bool haveAnimOrigin =
        anim >= 0x10000 &&
        SafeCopy(anim + kAnimBoardOrigin, animOrigin, sizeof animOrigin) &&
        Finite(animOrigin, 3) && Distance(animOrigin, seed.com) >= 0.05 &&
        Distance(animOrigin, seed.com) <= 3.0;

    if (haveBoardMatrix || haveAnimMatrix) {
        std::memcpy(seed.board_matrix, haveBoardMatrix ? boardMatrix : animMatrix,
                    sizeof seed.board_matrix);
        seed.flags |= HAS_BOARD_MATRIX;
    }
    if (haveBoardOrigin || haveAnimOrigin) {
        std::memcpy(seed.board_origin, haveBoardOrigin ? boardOrigin : animOrigin,
                    sizeof seed.board_origin);
        seed.flags |= HAS_BOARD_ORIGIN;
        const float down[3] = {seed.orientation[1], seed.orientation[4], seed.orientation[7]};
        const float dx = seed.board_origin[0] - seed.com[0];
        const float dy = seed.board_origin[1] - seed.com[1];
        const float dz = seed.board_origin[2] - seed.com[2];
        seed.ride_height = dx * down[0] + dy * down[1] + dz * down[2];
    }
    if (haveAnimMatrix) {
        std::memcpy(seed.anim_board_matrix, animMatrix, sizeof seed.anim_board_matrix);
        seed.flags |= HAS_ANIM_BOARD_MATRIX;
    } else if (seed.flags & HAS_BOARD_MATRIX) {
        std::memcpy(seed.anim_board_matrix, seed.board_matrix, sizeof seed.anim_board_matrix);
        seed.flags |= HAS_ANIM_BOARD_MATRIX;
    }
    if (haveAnimOrigin) {
        std::memcpy(seed.anim_board_origin, animOrigin, sizeof seed.anim_board_origin);
        seed.flags |= HAS_ANIM_BOARD_ORIGIN;
    } else if (seed.flags & HAS_BOARD_ORIGIN) {
        std::memcpy(seed.anim_board_origin, seed.board_origin, sizeof seed.anim_board_origin);
        seed.flags |= HAS_ANIM_BOARD_ORIGIN;
    }
    if (SafeCopy(rig + kRigContactFlags, &seed.contact_flags, sizeof seed.contact_flags)) {
        seed.flags |= HAS_CONTACT_FLAGS;
    }
    if (!ValidateSeed(seed, error)) return false;
    return true;
}

inline bool WriteSnapshot(TasSharedState* s, const std::wstring& path, Seed* outSeed,
                          std::string* error) {
    Seed seed{};
    if (!CaptureSeed(s, seed, error)) return false;
    uint32_t err = 0;
    if (!WriteFileExact(path, &seed, sizeof seed, &err)) {
        if (error) {
            *error = std::format("cannot write snapshot '{}' (Win32 error {})", Narrow(path), err);
        }
        return false;
    }
    if (outSeed) *outSeed = seed;
    return true;
}

}
