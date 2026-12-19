// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#pragma once

enum class Act : unsigned
{
    None = 0,
    Rain,
    SunShade,
    Wipe,
    Hug,
    Count
};

inline constexpr unsigned ActCount = static_cast<unsigned>(Act::Count);

struct ActionTune
{
    float lx{}, ly{}, lz{};
    float lfx{}, lfy{}, lfz{};
    float ldx{}, ldy{}, ldz{};
    float amp{}, hz{}, duration{}, curl{}, freeze{};
};

inline constexpr const char* actNames[ActCount]{
    "None", "Rain", "SunShade", "Wipe", "Hug"};

inline constexpr bool actOneShot[ActCount]{
    false, false, false, true, false};

bool SunCycleMoveWithinLimits(float movedSeconds,float movedDistance);

inline constexpr ActionTune actDefaults[ActCount]{
    {},
    {},
    {},
    {4.504f, 11.193f, 5.8f, -1.0f, 0.0f, 0.0f, 1.259f, -1.0f, 0.0f, 1.95f, 1.0f, 2.6f, 10.0f, 0.0f},
    {0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 8.f, 0.f}};
