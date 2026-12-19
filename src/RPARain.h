// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#pragma once
#include "RPAConfig.h"
inline bool weatherAvailable{};

struct SunClassification {
    bool sunny{}, legacy{}, transition{};
    const char* reason{"interior"};
};
bool ClearWeatherFlags(std::uint8_t flags);

SunClassification ClassifySun(bool outside,bool valid,bool daylight,bool raining,bool snowing,
    std::uint8_t flags,bool hasPrevious,std::uint8_t previousFlags,float fraction,
    int sunDamage,int sunGlare,float sunDamageMin,float sunGlareMin);
struct RainState {
    bool manual{}, due{}, outside{}, raining{}, snowing{}, sunny{}, valid{};
    bool sunnyLegacy{};
    const char* sunReason{"interior"};
    std::uint8_t sunFlags{}, sunPreviousFlags{};
    std::int8_t sunDamage{}, sunGlare{};
    U64 cell{}, next{}, candidate{}, cooldown{}, lastWet{}, checks{}, moves{}, cellChanges{};
    U32 current{}, previous{};
    float fraction{}, hour{}, wind{};
    const char* reason{};
    void Schedule(U64 now) { due=now>=next; }
    bool ChangeCell(U64 id,U64 now)
    {
        if (cell==id) return false;
        const bool wasLive=cell!=0;
        cell=id; candidate=0; cooldown=now+cfg.cellNs;
        valid=raining=snowing=sunny=outside=false; next=0; due=true;
        if (wasLive) ++cellChanges;
        return wasLive;
    }
    void Sample(Player* player,RE::TESObjectCELL* area,U64 now)
    {
        due=false; next=now+cfg.pollNs; ++checks;
        outside=area && !area->IsInteriorCell();
        valid=raining=snowing=sunny=sunnyLegacy=false; sunReason=outside?"weather_unknown":"interior";
        sunFlags=sunPreviousFlags=0; sunDamage=sunGlare=0;
        current=previous=0; fraction=hour=wind=0;
        if (!outside || !weatherAvailable) return;
        auto* sky=RE::Sky::GetSingleton();
        if (!sky || !sky->currentWeather) return;
        current=sky->currentWeather->GetFormID();
        previous=sky->lastWeather?sky->lastWeather->GetFormID():0;
        fraction=sky->currentWeatherPct;
        hour=sky->currentGameHour;
        wind=static_cast<float>(sky->currentWeather->data.windSpeed);
        valid=sky->mode==RE::Sky::Mode::kFull && std::isfinite(fraction) && fraction>=0 && fraction<=1;
        if (!valid) return;
        RE::TESConditionItem test;
        test.data.functionData.function=RE::FUNCTION_DATA::FunctionID::kIsRaining;
        test.data.comparisonValue.f=1.f;
        RE::ConditionCheckParams params(player,player);
        raining=test.IsTrue(params);
        test.data.functionData.function=RE::FUNCTION_DATA::FunctionID::kIsSnowing;
        snowing=test.IsTrue(params);
        if (raining) lastWet=now;
        const auto& wd=sky->currentWeather->data;
        const bool daylight=hour>=6.f && hour<=18.f;
        sunDamage=wd.sunDamage;
        sunGlare=wd.sunGlare;
        sunFlags=std::uint8_t(wd.flags.underlying());
        const bool hasPrevious=sky->lastWeather && sky->lastWeather!=sky->currentWeather;
        sunPreviousFlags=hasPrevious?std::uint8_t(sky->lastWeather->data.flags.underlying()):0;
        const auto classification=ClassifySun(outside,valid,daylight,raining,snowing,
            sunFlags,hasPrevious,sunPreviousFlags,fraction,int(wd.sunDamage),int(wd.sunGlare),
            cfg.sunDamageMin,cfg.sunGlareMin);
        sunny=classification.sunny;
        sunnyLegacy=classification.legacy;
        sunReason=classification.reason;
    }
    const char* Check(bool poseMotion,bool sneak,bool sprint,U64 now,bool running)
    {
        const bool wet=running && lastWet && now-lastWet<cfg.holdNs;
        const char* why=!outside?"interior":sneak?"sneak":sprint?"sprint":
            !poseMotion?"unsupported_motion":!running && now<cooldown?"cell_cooldown":
            !manual && (!cfg.automatic || !autoWeather.load())?"auto_off":!manual && !valid && !wet?"weather_unknown":
            !manual && !raining && !wet?"dry":nullptr;
        if (why) { candidate=0; return why; }
        if (!candidate) candidate=now;
        return !running && now-candidate<cfg.startNs?"debounce":nullptr;
    }
};

const char* UnsafeAction(Player* player,const RE::ActorState* state);
