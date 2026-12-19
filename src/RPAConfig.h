// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#pragma once
#include "RPAPCH.h"
#include "RPAActions.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <string>

using Player = RE::PlayerCharacter;
using Clock = std::chrono::steady_clock;
using U64 = std::uint64_t;
using U32 = std::uint32_t;
using Addr = std::uintptr_t;
namespace W = REX::W32;

enum Hook : unsigned { Update, Animation, Modify, Count, Join = Count, ListEnd, Total };
inline constexpr const char* names[]{ "PlayerUpdate", "UpdateAnimation", "ModifyAnimationUpdateData", "MainJoin", "JobListEnd" };
inline constexpr const char* bones[]{ "NPC L Clavicle [LClv]", "NPC L UpperArm [LUar]",
    "NPC L Forearm [LLar]", "NPC L Hand [LHnd]" };
inline constexpr const char* rightBones[]{ "NPC R Clavicle [RClv]", "NPC R UpperArm [RUar]",
    "NPC R Forearm [RLar]", "NPC R Hand [RHnd]" };
inline constexpr const char* tags[]{ "C", "U", "F", "H" };

struct Config {
    bool enabled[Count]{};
    bool matrices{};
    U64 every{}, burst{}, seconds{};
    float epsilon{};
    bool join{}, end{};
    bool automatic{};
    int key{};
    float raise{},lower{},height{},forward{},left{},inward{};
    float moveHeight{},moveForward{},moveLeft{},modeSeconds{},directSeconds{};
    U64 pollNs{}, startNs{}, cellNs{}, holdNs{};
    ActionTune act[ActCount]{};
    float sunDamageMin{},sunGlareMin{};
    float wetSeconds{};
};

struct PoseEdit {
    float raise{},lower{},height{},forward{},left{},inward{};
    float moveHeight{},moveForward{},moveLeft{},modeSeconds{},directSeconds{};
    U64 pollNs{}, startNs{}, cellNs{}, holdNs{};
    ActionTune act[ActCount]{};
    float sunDamageMin{},sunGlareMin{};
    float wetSeconds{};
};

inline Config cfg;
inline PoseEdit edit;
inline std::mutex editLock;
inline std::wstring iniPath;
inline std::atomic<bool> masterEnabled{true}, autoWeather{true};
inline std::atomic<unsigned> logLevel{2};
inline std::atomic<unsigned> actionKey[ActCount]{};
inline std::atomic<int> actionRequest{-1};
U64 Now() noexcept;

unsigned ActionVK(unsigned scan);
