#pragma once
#include "native_profile.h"
// The manual-insertion CALL is observed without changing its function entry.
namespace CollectorRunewordProfile {
using CollectorProfile::Hex;
inline constexpr uintptr_t ApplyCallRva=0x46ee8c;
inline constexpr auto ApplyCall=Hex("e82f56f6ff");
inline constexpr uintptr_t ApplyCallerRva=0x46ee73;
inline constexpr auto ApplyCaller=Hex("488bcbe8d5def1ff84c00f84850000004533c0488bd6488bcfe82f56f6ff85c0745d498bcee8430f0200488bc8488bd7e82859fbff");
inline constexpr uintptr_t ApplyTailRva=0x3d4615;
inline constexpr auto ApplyTail=Hex("33c04883c460415f5f5dc3");
}
