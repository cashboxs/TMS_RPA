// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#include "RPAPCH.h"
#include "RPAConfig.h"
#include "RPARain.h"

bool ClearWeatherFlags(std::uint8_t flags)
{
    constexpr std::uint8_t pleasant=1u<<0, cloudy=1u<<1, rainy=1u<<2, snow=1u<<3;
    return (flags&pleasant) && !(flags&(cloudy|rainy|snow));
}
SunClassification ClassifySun(bool outside,bool valid,bool daylight,bool raining,bool snowing,
    std::uint8_t flags,bool hasPrevious,std::uint8_t previousFlags,float fraction,
    int sunDamage,int sunGlare,float sunDamageMin,float sunGlareMin)
{
    SunClassification out;
    out.legacy=outside && valid && daylight && !raining && !snowing &&
        float(sunDamage)>=sunDamageMin && float(sunGlare)>=sunGlareMin && !(flags&((1u<<2)|(1u<<3)));
    if (!outside) { out.reason="interior"; return out; }
    if (!valid) { out.reason="weather_invalid"; return out; }
    if (!daylight) { out.reason="night"; return out; }
    if (raining) { out.reason="actual_rain"; return out; }
    if (snowing) { out.reason="actual_snow"; return out; }
    constexpr std::uint8_t pleasant=1u<<0, cloudy=1u<<1, rainy=1u<<2, snow=1u<<3;
    if (flags&rainy) { out.reason="flag_rainy"; return out; }
    if (flags&snow) { out.reason="flag_snow"; return out; }
    if (flags&cloudy) { out.reason="flag_cloudy"; return out; }
    if (!(flags&pleasant)) { out.reason="no_pleasant"; return out; }
    if (flags&(cloudy|rainy|snow)) { out.reason="flag_conflict"; return out; }
    if (hasPrevious && previousFlags!=flags && fraction<0.999f &&
        ClearWeatherFlags(flags)!=ClearWeatherFlags(previousFlags)) {
        out.transition=true;
        out.reason="mix_transition";
        return out;
    }
    out.sunny=true;
    out.reason="clear_pleasant";
    return out;
}

const char* UnsafeAction(Player* player,const RE::ActorState* state)
{
    if (!state || state->GetLifeState()!=RE::ACTOR_LIFE_STATE::kAlive ||
        state->GetKnockState()!=RE::KNOCK_STATE_ENUM::kNormal ||
        player->IsInKillMove() || player->IsInRagdollState() || state->IsStaggered()) return "actor_state";
    if (state->GetSitSleepState()!=RE::SIT_SLEEP_STATE::kNormal || player->IsOnMount()) return "furniture_or_mount";
    if (player->IsInCombat()) return "combat";
    if (player->IsBlocking() || player->IsAttacking() || state->actorState2.wantBlocking ||
        state->GetAttackState()!=RE::ATTACK_STATE_ENUM::kNone) return "block_or_attack";
    if (state->GetWeaponState()!=RE::WEAPON_STATE::kSheathed) return "weapon_action";
    if (state->IsSwimming() || state->IsFlying() || player->IsInMidair() || player->IsInJumpState())
        return "air_or_swim";
    if (player->GetCurrentScene() || player->IsAnimationDriven()) return "scene_or_animation_driven";
    const auto* caster=player->GetActorRuntimeData().magicCasters[0];
    if (caster && caster->state!=RE::MagicCaster::State::kNone) return "left_cast";
    bool busy{};
    if (player->GetGraphVariableBool("IsCastingLeft",busy) && busy) return "left_graph_action";
    return nullptr;
}
