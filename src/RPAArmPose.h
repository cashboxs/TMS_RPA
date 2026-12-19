// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

using Rot = RE::NiMatrix3;
using Vec = RE::NiPoint3;
using Object = RE::NiAVObject;
using Transform = RE::NiTransform;
#include "RPAFingers.h"
bool poseQueriesAvailable{};

float RotDiff(const Rot& a, const Rot& b)
{
    float d{};
    for (unsigned i=0;i<3;++i) for (unsigned j=0;j<3;++j) {
        const float x=a.entry[i][j]-b.entry[i][j];
        d+=x*x;
    }
    return d;
}

bool Rotation(const Rot& m)
{
    const auto& e=m.entry;
    const Vec a{e[0][0],e[0][1],e[0][2]}, b{e[1][0],e[1][1],e[1][2]}, c{e[2][0],e[2][1],e[2][2]};
    return std::abs(a.Cross(b).Dot(c)-1.f)<0.01f && RotDiff(m.Transpose()*m,Rot{})<0.0001f;
}

enum class Decision { Fresh, Retained, Ambiguous, Restore, Yield };
struct LastWrite {
    Transform base{}, output{};
    bool known{}, owned{};
    Decision Decide(const Transform& current, bool enabled) const
    {
        if (!known) return enabled ? Decision::Fresh : Decision::Yield;
        const bool exact=Copy(current)==Copy(output);
        if (owned && exact) return enabled ? Decision::Retained : Decision::Restore;
        if (!enabled) return Decision::Yield;
        const float distance=RotDiff(current.rotate,output.rotate);
        if (!exact && Copy(current)==Copy(base)) return Decision::Fresh;
        return exact || distance<=std::max(1.e-10f,0.16f*RotDiff(base.rotate,output.rotate)) ?
            Decision::Ambiguous : Decision::Fresh;
    }
};

#include "RPARain.h"

struct ArmState {
    RainState rain{};
    U64 gen{}, actor{}, tree{}, ad{}, adActor{}, lastJoin{}, pending{}, applied{}, duplicate{},
        self{}, changed{}, comparisons{}, skipped{}, restored{}, yielded{}, invalidated{},
        totalNs{}, peakNs{}, since{}, unknown{}, fresh{}, reused{}, worldMismatch{}, suppressed{};
    bool enabled{}, down{}, pendingDetail{}, adValid{}, initialized{}, firstDetail{};
    bool holdingDetail{}, midDetail{};
    struct { bool owned{}; } last;
    LastWrite writes[3]{},fingers[finger::Count]{};
    LastWrite rightWrites[3]{},rightFingers[finger::Count]{};
    ik::Fade fade{};
    float movePhase{};
    float snowIdle{},hugPhase{};
    bool snowPose{};
    std::array<ik::Q,3> arcs{};
    std::array<ik::Q,finger::Count> fingerArcs{};
    std::array<ik::Q,3> rightArcs{};
    std::array<ik::Q,finger::Count> rightFingerArcs{};
    bool fingerWarned{};
    bool rightFingerWarned{}, rightLastOwned{};
    bool rainOn{};
    Act action{Act::None};
    float actionTime{};
    bool wasRaining{}, swimming{};
    Act manualAction{Act::None};
    float playTime{}, standSeconds{}, sunQualRun{}, sunCycleNext{}, sunHoldUntil{}, entryWipeDelayUntil{};
    float sunLogClock{};
    bool prevMoving{}, standWindow{}, standAutoUsed{}, sunAutoActive{}, wipeAutoActive{};
    bool sunCycleActive{}, sunCycleShadeDone{}, sunCycleWipeActive{}, sunCycleAway{};
    float sunCycleMoveStart{};
    Vec sunCycleAnchor{};
    bool entryStandGrant{}, entryStandGranted{};
    bool wipeChance{};
    float wipeChanceUntil{};
    const char* wipeSource{"none"};
    bool gateFaderOpen{}, gateLoadingOpen{}, gateCloseSeen{}, gateCandidate{}, gateResolved{}, gateFaderAtClose{};
    U64 gateId{}, gateNextId{}, gateOpenedNs{}, gateClosedNs{}, gateCloseSeq{}, gateDropped{};
    bool gateSnapValid{}, gateSnapOutside{}, gateSnapRaining{}, gateSnapCovered{}, gateSnapWet{};
    float gateSnapWetRemain{}, gateSnapHour{}, gateSnapBlend{};
    U64 gateSnapCell{};
    U32 gateSnapWeather{};
    bool goodValid{}, goodRaining{}, goodCovered{};
    float goodWetRemain{}, goodPlayTime{}, goodHour{}, goodBlend{};
    U64 goodCell{};
    U32 goodWeather{};
    U32 sunLogWeather{};
    std::uint8_t sunLogFlags{};
    bool sunLogLegacy{}, sunLogNew{};
    const char* sunLogReason{"none"};
    unsigned keyHeld{};
    Vec bend{}, rightBend{};
    bool directActive{}, directRequest{}, actionComplete{};
    Act directWant{Act::None};
    float directBlend{};
    Rot directFrom[3]{};
    Rot directFromFinger[finger::Count]{};
    Rot directFromRight[3]{};
    Rot directFromRightFinger[finger::Count]{};
    bool directRightActive{}, haveLastOutput{}, lastUsedRight{};
    Rot lastLeft[3]{}, lastLeftFinger[finger::Count]{};
    Rot lastRight[3]{}, lastRightFinger[finger::Count]{};
    Vec lastLeftPalm{}, lastRightPalm{}, lastLeftWrist{}, lastRightWrist{};
    U64 rngState{};
    U64 tick{},solved{},failed{},clamps{},solveNs{},solvePeak{};
    const char* phase="INACTIVE";
    void Phase(const char* next)
    {
        if (std::strcmp(next,phase)!=0) {
            Detail("STATE_TRANSITION {} -> {} weight={}",phase,next,fade.Weight());
            phase=next;
        }
    }
    Pose after{};
    unsigned detailLines{}, verifiedActions{};
    U64 bothApplied{}, skippedNonJobs{};
    const char* lastSkip{};
    const char* actionSource="none";
    bool Wanted() const
    {
        return rain.due || enabled || last.owned || rightLastOwned || fade.phase>0 ||
            (manualAction!=Act::None && masterEnabled.load()) ||
            gateFaderOpen || gateLoadingOpen || gateCloseSeen || (gateId && !gateResolved);
    }
    U64 NextRandom()
    {
        if (!rngState) rngState=0x9e3779b97f4a7c15ULL;
        rngState^=rngState<<7;
        rngState^=rngState>>9;
        return rngState;
    }
    float Random01()
    {
        return static_cast<float>((NextRandom()>>11)*(1.0/9007199254740992.0));
    }
    void GrantWipe(const char* source)
    {
        wipeChance=true;
        wipeChanceUntil=playTime+std::max(0.f,cfg.wetSeconds);
        wipeSource=source;
        Detail("WIPE_CHANCE tms={} source={} untilPlay={:.2f}",Now()/1000000,source,wipeChanceUntil);
    }
    void ClearWipe(const char* why)
    {
        if (!wipeChance) return;
        wipeChance=false;
        Detail("WIPE_CHANCE_CLEAR tms={} reason={} source={}",Now()/1000000,why,wipeSource);
    }
    void CancelGate(const char* why)
    {
        if (!gateId) return;
        if (gateSnapValid && gateSnapRaining)
            Note("ENTRY skip id={} reason={}",gateId,why);
        Detail("ENTRY_CANCEL tms={} id={} reason={} closeSeen={}",Now()/1000000,gateId,why,gateCloseSeen);
        gateCloseSeen=false;
        gateCandidate=false;
        gateResolved=true;
        gateLoadingOpen=false;
        gateSnapValid=false;
    }
    void DrainMenuEvents(U64 ns)
    {
        MenuGateEvent ev{};
        U64 dropCount{};
        while (g_menuGate.Pop(ev,dropCount)) {
            Detail("MENU_EVENT tms={} seq={} menu={} open={}",ev.ns/1000000,ev.seq,
                ev.kind==1?"Fader":(ev.kind==2?"Loading":"unknown"),ev.opening);
            if (ev.kind==1) {
                gateFaderOpen=ev.opening;
                continue;
            }
            if (ev.kind!=2) continue;
            if (ev.opening) {
                gateLoadingOpen=true;
                gateId=++gateNextId;
                gateOpenedNs=ev.ns;
                gateClosedNs=0;
                gateCloseSeen=false;
                gateCandidate=false;
                gateResolved=false;
                gateFaderAtClose=false;
                gateSnapValid=goodValid && (playTime-goodPlayTime)<=5.f;
                gateSnapOutside=gateSnapValid;
                gateSnapRaining=goodRaining;
                gateSnapCovered=goodCovered;
                gateSnapWet=wipeChance;
                gateSnapWetRemain=wipeChance?std::max(0.f,wipeChanceUntil-playTime):0.f;
                gateSnapHour=goodHour;
                gateSnapBlend=goodBlend;
                gateSnapCell=goodCell;
                gateSnapWeather=goodWeather;
                Detail("LOAD_OPEN tms={} id={} valid={} outside={} rain={} covered={} wet={} wetRemain={:.2f} cell={:X} weather={:X} hour={:.2f} blend={:.3f}",
                    ev.ns/1000000,gateId,gateSnapValid,gateSnapOutside,gateSnapRaining,gateSnapCovered,
                    gateSnapWet,gateSnapWetRemain,gateSnapCell,gateSnapWeather,gateSnapHour,gateSnapBlend);
            } else {
                gateLoadingOpen=false;
                if (gateId && !gateResolved) {
                    gateCloseSeen=true;
                    gateClosedNs=ev.ns;
                    gateCandidate=true;
                    gateFaderAtClose=gateFaderOpen;
                    Detail("LOAD_CLOSE tms={} id={} faderOpen={} candidate={} snapshotValid={} rain={} covered={} wet={}",
                        ev.ns/1000000,gateId,gateFaderOpen,gateCandidate,gateSnapValid,gateSnapRaining,
                        gateSnapCovered,gateSnapWet);
                }
            }
        }
        const auto dropped=dropCount;
        if (dropped!=gateDropped) {
            gateDropped=dropped;
            if (gateId && !gateResolved) {
                spdlog::warn("MENU_EVENT_DROP dropped={} id={} action=cancel_wait",dropped,gateId);
                gateCloseSeen=false;
                gateCandidate=false;
                gateResolved=true;
                gateLoadingOpen=false;
                gateFaderOpen=false;
            }
        }
        if (gateId && !gateResolved && gateLoadingOpen && !gateFaderOpen &&
            gateOpenedNs && ns>gateOpenedNs && ns-gateOpenedNs>10'000'000'000ULL) {
            spdlog::warn("MENU_EVENT_MISSING tms={} id={} reason=missing_load_close",ns/1000000,gateId);
            gateLoadingOpen=false;
            CancelGate("missing_load_close");
        }
    }
    void ResetSunCycle(const char* why)
    {
        if (!sunCycleActive && !sunAutoActive && !sunCycleWipeActive) return;
        Detail("SUN_CYCLE_RESET tms={} reason={} shadeDone={} wipeActive={}",
            Now()/1000000,why,sunCycleShadeDone,sunCycleWipeActive);
        sunCycleActive=false;
        sunCycleShadeDone=false;
        sunCycleWipeActive=false;
        sunAutoActive=false;
        sunCycleAway=false;
        sunCycleMoveStart=0.f;
        sunCycleAnchor={};
        sunCycleNext=0.f;
    }
    void AdvanceStandWindows(bool firstTick,bool moving,bool idle,bool swimStoppedEdge,
        bool autoOn,float gameDt,bool gateBusy,bool menuPaused,U64 nowNs)
    {
        if (firstTick) {
            prevMoving=moving;
            standWindow=false;
            standSeconds=0.f;
        } else if (moving) {
            if (!prevMoving) Detail("STAND_RESET tms={} reason=moving",nowNs/1000000);
            prevMoving=true;
            standWindow=false;
            standSeconds=0.f;
            standAutoUsed=false;
            entryStandGrant=false;
            entryStandGranted=false;
            entryWipeDelayUntil=0.f;
        } else if (prevMoving) {
            prevMoving=false;
            standWindow=true;
            standSeconds=0.f;
            standAutoUsed=false;
            entryStandGrant=false;
            entryStandGranted=false;
            entryWipeDelayUntil=0.f;
            Detail("STAND_BEGIN tms={} play={:.2f}",nowNs/1000000,playTime);
        } else if (standWindow) {
            standSeconds=std::min(30.f,standSeconds+gameDt);
        }
        if (entryStandGrant) {
            if (moving) {
                entryStandGrant=false;
                entryStandGranted=false;
            } else if (!menuPaused && !gateFaderOpen && !gateLoadingOpen) {
                entryStandGrant=false;
                entryStandGranted=true;
                standWindow=true;
                standSeconds=0.f;
                standAutoUsed=false;
                entryWipeDelayUntil=playTime+0.6f;
                Detail("ENTRY_STAND_WINDOW tms={} delay={:.2f}",nowNs/1000000,0.6f);
            }
        }
        if (swimStoppedEdge && idle && autoOn && !gateBusy) {
            standWindow=true;
            standSeconds=0.f;
            standAutoUsed=false;
            entryStandGrant=false;
            entryStandGranted=false;
            entryWipeDelayUntil=0.f;
            Detail("SWIM_STAND_WINDOW tms={} play={:.2f}",nowNs/1000000,playTime);
        }
    }
    bool StandStartAllowed() const { return standWindow && standSeconds<=3.0f && !standAutoUsed; }

    template<class... Args>
    void Note(fmt::format_string<Args...> format, Args&&... args)
    {
        if (logLevel.load(std::memory_order_relaxed)<=2)
            spdlog::info("{}",fmt::format(format,std::forward<Args>(args)...));
    }
    template<class... Args>
    void Detail(fmt::format_string<Args...> format, Args&&... args)
    {
        if (logLevel.load(std::memory_order_relaxed)>1) return;
        if (detailLines>=96) { ++suppressed; return; }
        ++detailLines;
        spdlog::debug("{}",fmt::format(format,std::forward<Args>(args)...));
    }
    template<class... Args>
    void Raw(fmt::format_string<Args...> format, Args&&... args)
    {
        if (logLevel.load(std::memory_order_relaxed)!=0) return;
        if (detailLines>=96) { ++suppressed; return; }
        ++detailLines;
        spdlog::trace("{}",fmt::format(format,std::forward<Args>(args)...));
    }
    void Skip(const char* why)
    {
        ++skipped;
        if (std::strcmp(why,"not_jobs")==0) ++skippedNonJobs;
        if (!lastSkip || std::strcmp(lastSkip,why)!=0)
            Detail("POSE_SKIP reason={} join={}",why,lastJoin);
        lastSkip=why;
    }
    void Flush(bool force=false)
    {
        if (logLevel.load(std::memory_order_relaxed)>1) return;
        const auto now=Now();
        if (!since) since=now;
        if (!force && now-since<cfg.seconds*1000000000ULL) return;
        if (initialized && (enabled || detailLines || pending || last.owned || rain.checks)) {
            spdlog::debug("WEATHER id={:X} valid={} outdoor={} rain={} snow={} sunny={} snowIdle={:.2f}",
                rain.current,rain.valid,rain.outside,rain.raining,rain.snowing,rain.sunny,snowIdle);
            spdlog::debug("POSE_SUM gen={} action={} apply={} both={} skip={} notJobs={} changed={} worldMismatch={} suppressed={}",
                gen,actNames[static_cast<unsigned>(action)],applied,bothApplied,skipped,skippedNonJobs,changed,worldMismatch,suppressed);
            spdlog::debug("IK_SUM frames={} failed={} clamps={} write_us={:.1f} peak_us={:.1f} ik_us={:.1f} peak_ik_us={:.1f}",
                solved,failed,clamps,totalNs/1.e3/std::max<U64>(1,applied),peakNs/1.e3,
                solveNs/1.e3/std::max<U64>(1,solved),solvePeak/1.e3);
        }
        detailLines=0; suppressed=0; lastSkip=nullptr; since=now;
    }
    void Invalidate(const char* why)
    {
        if (tree) {
            ++invalidated;
            Detail("TREE_INVALIDATED tree={:X} reason={} owned={}",tree,why,last.owned);
        }
        last.owned=false;
        pending=tree=actor=0;
        for (auto& w:writes) w.owned=false;
        for (auto& w:fingers) w={};
        for (auto& w:rightWrites) w={};
        for (auto& w:rightFingers) w={};
        rightLastOwned=false;
        rain.candidate=0;
        if (gateId && !gateResolved) CancelGate("invalidate");
        gateFaderOpen=false;
        gateLoadingOpen=false;
        gateCloseSeen=false;
        gateCandidate=false;
        gateResolved=true;
        gateId=0;
        entryStandGrant=false;
        entryStandGranted=false;
        standWindow=false;
        standSeconds=0.f;
        snowIdle=0.f;
        snowPose=false; hugPhase=0.f;
        prevMoving=false;
        wipeAutoActive=false;
        ResetSunCycle(why);
        sunQualRun=0.f;
        if (lastJoin && enabled && action!=Act::None)
            Note("ACTION stop {} reason={}",actNames[static_cast<unsigned>(action)],why);
        rain.reason=why;
        action=Act::None; actionTime=0; actionComplete=false;
        directActive=false; directRequest=false; directBlend=0; directRightActive=false;
        haveLastOutput=false; lastUsedRight=false;
        holdingDetail=false; midDetail=false;
        tick=0; bend={}; rightBend={}; arcs={}; fingerArcs={}; rightArcs={}; rightFingerArcs={};
        enabled=false; fade={}; Phase("INACTIVE");
    }
    void Dump(const char* stage,U64 id,const Pose& p)
    {
        if (detailLines>=96) { ++suppressed; return; }
        if (logLevel.load(std::memory_order_relaxed)!=0) return;
        spdlog::trace("POSE_MATRIX phase={} join={} tree={:X}",stage,id,p.tree);
        for (unsigned i=2;i<8;++i) {
            std::string row=fmt::format("    {}{} ",tags[i/2],(i&1)?'W':'L');
            for (auto f:p.values[i]) fmt::format_to(std::back_inserter(row),"{:.9g} ",f);
            spdlog::trace("{}",row);
        }
    }
    void Reset(U64 generation)
    {
        if (initialized && gen==generation) return;
        if (initialized) { Invalidate("generation"); Flush(true); }
        *this={};
        initialized=true; gen=generation;
        rngState=Now()^(U64(reinterpret_cast<Addr>(this))<<1)^(gen*0x9e3779b97f4a7c15ULL);
        if (!rngState) rngState=0x9e3779b97f4a7c15ULL;
    }
    void Poll()
    {
        const auto now=Now();
        rain.Schedule(now);
        DWORD pid{};
        GetWindowThreadProcessId(GetForegroundWindow(),&pid);
        const bool foreground=pid==GetCurrentProcessId();
        const bool blocked=MenuIsOpen();
        auto trigger=[&](unsigned a,unsigned key) {
            const auto id=static_cast<Act>(a);
            if (id==Act::Rain || id==Act::SunShade || id==Act::Hug) {
                if (manualAction==id) manualAction=Act::None;
                else manualAction=id;
            } else {
                manualAction=id;
            }
            Detail("ACTION_MANUAL id={} key={}",actNames[a],key);
        };
        int request=actionRequest.load();
        if (request>=0 && request<static_cast<int>(ActCount) && actionRequest.compare_exchange_strong(request,-1))
            trigger(static_cast<unsigned>(request),0);
        unsigned held{};
        for (unsigned a=1;a<ActCount;++a) {
            const auto key=actionKey[a].load();
            if (!key) continue;
            const unsigned vk=ActionVK(key);
            const bool pressed=vk && (GetAsyncKeyState(vk)&0x8000)!=0;
            if (pressed) held|=1u<<a;
            if (foreground && pressed && !(keyHeld&(1u<<a)) && !blocked) {
                trigger(a,key);
            }
        }
        keyHeld=held;
        const bool pressed=cfg.key && (GetAsyncKeyState(cfg.key)&0x8000)!=0;
        if (foreground && pressed && !down && !blocked) {
            rain.manual=!rain.manual;
            rain.next=0; rain.due=true;
            Note("RAIN_MANUAL bypassWeather={} vk={}",rain.manual,cfg.key);
        }
        down=pressed;
    }
};
thread_local ArmState arm;

void PoseAD(Player* self, const Record& r, float delta, bool sampled) noexcept
{
    if (!installedJoin.load() || r.confirmed!=verifiedThread.load()) return;
    try {
        auto& s=arm;
        s.Reset(r.generation);
        s.ad=r.id;
        s.adActor=Token(reinterpret_cast<Addr>(self));
        s.adValid=self && std::isfinite(delta) && delta>0;
        if (!s.pending) return;
        const auto id=std::exchange(s.pending,0);
        Pose p;
        Status status{};
        if (sampled) { p=r.pre.pose; status=r.pre.status; }
        else status=Capture(self,r.generation,p);
        if (status==Busy || status==Changed) {
            s.Skip("next_AD_unstable");
            return;
        }
        if (status==Paused) {
            s.Skip("paused_ad");
            return;
        }
        if (status!=Ok || p.tree!=s.tree || s.adActor!=s.actor) {
            s.Invalidate(status==Ok?"AD_identity":statusNames[status]);
            return;
        }
        ++s.comparisons;
        const auto d=Compare(s.after,p);
        if (d.mask&0xFC) {
            ++s.changed;
            if (s.pendingDetail || Selected(s.changed))
                s.Detail("POSE_CHANGE space={} join={} AD={} mask={:X} dL={} dW={}",
                    (d.mask&0x55)?"local_or_both":"world_only",id,r.id,d.mask,d.local,d.world);
        }
        for (unsigned i=0;i<3;++i) {
            const auto k=2*i+2;
            if (p.values[k]!=s.after.values[k]) {
                ++s.unknown;
                s.writes[i].owned=false;
            }
        }
        if (s.pendingDetail) s.Dump("next_AD_pre",id,p);
    } catch (...) { arm.last.owned=false; arm.adValid=false; }
}

struct ArmTree {
    RE::NiPointer<Object> root;
    std::array<RE::NiPointer<Object>,512> objects{};
    Object* bone[4]{};
    Object* rightBone[4]{};
    Object* finger[finger::Count]{};
    Object* rightFinger[finger::Count]{};
    bool openHand{}, rightOpenHand{}, rightAvailable{};
    unsigned count{};
    bool Has(Object* node) const
    {
        for (unsigned k=0;k<count;++k) if (objects[k].get()==node) return true;
        return false;
    }
    static bool Chain(Object* root,Object** out,const char* const* names,const char* handName,unsigned handId)
    {
        auto* node=FindBone(root,handName,handId);
        int next=3;
        for (unsigned hop=0;node && hop<64;++hop,node=node->parent) {
            if (node==root) break;
            if (next>=0 && node->name==std::string_view{names[next]}) out[next--]=node;
        }
        return node==root && next<0;
    }
    bool Gather(Player* player,const Pose& p,bool needRight)
    {
        root.reset(player->Get3D(false));
        if (!root) return false;
        auto* node=FindBone(root.get(),bones[3],0);
        int next=3;
        U64 hash=14695981039346656037ULL;
        for (unsigned hop=0;node && hop<64;++hop,node=node->parent) {
            hash=Token(hash^reinterpret_cast<Addr>(node));
            if (node==root.get()) break;
            if (next>=0 && node->name==std::string_view{bones[next]}) bone[next--]=node;
        }
        if (node!=root.get() || hash!=p.tree || next>=0 || !bone[1]->AsNode()) return false;
        rightAvailable=needRight && Chain(root.get(),rightBone,rightBones,rightBones[3],20) &&
            rightBone[1] && rightBone[1]->AsNode();
        objects[count++].reset(bone[1]);
        if (rightAvailable) objects[count++].reset(rightBone[1]);
        for (unsigned i=0;i<count;++i) {
            auto* obj=objects[i].get();
            auto* branch=obj->AsNode();
            if (!branch) continue;
            auto& children=branch->GetChildren();
            const auto n=children.free_idx();
            if (n>children.capacity() || n>1024) return false;
            for (std::uint16_t j=0;j<n;++j) {
                auto* child=children[j].get();
                if (!child) continue;
                if (count==objects.size() || child->parent!=branch || child==bone[1] ||
                    child==rightBone[1] || child==root.get() || child==bone[0] ||
                    child==rightBone[0]) return false;
                for (unsigned k=0;k<count;++k) if (objects[k].get()==child) return false;
                objects[count++].reset(child);
            }
        }
        if (!Has(bone[2]) || !Has(bone[3])) return false;
        if (rightAvailable && (!Has(rightBone[2]) || !Has(rightBone[3]))) return false;
        auto findFingers=[&](bool right,Object** out,Object* hand,bool& ok) {
            ok=true;
            const auto* names=right?finger::RightNames:finger::Names;
            for (unsigned i=0;i<finger::Count;++i) {
                auto* fingerNode=FindBone(root.get(),names[i],(right?21u:5u)+i);
                if (!fingerNode || !Has(fingerNode)) { ok=false; break; }
                auto* parent=fingerNode->parent;
                unsigned hop=0;
                while (parent && parent!=hand && hop++<8) parent=parent->parent;
                if (parent!=hand) { ok=false; break; }
                out[i]=fingerNode;
            }
        };
        findFingers(false,finger,bone[3],openHand);
        if (rightAvailable) findFingers(true,rightFinger,rightBone[3],rightOpenHand);
        return true;
    }
    void Propagate()
    {
        RE::NiUpdateData data{};
        data.flags.set(RE::NiUpdateData::Flag::kDirty,RE::NiUpdateData::Flag::kDisableCollision);
        for (unsigned i=0;i<count;++i) objects[i]->UpdateWorldData(&data);
        for (unsigned i=count;i>0;--i) objects[i-1]->UpdateWorldBound();
    }
    bool Coherent() const
    {
        for (unsigned i=1;i<4;++i) {
            const auto* b=bone[i];
            if (!b->parent) return false;
            const auto expected=b->parent->world*b->local;
            if (!(RotDiff(expected.rotate,b->world.rotate)<1.e-6f &&
                (expected.translate-b->world.translate).SqrLength()<0.01f &&
                std::abs(expected.scale-b->world.scale)<1.e-4f)) return false;
        }
        if (openHand) for (unsigned i=0;i<finger::Count;++i) {
            const auto* b=finger[i];
            if (!b || !b->parent) return false;
            const auto expected=b->parent->world*b->local;
            if (!(RotDiff(expected.rotate,b->world.rotate)<1.e-6f &&
                (expected.translate-b->world.translate).SqrLength()<0.01f &&
                std::abs(expected.scale-b->world.scale)<1.e-4f)) return false;
        }
        if (rightAvailable) for (unsigned i=1;i<4;++i) {
            const auto* b=rightBone[i];
            if (!b || !b->parent) return false;
            const auto expected=b->parent->world*b->local;
            if (!(RotDiff(expected.rotate,b->world.rotate)<1.e-6f &&
                (expected.translate-b->world.translate).SqrLength()<0.01f &&
                std::abs(expected.scale-b->world.scale)<1.e-4f)) return false;
        }
        if (rightAvailable && rightOpenHand) for (unsigned i=0;i<finger::Count;++i) {
            const auto* b=rightFinger[i];
            if (!b || !b->parent) return false;
            const auto expected=b->parent->world*b->local;
            if (!(RotDiff(expected.rotate,b->world.rotate)<1.e-6f &&
                (expected.translate-b->world.translate).SqrLength()<0.01f &&
                std::abs(expected.scale-b->world.scale)<1.e-4f)) return false;
        }
        return true;
    }
};

#include "RPAHand.h"

void ApplyArm(const Record& r, const Server& before, Addr first, U64 epoch, U64 pulse)
{
    auto& s=arm;
    {
        std::scoped_lock lock(editLock);
        ApplyEditToCfg();
    }
    const auto nowNs=Now();
    s.DrainMenuEvents(nowNs);
    const bool liveAD=std::exchange(s.adValid,false);
    if (!s.Wanted()) return;
    const bool poll=std::exchange(s.rain.due,false);
    if (poll) s.rain.next=Now()+cfg.pollNs;
    if (s.lastJoin==r.id) { ++s.duplicate; return s.Skip("repeat_join"); }
    s.lastJoin=r.id;
    if (r.post.status!=Ok || std::string_view(r.gate)!="jobs_to_idle" || r.waitCode!=0) {
        if (r.post.status==Paused) return s.Skip("paused_capture");
        if (r.post.status==Camera || r.post.status==Missing || r.post.status==Invalid ||
            r.post.status==Chain || r.post.status==Inactive) s.Invalidate(statusNames[r.post.status]);
        s.rain.candidate=0;
        return s.Skip(std::string_view(r.gate)=="jobs_to_idle" ?
            (!cfg.matrices?"matrices_disabled":statusNames[r.post.status]):r.gate);
    }
    const auto& p=r.post.pose;
    if (s.tree && (s.tree!=p.tree || s.actor!=r.post.actor)) { s.Invalidate("tree_or_actor"); return; }
    auto* player=Player::GetSingleton();
    if (!player || r.post.actor!=Token(reinterpret_cast<Addr>(player))) return s.Skip("actor_changed");
    const auto* state=player->AsActorState();
    if (!poseQueriesAvailable) return s.Skip("state_query_unverified");
    auto& env=s.rain;
    auto* cell=player->GetParentCell();
    if (!cell) { s.Invalidate("cell_missing"); env.cell=0; return s.Skip("cell_missing"); }
    const auto cellKey=Token(reinterpret_cast<Addr>(cell))^cell->GetFormID();
    if (env.ChangeCell(cellKey,nowNs)) {
        s.Detail("CELL_CHANGED id={:X} cooldownMs={}",cellKey,cfg.cellNs/1000000);
    }
    if (poll || env.due) env.Sample(player,cell,nowNs);
    const bool autoOn=autoWeather.load();
    const bool masterOn=masterEnabled.load();
    const bool swimmingNow=state && state->IsSwimming();
    const bool swimStoppedEdge=s.swimming && !swimmingNow;
    s.swimming=swimmingNow;

    if (env.valid && env.outside) {
        if (env.raining) {
            s.wasRaining=true;
            s.ClearWipe("raining");
        } else if (s.wasRaining) {
            s.wasRaining=false;
            if (autoOn) s.GrantWipe("rain_stop");
        }
    }
    if (swimStoppedEdge && autoOn) s.GrantWipe("swim_stop");
    if (!autoOn || !masterOn) s.ClearWipe("auto_off");
    if (auto* sky=weatherAvailable ? RE::Sky::GetSingleton() : nullptr; sky && sky->flags.any(RE::Sky::Flags::kFastTravel)) {
        if (s.gateId && !s.gateResolved) s.CancelGate("fast_travel");
        s.ClearWipe("fast_travel");
    }

    if (const auto unsafe=UnsafeAction(player,state)) {
        s.Invalidate(unsafe);
        return s.Skip(unsafe);
    }
    const bool rawMoving=player->IsMoving();
    const bool walk=state->IsWalking(),run=state->IsRunning();
    const bool moving=(walk || run) && rawMoving;
    const bool idle=!rawMoving;
    const bool poseMotion=moving || idle;
    const bool sneak=state->IsSneaking() || state->actorState2.forceSneak;
    const bool sprint=state->IsSprinting();
    if (poseMotion) ++env.moves;

    if (s.gateId && s.gateCloseSeen && !s.gateResolved) {
        auto* sky=weatherAvailable ? RE::Sky::GetSingleton() : nullptr;
        if (sky && sky->flags.any(RE::Sky::Flags::kFastTravel)) {
            s.CancelGate("fast_travel");
            s.ClearWipe("fast_travel");
        } else if (!cell->IsInteriorCell()) {
            s.CancelGate("destination_exterior");
        } else if (!player->Get3D(false)) {
            if (s.gateClosedNs && nowNs>s.gateClosedNs && nowNs-s.gateClosedNs>5'000'000'000ULL) s.CancelGate("target_timeout");
        } else if (!s.gateSnapValid || !s.gateSnapOutside || !s.gateSnapRaining) {
            s.CancelGate("snapshot_not_raining");
        } else {
            const bool late=!s.gateFaderOpen;
            s.gateResolved=true;
            s.gateCloseSeen=false;
            s.gateCandidate=false;
            s.Note("ENTRY id={} rain=true covered={} late={} faderAtClose={}",
                s.gateId,s.gateSnapCovered,late,s.gateFaderAtClose);
            s.Detail("ENTRY_CONFIRM tms={} id={} oldCell={:X} newCell={:X} snapWet={} snapshotAge={:.2f}",
                nowNs/1000000,s.gateId,s.gateSnapCell,env.cell,s.gateSnapWet,s.playTime-s.goodPlayTime);
            s.rainOn=false;
            s.wasRaining=false;
            s.rain.candidate=0;
            s.goodValid=false;
            s.goodRaining=false;
            if (s.manualAction==Act::Rain) s.manualAction=Act::None;
            s.GrantWipe("entry");
            s.entryStandGrant=true;
            s.entryStandGranted=false;
        }
    }

    const bool rainWas=s.rainOn;
    const auto stop=env.Check(poseMotion,sneak,sprint,nowNs,s.rainOn);
    const auto reason=stop?stop:env.manual?"manual":(moving?"rain_motion":"rain_idle");
    if (rainWas!=(!stop))
        s.Detail("RAIN_STATE rain={} reason={} snow={} outdoor={} manual={} cell={:X}",
            !stop,reason,env.snowing,env.outside,env.manual,env.cell);
    else if (!env.reason || std::strcmp(env.reason,reason)!=0)
        s.Detail("RAIN_STATE reason={} rain={} snow={} outdoor={} manual={} walk={} run={} moving={} idle={} sneak={} sprint={} cell={:X}",
            reason,env.raining,env.snowing,env.outside,env.manual,walk,run,moving,idle,sneak,sprint,env.cell);
    env.reason=reason;
    s.rainOn=!stop;

    if (env.valid && env.outside) {
        s.goodValid=true;
        s.goodRaining=env.raining;
        s.goodCovered=s.rainOn;
        s.goodWetRemain=s.wipeChance?std::max(0.f,s.wipeChanceUntil-s.playTime):0.f;
        s.goodPlayTime=s.playTime;
        s.goodHour=env.hour;
        s.goodBlend=env.fraction;
        s.goodCell=env.cell;
        s.goodWeather=env.current;
    }

    const auto elapsed=s.tick?std::min(0.1f,float(nowNs-s.tick)*1.e-9f):0.f;
    const bool firstTick=s.tick==0;
    s.tick=nowNs;
    if (firstTick) s.movePhase=moving?1.f:0.f;
    else s.movePhase=std::clamp(s.movePhase+(moving?1.f:-1.f)*elapsed/std::max(0.05f,cfg.modeSeconds),0.f,1.f);

    const bool menuPaused=MenuIsOpen();
    const bool gateBusy=s.gateFaderOpen || s.gateLoadingOpen ||
        (s.gateId && s.gateCloseSeen && !s.gateResolved);
    const float gameDt=(menuPaused||gateBusy)?0.f:elapsed;
    s.playTime+=gameDt;

    s.AdvanceStandWindows(firstTick,moving,idle,swimStoppedEdge,autoOn,gameDt,gateBusy,menuPaused,nowNs);

    const bool snowStanding=autoOn && masterOn && env.valid && env.outside &&
        env.snowing && !env.raining && idle && !sneak && !sprint && !gateBusy;
    if (snowStanding) s.snowIdle=std::min(1.f,s.snowIdle+gameDt);
    else s.snowIdle=0.f;

    if (s.wipeChance && s.playTime>=s.wipeChanceUntil) s.ClearWipe("expired");

    if (env.sunny) s.sunQualRun+=gameDt;
    else s.sunQualRun=0.f;

    auto endSunAuto=[&](const char* why) {
        if (!s.sunAutoActive) return;
        s.sunAutoActive=false;
        s.sunCycleNext=s.playTime+15.f;
        if (std::strcmp(why,"expired")==0) s.sunCycleShadeDone=true;
        s.Detail("SUN_END tms={} reason={} cooldown={:.2f} shadeDone={}",nowNs/1000000,why,15.f,s.sunCycleShadeDone);
    };
    if (s.sunAutoActive && (!env.sunny || s.playTime>=s.sunHoldUntil || moving || sneak || sprint || !autoOn || !masterOn))
        endSunAuto(env.sunny?(moving?"moving":(sneak?"sneak":(sprint?"sprint":"expired"))):"weather");

    if (s.enabled && s.action!=Act::None) {
        const float previous=s.actionTime;
        s.actionTime+=gameDt;
        const auto ai=static_cast<unsigned>(s.action);
        const float actionEnd=ai<ActCount?std::max(0.2f,cfg.act[ai].duration):0.f;
        if (ai<ActCount && cfg.act[ai].freeze>0.f && previous<actionEnd && s.actionTime>=actionEnd)
            s.Detail("ACTION_FREEZE action={} for={:.2f}s",actNames[ai],cfg.act[ai].freeze);
        if (ai<ActCount && actOneShot[ai] && !s.actionComplete &&
            s.actionTime>=actionEnd+std::max(0.f,cfg.act[ai].freeze)) {
            s.actionComplete=true;
            if (s.manualAction==s.action) s.manualAction=Act::None;
        }
    }

    if (s.sunCycleWipeActive && s.action==Act::Wipe && s.actionComplete) {
        s.sunCycleWipeActive=false;
        s.sunCycleNext=s.playTime+15.f;
        s.Detail("SUN_CYCLE_WIPE_END tms={} next=15.00",nowNs/1000000);
    }

    if (s.sunCycleActive) {
        if (!autoOn) s.ResetSunCycle("auto_off");
        else if (!masterOn) s.ResetSunCycle("master_off");
        else if (!env.sunny) s.ResetSunCycle(env.sunReason);
        else if (sneak) s.ResetSunCycle("sneak");
        else if (sprint) s.ResetSunCycle("sprint");
        else {
            const Vec pos=player->GetPosition();
            if (moving) {
                if (!s.sunCycleAway) {
                    s.sunCycleAway=true;
                    s.sunCycleMoveStart=s.playTime;
                    s.Detail("SUN_CYCLE_AWAY tms={} play={:.2f}",nowNs/1000000,s.playTime);
                }
                const float moved=(pos-s.sunCycleAnchor).Length();
                const float movedFor=s.playTime-s.sunCycleMoveStart;
                if (moved>300.f || movedFor>=3.f) {
                    s.Detail("SUN_CYCLE_MOVE_LIMIT tms={} moved={:.1f} seconds={:.2f}",nowNs/1000000,moved,movedFor);
                    s.ResetSunCycle("move_limit");
                }
            } else if (s.sunCycleAway) {
                const float moved=(pos-s.sunCycleAnchor).Length();
                const float movedFor=s.playTime-s.sunCycleMoveStart;
                if (SunCycleMoveWithinLimits(movedFor,moved)) {
                    s.sunCycleAway=false;
                    s.sunCycleAnchor=pos;
                    s.Detail("SUN_CYCLE_RETURN tms={} moved={:.1f} seconds={:.2f}",nowNs/1000000,moved,movedFor);
                } else s.ResetSunCycle("move_limit");
            } else {
                s.sunCycleAnchor=pos;
            }
        }
    }

    const bool standAllowed=s.StandStartAllowed() && !moving;
    const bool canStartAction=s.fade.phase<=0.f || (s.enabled && s.fade.phase>=1.f);
    const bool wipeCanStart=autoOn && s.wipeChance && standAllowed && canStartAction &&
        s.playTime>=s.entryWipeDelayUntil && !env.raining;
    const bool sunWindowStart=autoOn && env.sunny && !s.sunCycleActive && standAllowed &&
        s.standSeconds>=0.3f && s.sunQualRun>=1.0f;
    const bool sunFirstRetry=autoOn && env.sunny && idle && s.sunCycleActive && !s.sunCycleShadeDone &&
        s.playTime>=s.sunCycleNext && s.sunQualRun>=1.0f;
    const bool sunFirstCanStart=canStartAction && !s.sunAutoActive && !sneak && !sprint && (sunWindowStart || sunFirstRetry);
    const bool sunCycleWipeCanStart=canStartAction && autoOn && env.sunny && idle && !sneak && !sprint &&
        s.sunCycleActive && s.sunCycleShadeDone && !s.sunCycleWipeActive &&
        s.playTime>=s.sunCycleNext && s.sunQualRun>=1.0f;

    if (logLevel.load(std::memory_order_relaxed)<=1) {
        const char* sunReject="none";
        if (!masterOn) sunReject="master_off";
        else if (!autoOn) sunReject="auto_off";
        else if (!env.sunny) sunReject=env.sunReason;
        else if (s.sunAutoActive) sunReject="playing";
        else if (s.sunCycleActive && s.sunCycleShadeDone) {
            if (s.sunCycleWipeActive) sunReject="playing";
            else if (s.playTime<s.sunCycleNext) sunReject="cooldown";
            else if (s.sunQualRun<1.0f) sunReject="qualifying";
            else if (wipeCanStart) sunReject="wipe_priority";
            else if (sunCycleWipeCanStart) sunReject="ready_wipe";
            else if (s.sunCycleAway) sunReject="moving_grace";
            else sunReject="blocked";
        } else if (s.sunCycleActive) {
            if (s.playTime<s.sunCycleNext) sunReject="cooldown";
            else if (s.sunQualRun<1.0f) sunReject="qualifying";
            else if (sunFirstCanStart) sunReject="ready_first";
            else if (s.sunCycleAway) sunReject="moving_grace";
            else sunReject="blocked";
        } else {
            if (s.sunQualRun<1.0f) sunReject="qualifying";
            else if (wipeCanStart) sunReject="wipe_priority";
            else if (sunFirstCanStart) sunReject="ready";
            else if (!s.standWindow) sunReject="no_stand_window";
            else if (s.standSeconds>3.0f) sunReject="window_expired";
            else if (s.standAutoUsed) sunReject="stand_used";
            else if (s.standSeconds<0.3f) sunReject="confirm";
            else sunReject="blocked";
        }

        const bool sunLogChanged=s.sunLogWeather!=env.current || s.sunLogFlags!=env.sunFlags ||
            s.sunLogLegacy!=env.sunnyLegacy || s.sunLogNew!=env.sunny ||
            std::strcmp(s.sunLogReason,env.sunReason)!=0;
        s.sunLogClock+=gameDt;
        if (sunLogChanged || (env.sunny && s.sunLogClock>=2.f)) {
            s.Detail("SUN_CHECK tms={} hour={:.2f} weather={:X} last={:X} blend={:.3f} flags={:02X}/{:02X} damage={} glare={} rain={} snow={} legacy={} new={} reason={}",
                nowNs/1000000,env.hour,env.current,env.previous,env.fraction,
                unsigned(env.sunFlags),unsigned(env.sunPreviousFlags),int(env.sunDamage),
                int(env.sunGlare),env.raining,env.snowing,env.sunnyLegacy,env.sunny,
                env.sunReason);
            s.Detail("SUN_GATE stand={:.2f} window={} used={} qual={:.2f} cooldown={:.2f} reject={} cycle={} shadeDone={} cycleWipe={} away={}",
                s.standSeconds,s.standWindow,s.standAutoUsed,s.sunQualRun,
                std::max(0.f,s.sunCycleNext-s.playTime),sunReject,
                s.sunCycleActive,s.sunCycleShadeDone,s.sunCycleWipeActive,s.sunCycleAway);
            s.sunLogClock=0.f;
            s.sunLogWeather=env.current;
            s.sunLogFlags=env.sunFlags;
            s.sunLogLegacy=env.sunnyLegacy;
            s.sunLogNew=env.sunny;
            s.sunLogReason=env.sunReason;
        }
    }

    bool wetWipeChosen=false, sunCycleWipeChosen=false;
    bool wantSnow=false;
    Act want=Act::None;
    if (masterOn) {
        if (s.manualAction!=Act::None) want=s.manualAction;
        else if (s.rainOn) want=Act::Rain;
        else if (autoOn) {
            if (s.action==Act::Wipe && s.enabled && (s.wipeAutoActive || s.sunCycleWipeActive) && !s.actionComplete) {
                want=Act::Wipe;
            } else if (wipeCanStart) {
                want=Act::Wipe;
                wetWipeChosen=true;
            } else if (s.sunAutoActive) {
                want=Act::SunShade;
            } else if (sunCycleWipeCanStart) {
                want=Act::Wipe;
                sunCycleWipeChosen=true;
            } else if (sunFirstCanStart) {
                s.sunAutoActive=true;
                s.standAutoUsed=true;
                s.sunCycleActive=true;
                s.sunCycleShadeDone=false;
                s.sunCycleWipeActive=false;
                s.sunCycleAway=false;
                s.sunCycleMoveStart=0.f;
                s.sunCycleAnchor=player->GetPosition();
                s.sunCycleNext=0.f;
                const float hold=4.f*(0.75f+0.5f*s.Random01());
                s.sunHoldUntil=s.playTime+hold;
                s.Detail("SUN_GESTURE tms={} action=SunShade hold={:.2f} stand={:.2f} qual={:.2f} cooldown={:.2f}",
                    nowNs/1000000,hold,s.standSeconds,s.sunQualRun,0.f);
                want=Act::SunShade;
            } else if (snowStanding) {
                if (s.snowIdle>=0.35f) want=Act::Hug;
                else if (s.snowPose && s.enabled && s.action==Act::Rain) want=Act::Rain;
                wantSnow=want!=Act::None;
            } else if (env.valid && env.outside && env.snowing && !env.raining && !idle && !gateBusy) {
                want=Act::Rain;
                wantSnow=true;
            }
        }
    }
    if (sneak || sprint) {
        if (want==Act::Wipe) { s.wipeAutoActive=false; s.sunCycleWipeActive=false; }
        want=Act::None;
    }
    if (moving && (want==Act::Wipe || want==Act::SunShade || want==Act::Hug)) {
        if (s.manualAction==want) s.manualAction=Act::None;
        if (want==Act::SunShade) endSunAuto("moving");
        if (want==Act::Wipe) {
            if (s.sunCycleWipeActive) {
                s.sunCycleWipeActive=false;
                s.sunCycleNext=s.playTime+15.f;
            }
            s.wipeAutoActive=false;
        }
        want=Act::None;
    }
    const bool directAllowed=masterOn && !sneak && !sprint &&
        !(moving && (s.action==Act::Wipe || s.action==Act::SunShade));
    if (s.directActive && s.directBlend<1.f && directAllowed) want=s.action;
    if (s.sunAutoActive && want!=Act::SunShade) endSunAuto("preempted");

    if (want==Act::Wipe && s.action!=Act::Wipe) {
        if (s.manualAction==Act::Wipe) {
            s.Detail("WIPE_START tms={} source=manual stand={:.2f} play={:.2f}",
                nowNs/1000000,s.standSeconds,s.playTime);
            s.wipeChance=false;
            s.standAutoUsed=true;
            s.wipeAutoActive=false;
            s.sunCycleWipeActive=false;
        } else if (wetWipeChosen && s.wipeChance) {
            s.Detail("WIPE_START tms={} source={} stand={:.2f} play={:.2f}",
                nowNs/1000000,s.wipeSource,s.standSeconds,s.playTime);
            s.wipeChance=false;
            s.standAutoUsed=true;
            s.wipeAutoActive=true;
        } else if (sunCycleWipeChosen) {
            s.Detail("WIPE_START tms={} source=sun_cycle stand={:.2f} play={:.2f}",
                nowNs/1000000,s.standSeconds,s.playTime);
            s.sunCycleWipeActive=true;
        }
    }
    if (s.action==Act::Wipe && want!=Act::Wipe) {
        s.wipeAutoActive=false;
        if (s.sunCycleWipeActive) {
            s.sunCycleWipeActive=false;
            s.sunCycleNext=s.playTime+15.f;
        }
    }
    if (want==Act::SunShade && s.action!=Act::SunShade && s.manualAction==Act::None)
        s.standAutoUsed=true;

    const bool enabledBefore=s.enabled;
    const auto actionBefore=s.action;
    auto sourceFor=[&](Act id) -> const char* {
        if (s.manualAction==id) return "manual";
        if (id==Act::Hug) return "snow_idle";
        if (id==Act::Rain) return s.rainOn?reason:"snow_motion";
        if (id==Act::SunShade) return "sun";
        return s.sunCycleWipeActive?"sun_cycle":s.wipeSource;
    };
    wantSnow=wantSnow && !s.directActive && (want==Act::Hug || want==Act::Rain);
    const bool switchSnow=wantSnow && s.snowPose && s.fade.phase>0.f && want!=s.action &&
        (s.action==Act::Hug || s.action==Act::Rain);
    if (switchSnow) {
        s.enabled=true;
        s.directRequest=false;
        s.action=want; s.actionTime=0.f; s.actionComplete=false;
        s.holdingDetail=false; s.midDetail=false; s.firstDetail=true;
        s.actionSource=sourceFor(want);
        s.Note("ACTION switch {} -> {} source={}",actNames[static_cast<unsigned>(actionBefore)],
            actNames[static_cast<unsigned>(want)],s.actionSource);
    } else if (s.fade.phase<=0.f) {
        s.directRequest=false; s.directActive=false; s.directBlend=0;
        if (want!=s.action) {
            s.action=want; s.actionTime=0; s.actionComplete=false;
            s.holdingDetail=false; s.midDetail=false;
        }
        s.enabled=want!=Act::None;
    } else if (want!=s.action) {
        const bool allowDirect=want!=Act::Hug && s.action!=Act::Hug &&
            !(s.snowPose && (s.hugPhase>0.f || s.rightLastOwned));
        if (s.enabled && s.fade.phase>=1.f && want!=Act::None && allowDirect) {
            s.directRequest=true; s.directWant=want; s.enabled=true;
        } else {
            s.directRequest=false; s.enabled=false;
        }
    } else {
        s.directRequest=false;
        s.enabled=want!=Act::None;
    }
    if (s.enabled && s.action==want && !s.directActive) {
        if (wantSnow && (!s.snowPose || s.fade.phase<=0.f))
            s.hugPhase=want==Act::Hug?1.f:0.f;
        s.snowPose=wantSnow;
    }
    if (s.snowPose && s.action==Act::Rain) s.movePhase=1.f;
    if (s.enabled && s.action==Act::Rain && want==s.action && !s.directActive)
        s.actionSource=sourceFor(s.action);
    if (!switchSnow && enabledBefore && (!s.enabled || actionBefore!=s.action) && actionBefore!=Act::None) {
        const bool snow=actionBefore==Act::Hug || std::strcmp(s.actionSource,"snow_motion")==0;
        const char* why=!masterOn?"disabled":sneak?"sneak":sprint?"sprint":
            (s.actionComplete && actionBefore==Act::Wipe)?"complete":
            (actionBefore!=Act::Rain && rawMoving)?"moving":
            (std::strcmp(s.actionSource,"manual")==0 && s.manualAction==Act::None)?"manual_off":
            !autoOn?"auto_off":want!=Act::None?"switch":
            !env.outside?"interior":!env.valid?"weather_unknown":
            snow?(gateBusy?"loading":!env.snowing?"snow_end":idle?"standing":"released"):
            actionBefore==Act::Rain?reason:
            actionBefore==Act::SunShade && s.sunCycleShadeDone?"complete":"released";
        s.Note("ACTION stop {} reason={}",actNames[static_cast<unsigned>(actionBefore)],why);
    }
    if (!switchSnow && s.enabled && (!enabledBefore || actionBefore!=s.action)) {
        s.firstDetail=true;
        s.actionSource=sourceFor(s.action);
        s.Note("ACTION start {} source={}",actNames[static_cast<unsigned>(s.action)],s.actionSource);
    }
    if (!s.enabled && s.fade.phase<=0 && !s.last.owned) return;
    if (!liveAD || s.adActor!=r.post.actor || !linked[Update].load()) {
        if (s.ad && !liveAD) ++s.duplicate;
        return s.Skip("no_fresh_AD");
    }
    if (pulse!=Pulse(player,s.gen) || !linked[Animation].load()) return s.Skip("no_returned_7D");
    const auto start=Now();
    ArmTree tree;
    const float hugEnd=s.action==Act::Hug?1.f:0.f;
    float nextHug=s.snowPose?s.hugPhase:hugEnd;
    if (s.snowPose && s.enabled && gameDt>0.f) {
        const float step=gameDt/std::max(.05f,cfg.directSeconds);
        const float delta=hugEnd-nextHug;
        nextHug=std::abs(delta)<=step+1.e-6f?hugEnd:nextHug+std::clamp(delta,-step,step);
    }
    const float hugMix=std::clamp(nextHug*nextHug*(3.f-2.f*nextHug),0.f,1.f);
    const bool needRight=nextHug>0.f || s.rightLastOwned || s.directRightActive;
    if (!tree.Gather(player,p,needRight)) { s.Invalidate("subtree"); return s.Skip("subtree"); }
    if (!tree.Coherent()) return s.Skip("world_not_ready");
    s.tree=p.tree; s.actor=r.post.actor;
    auto next=s.fade;
    next.Step(s.enabled,elapsed,cfg.raise,cfg.lower);
    const float weight=next.Weight();
    const bool release=!s.enabled && weight<=0;
    ChainPose chain,rightChain;
    bool anySelf=false,anyFresh=false;
    Transform current[3]{};
    for (unsigned i=0;i<3;++i) {
        current[i]=tree.bone[i+1]->local;
        if (Copy(current[i])!=p.values[2*i+2] || !(current[i].scale>0)) return s.Skip("base_changed_or_invalid");
        auto& memo=s.writes[i];
        if (!s.last.owned) memo.owned=false;
        const auto decision=memo.Decide(current[i],!release);
        if (decision==Decision::Ambiguous) return s.Skip("possible_residue_source_unknown");
        const bool ours=decision==Decision::Retained || decision==Decision::Restore;
        if (!ours && memo.owned) { memo.owned=false; ++s.unknown; }
        chain.base[i]=ours?memo.base:current[i];
        if (ours) anySelf=true;
        else anyFresh=true;
    }
    unsigned actionIndex=static_cast<unsigned>(s.action);
    const float hugCurl=cfg.act[static_cast<unsigned>(Act::Hug)].curl;
    const float fingerCurl=s.snowPose?hugCurl*hugMix:
        actionIndex<ActCount && s.action!=Act::SunShade?cfg.act[actionIndex].curl:0.f;
    Transform fingerCurrent[finger::Count]{},fingerBase[finger::Count]{},fingerOut[finger::Count]{};
    bool anyFingerOwned=false,anyFingerWrite=false;
    const auto& open=finger::OpenRot();
    if (tree.openHand) {
        for (unsigned i=0;i<finger::Count;++i) {
            auto* node=tree.finger[i];
            fingerCurrent[i]=node->local;
            if (!Rotation(fingerCurrent[i].rotate) || !(fingerCurrent[i].scale>0))
                return s.Skip("finger_base_invalid");
            auto& memo=s.fingers[i];
            const bool ours=memo.owned && Copy(fingerCurrent[i])==Copy(memo.output);
            fingerBase[i]=ours?memo.base:fingerCurrent[i];
            anyFingerOwned|=ours;
            fingerOut[i]=fingerCurrent[i];
            if (!release) {
                fingerOut[i].rotate=ik::Blend(fingerBase[i].rotate,finger::Curl(open[i],fingerCurl),weight,&s.fingerArcs[i]);
                if (!Rotation(fingerOut[i].rotate)) return s.Skip("finger_blend");
            } else if (ours) {
                fingerOut[i].rotate=fingerBase[i].rotate;
            }
            anyFingerWrite|=Copy(fingerOut[i])!=Copy(fingerCurrent[i]);
        }
    } else if (!s.fingerWarned) {
        s.fingerWarned=true;
        spdlog::warn("OPEN_HAND_UNAVAILABLE join={}",r.id);
    }
    const bool useRight=nextHug>0.f || (release && s.rightLastOwned);
    const bool handBack=!useRight && s.rightLastOwned && !s.directRightActive;
    const float rightWeight=weight*hugMix;
    Transform rightCurrent[3]{},rightFingerCurrent[finger::Count]{};
    Transform rightFingerBase[finger::Count]{},rightFingerOut[finger::Count]{};
    bool anyRightSelf=false,anyRightFingerOwned=false,anyRightFingerWrite=false;
    if (tree.rightAvailable) {
        for (unsigned i=0;i<3;++i) {
            rightCurrent[i]=tree.rightBone[i+1]->local;
            if (!Rotation(rightCurrent[i].rotate) || !(rightCurrent[i].scale>0))
                return s.Skip("right_base_invalid");
            auto& memo=s.rightWrites[i];
            if (!s.rightLastOwned) memo.owned=false;
            const auto decision=memo.Decide(rightCurrent[i],!release && !handBack);
            const bool ours=decision==Decision::Retained || decision==Decision::Restore;
            if (decision==Decision::Ambiguous) return s.Skip("right_residue_source_unknown");
            if (!ours && memo.owned) memo.owned=false;
            rightChain.base[i]=ours?memo.base:rightCurrent[i];
            anyRightSelf|=ours;
        }
        if (tree.rightOpenHand) {
            const auto& rightOpen=finger::RightOpenRot();
            for (unsigned i=0;i<finger::Count;++i) {
                auto* node=tree.rightFinger[i];
                rightFingerCurrent[i]=node->local;
                if (!Rotation(rightFingerCurrent[i].rotate) || !(rightFingerCurrent[i].scale>0))
                    return s.Skip("right_finger_base_invalid");
                auto& memo=s.rightFingers[i];
                const bool ours=memo.owned && Copy(rightFingerCurrent[i])==Copy(memo.output);
                rightFingerBase[i]=ours?memo.base:rightFingerCurrent[i];
                anyRightFingerOwned|=ours;
                rightFingerOut[i]=rightFingerCurrent[i];
                if (!release && useRight) {
                    rightFingerOut[i].rotate=ik::Blend(rightFingerBase[i].rotate,
                        finger::Curl(rightOpen[i],hugCurl),rightWeight,&s.rightFingerArcs[i]);
                    if (!Rotation(rightFingerOut[i].rotate)) return s.Skip("right_finger_blend");
                } else if (ours && (release || handBack)) {
                    rightFingerOut[i].rotate=rightFingerBase[i].rotate;
                }
                anyRightFingerWrite|=Copy(rightFingerOut[i])!=Copy(rightFingerCurrent[i]);
            }
        } else if (!s.rightFingerWarned) {
            s.rightFingerWarned=true;
            spdlog::warn("RIGHT_OPEN_HAND_UNAVAILABLE join={}",r.id);
        }
    } else if (needRight) return s.Skip("right_arm_unavailable");
    if (anySelf) {
        ++s.self; ++s.reused;
        if (Selected(s.self)) s.Detail("SELF_WRITE_DETECTED BASE_REUSED join={}",r.id);
    }
    if (anyFresh) ++s.fresh;
    const bool anyOwned=anySelf||anyFingerOwned||anyRightSelf||anyRightFingerOwned;
    auto finish=[&](){
        s.Detail("POSE_RELEASE mode={} join={}",anyOwned?"restore_matching":"yield",r.id);
        if (anyOwned) ++s.restored; else ++s.yielded;
        s.snowPose=false; s.hugPhase=0.f;
        s.fade={}; s.Phase("INACTIVE"); s.tick=0; s.bend={}; s.rightBend={};
        s.arcs={}; s.fingerArcs={}; s.rightArcs={}; s.rightFingerArcs={};
        s.last.owned=false; s.rightLastOwned=false;
        s.action=Act::None; s.actionTime=0; s.actionComplete=false;
        s.directActive=false; s.directRequest=false; s.directBlend=0; s.directRightActive=false;
        s.haveLastOutput=false; s.lastUsedRight=false;
        s.holdingDetail=false; s.midDetail=false;
        for (auto& w:s.writes) w={};
        for (auto& w:s.fingers) w={};
        for (auto& w:s.rightWrites) w={};
        for (auto& w:s.rightFingers) w={};
    };
    if (release && !anyOwned) { finish(); return; }
    auto fail=[&](const char* why){
        if (Selected(++s.failed)) spdlog::warn("IK_FAIL reason={} join={}",why,r.id);
        s.Skip(why);
    };
    const auto solveStart=Now();
    Transform output[3]{}, rightOutput[3]{};
    ik::Solution sol{}, rightSol{};
    float twistRaw{}, twistApplied{}, twistLimit{};
    BodyFrame body;
    Target goal, rightGoal;
    bool useRightNow=useRight;
    bool rightHandled=false;
    if (!release) {
        if (!chain.Rebuild(tree)) return fail("length_or_basis");
        body.scale=(chain.a+chain.b)/38.880676f;
        if (!body.Read(tree)) return fail("body_read");
        const float leftPalm=4.f*tree.bone[3]->world.scale;
        const float rightPalm=tree.rightAvailable?4.f*tree.rightBone[3]->world.scale:leftPalm;
        auto buildGoal=[&](Act id,float time,Target& leftOut,Target& rightOut,bool& leftUsed,bool& rightUsed) {
            leftUsed=rightUsed=false;
            if (id==Act::SunShade) {
                const HandShape shape{cfg.moveHeight,cfg.moveForward,cfg.moveLeft,cfg.inward};
                leftUsed=leftOut.Build(body,leftPalm,shape,false);
                return leftUsed;
            }
            if (id==Act::None || id==Act::Rain) {
                const HandShape shape{
                    cfg.height+(cfg.moveHeight-cfg.height)*s.movePhase,
                    cfg.forward+(cfg.moveForward-cfg.forward)*s.movePhase,
                    cfg.left+(cfg.moveLeft-cfg.left)*s.movePhase,
                    cfg.inward};
                leftUsed=leftOut.Build(body,leftPalm,shape,false);
                return leftUsed;
            }
            return BuildActionGoal(id,time,body,leftPalm,rightPalm,leftOut,rightOut,leftUsed,rightUsed);
        };
        const auto sc=body.scale;
        const auto headCenter=body.head+body.up*(3.f*sc);
        const Vec trunk=body.neck-body.chest;
        const float trunkLen=trunk.Length();
        const Vec trunkDir=trunkLen>0.01f?trunk*(1.f/trunkLen):Vec{};
        auto clearPoint=[&](const Vec& p) {
            if ((p-headCenter).Length()<5.f*sc) return false;
            if ((p-body.chest).Length()<6.f*sc) return false;
            if (trunkLen>0.01f) {
                const float along=std::clamp((p-body.chest).Dot(trunkDir),0.f,trunkLen);
                if ((p-(body.chest+trunkDir*along)).Length()<6.f*sc) return false;
            }
            return true;
        };
        bool directStarted=false;
        if (s.directRequest) {
            s.directRequest=false;
            const auto fromAct=s.action;
            const auto toAct=s.directWant;
            Target nextLeft,nextRight;
            bool nextUsesLeft=false,nextUsesRight=false;
            bool built=toAct!=Act::None && toAct!=fromAct &&
                buildGoal(toAct,0.f,nextLeft,nextRight,nextUsesLeft,nextUsesRight);
            built=built && nextUsesLeft && (!nextUsesRight || tree.rightAvailable);
            bool safe=built && s.enabled && weight>=1.f && s.haveLastOutput;
            if (safe) {
                for (const float t:{0.25f,0.5f,0.75f}) {
                    const Vec lc=s.lastLeftPalm+(nextLeft.center-s.lastLeftPalm)*t;
                    const Vec lw=s.lastLeftWrist+(nextLeft.hand-s.lastLeftWrist)*t;
                    if (!clearPoint(lc)||!clearPoint(lw)) { safe=false; break; }
                    if (nextUsesRight) {
                        const Vec rPalm=s.lastUsedRight?s.lastRightPalm:(tree.rightBone[3]->world*Vec{0,0,4});
                        const Vec rWrist=s.lastUsedRight?s.lastRightWrist:tree.rightBone[3]->world.translate;
                        const Vec rc=rPalm+(nextRight.center-rPalm)*t;
                        const Vec rw=rWrist+(nextRight.hand-rWrist)*t;
                        if (!clearPoint(rc)||!clearPoint(rw)) { safe=false; break; }
                    }
                }
            }
            if (safe) {
                const bool oldUsedRight=s.lastUsedRight;
                const bool newUsedRight=nextUsesRight;
                s.snowPose=false;
                s.action=toAct; s.actionTime=0; s.actionComplete=false;
                s.holdingDetail=false; s.midDetail=false;
                for (unsigned i=0;i<3;++i) s.directFrom[i]=s.lastLeft[i];
                for (unsigned i=0;i<finger::Count;++i) s.directFromFinger[i]=s.lastLeftFinger[i];
                s.directRightActive=oldUsedRight||newUsedRight;
                for (unsigned i=0;i<3;++i)
                    s.directFromRight[i]=oldUsedRight?s.lastRight[i]:rightCurrent[i].rotate;
                for (unsigned i=0;i<finger::Count;++i)
                    s.directFromRightFinger[i]=oldUsedRight?s.lastRightFinger[i]:rightFingerCurrent[i].rotate;
                s.directActive=true; s.directBlend=0; s.firstDetail=true;
                actionIndex=static_cast<unsigned>(s.action);
                useRightNow=false;
                directStarted=true;
                s.actionSource=sourceFor(toAct);
                s.Note("ACTION switch {} -> {} source={}",actNames[static_cast<unsigned>(fromAct)],actNames[actionIndex],s.actionSource);
            } else {
                s.enabled=false;
                spdlog::warn("DIRECT_FALLBACK from={} to={} last={} owned={}",actNames[static_cast<unsigned>(fromAct)],
                    actNames[static_cast<unsigned>(toAct)],s.haveLastOutput,anySelf);
                return s.Skip("direct_fallback");
            }
        }
        if (directStarted) {
            const float curl=s.action==Act::SunShade?0.f:cfg.act[actionIndex].curl;
            if (tree.openHand) {
                anyFingerWrite=false;
                for (unsigned i=0;i<finger::Count;++i) {
                    fingerOut[i].rotate=ik::Blend(fingerBase[i].rotate,finger::Curl(open[i],curl),weight,&s.fingerArcs[i]);
                    if (!Rotation(fingerOut[i].rotate)) return fail("finger_blend");
                    anyFingerWrite|=Copy(fingerOut[i])!=Copy(fingerCurrent[i]);
                }
            }
            if (useRightNow && tree.rightOpenHand) {
                anyRightFingerWrite=false;
                const auto& ro=finger::RightOpenRot();
                for (unsigned i=0;i<finger::Count;++i) {
                    rightFingerOut[i].rotate=ik::Blend(rightFingerBase[i].rotate,finger::Curl(ro[i],curl),weight,&s.rightFingerArcs[i]);
                    if (!Rotation(rightFingerOut[i].rotate)) return fail("right_finger_blend");
                    anyRightFingerWrite|=Copy(rightFingerOut[i])!=Copy(rightFingerCurrent[i]);
                }
            }
        }
        bool useLeftGoal=false,useRightGoal=false;
        if (s.snowPose) {
            if (!BuildSnowGoal(body,leftPalm,rightPalm,hugMix,goal,rightGoal))
                return fail("snow_target");
            useLeftGoal=true;
            useRightGoal=nextHug>0.f;
        } else if (!buildGoal(s.action,s.actionTime,goal,rightGoal,useLeftGoal,useRightGoal)) {
            return fail("body_or_hand");
        }
        if (!useLeftGoal) return fail("body_or_hand");
        useRightNow=useRightGoal;
        const float wristLimit=s.snowPose?1.40f+(3.20f-1.40f)*hugMix:(s.action==Act::Rain?1.40f:3.20f);
        twistLimit=s.snowPose?1.30f+(3.14159265f-1.30f)*hugMix:(s.action==Act::Rain?1.30f:3.14159265f);
        const auto old=body.left*s.bend.x+body.front*s.bend.y+body.up*s.bend.z;
        Rot local[3],upper;
        if (!ik::Solve(chain.world[0].translate,goal.hand,chain.a,chain.b,goal.pole,old,sol) ||
            !chain.Rotations(sol,goal,local,wristLimit,twistLimit,&twistRaw,&twistApplied) ||
            !chain.UpperPath(sol,goal,weight,upper))
            return fail("triangle_or_rotation");
        if (s.directActive) {
            const float t=std::clamp(s.directBlend,0.f,1.f);
            for (unsigned i=0;i<3;++i) {
                output[i]=chain.base[i];
                output[i].rotate=ik::Blend(s.directFrom[i],i==0?upper:local[i],t,&s.arcs[i]);
                if (!Rotation(output[i].rotate)) return fail("direct_blend");
            }
            if (tree.openHand) {
                anyFingerWrite=false;
                for (unsigned i=0;i<finger::Count;++i) {
                    fingerOut[i].rotate=ik::Blend(s.directFromFinger[i],fingerOut[i].rotate,t,&s.fingerArcs[i]);
                    if (!Rotation(fingerOut[i].rotate)) return fail("direct_finger_blend");
                    anyFingerWrite|=Copy(fingerOut[i])!=Copy(fingerCurrent[i]);
                }
            }
        } else {
            for (unsigned i=0;i<3;++i) {
                output[i]=chain.base[i];
                if (i==0) output[i].rotate=upper;
                else output[i].rotate=ik::Blend(chain.base[i].rotate,local[i],weight,&s.arcs[i]);
                if (!Rotation(output[i].rotate)) return fail("blend");
            }
        }
        if (useRightNow) {
            if (!tree.rightAvailable) return fail("right_arm_unavailable");
            if (!rightChain.Rebuild(tree,true)) return fail("right_length_or_basis");
            const auto oldRight=body.left*s.rightBend.x+body.front*s.rightBend.y+body.up*s.rightBend.z;
            Rot rightLocal[3],rightUpper;
            if (!ik::Solve(rightChain.world[0].translate,rightGoal.hand,rightChain.a,rightChain.b,rightGoal.pole,oldRight,rightSol) ||
                !rightChain.Rotations(rightSol,rightGoal,rightLocal,3.20f) || !rightChain.UpperPath(rightSol,rightGoal,rightWeight,rightUpper))
                return fail("right_triangle_or_rotation");
            if (s.directActive) {
                const float t=std::clamp(s.directBlend,0.f,1.f);
                for (unsigned i=0;i<3;++i) {
                    rightOutput[i]=rightChain.base[i];
                    rightOutput[i].rotate=ik::Blend(s.directFromRight[i],i==0?rightUpper:rightLocal[i],t,&s.rightArcs[i]);
                    if (!Rotation(rightOutput[i].rotate)) return fail("right_direct_blend");
                }
                if (tree.rightOpenHand) {
                    anyRightFingerWrite=false;
                    for (unsigned i=0;i<finger::Count;++i) {
                        rightFingerOut[i].rotate=ik::Blend(s.directFromRightFinger[i],rightFingerOut[i].rotate,t,&s.rightFingerArcs[i]);
                        if (!Rotation(rightFingerOut[i].rotate)) return fail("right_direct_finger_blend");
                        anyRightFingerWrite|=Copy(rightFingerOut[i])!=Copy(rightFingerCurrent[i]);
                    }
                }
            } else {
                for (unsigned i=0;i<3;++i) {
                    rightOutput[i]=rightChain.base[i];
                    if (i==0) rightOutput[i].rotate=rightUpper;
                    else rightOutput[i].rotate=ik::Blend(rightChain.base[i].rotate,rightLocal[i],rightWeight,&s.rightArcs[i]);
                    if (!Rotation(rightOutput[i].rotate)) return fail("right_blend");
                }
            }
            if (rightSol.clamped && Selected(++s.clamps))
                s.Detail("IK_CLAMP_R join={} error={} lengths={},{}",r.id,rightSol.error,rightChain.a,rightChain.b);
            s.rightBend={rightSol.bend.Dot(body.left),rightSol.bend.Dot(body.front),rightSol.bend.Dot(body.up)};
        } else if (s.directActive && s.directRightActive) {
            const float t=std::clamp(s.directBlend,0.f,1.f);
            for (unsigned i=0;i<3;++i) {
                rightOutput[i]=rightChain.base[i];
                rightOutput[i].rotate=ik::Blend(s.directFromRight[i],rightChain.base[i].rotate,t,&s.rightArcs[i]);
                if (!Rotation(rightOutput[i].rotate)) return fail("right_direct_release_blend");
            }
            if (tree.rightOpenHand) {
                anyRightFingerWrite=false;
                for (unsigned i=0;i<finger::Count;++i) {
                    rightFingerOut[i]=rightFingerBase[i];
                    rightFingerOut[i].rotate=ik::Blend(s.directFromRightFinger[i],rightFingerBase[i].rotate,t,&s.rightFingerArcs[i]);
                    if (!Rotation(rightFingerOut[i].rotate)) return fail("right_direct_finger_release_blend");
                    anyRightFingerWrite|=Copy(rightFingerOut[i])!=Copy(rightFingerCurrent[i]);
                }
            }
        }
        if (handBack)
            for (unsigned i=0;i<3;++i) rightOutput[i]=rightChain.base[i];
        rightHandled=useRightNow || handBack || (s.directActive && s.directRightActive);
        const auto cost=Now()-solveStart;
        ++s.solved; s.solveNs+=cost; s.solvePeak=std::max(s.solvePeak,cost);
        if (sol.clamped && Selected(++s.clamps))
            s.Detail("IK_CLAMP join={} error={} lengths={},{}",r.id,sol.error,chain.a,chain.b);
        s.bend={sol.bend.Dot(body.left),sol.bend.Dot(body.front),sol.bend.Dot(body.up)};
    } else {
        for (unsigned i=0;i<3;++i) {
            output[i]=chain.base[i];
            if (useRightNow) rightOutput[i]=rightChain.base[i];
        }
        rightHandled=useRightNow;
    }

    bool different=false;
    for (unsigned i=0;i<3;++i) different|=Copy(current[i])!=Copy(output[i]);
    different|=anyFingerWrite;
    if (rightHandled) {
        for (unsigned i=0;i<3;++i) different|=Copy(rightCurrent[i])!=Copy(rightOutput[i]);
        different|=anyRightFingerWrite;
    }
    if (!different && !release && !handBack) {
        s.hugPhase=nextHug;
        s.fade=next; s.Phase(next.Name(s.enabled));
        if (s.directActive) {
            s.directBlend=std::min(1.f,s.directBlend+elapsed/std::max(.05f,cfg.directSeconds));
            if (s.directBlend>=1.f) s.directActive=false;
            return s.Skip("direct_hold");
        }
        ++s.duplicate;
        return s.Skip("already_applied");
    }
    Server now{};
    Addr instance{};
    if (!Snapshot(now,instance) || Transition(before,now,first,instance) ||
        verifiedThread.load()!=r.tid || session.load()!=s.gen || player!=Player::GetSingleton() ||
        player->Get3D(false)!=tree.root.get() || player->GetParentCell()!=cell ||
        workerEpoch.load()!=epoch || workers.load()) return s.Skip("precommit_changed");
    for (unsigned i=0;i<3;++i)
        if (Copy(tree.bone[i+1]->local)!=Copy(current[i])) return s.Skip("precommit_local_changed");
    if (tree.openHand)
        for (unsigned i=0;i<finger::Count;++i)
            if (Copy(tree.finger[i]->local)!=Copy(fingerCurrent[i])) return s.Skip("precommit_finger_changed");
    if (rightHandled) {
        for (unsigned i=0;i<3;++i)
            if (Copy(tree.rightBone[i+1]->local)!=Copy(rightCurrent[i])) return s.Skip("precommit_right_changed");
        if (tree.rightOpenHand)
            for (unsigned i=0;i<finger::Count;++i)
                if (Copy(tree.rightFinger[i]->local)!=Copy(rightFingerCurrent[i])) return s.Skip("precommit_right_finger_changed");
    }

    for (unsigned i=0;i<3;++i) {
        if (Copy(output[i])!=Copy(current[i])) tree.bone[i+1]->local.rotate=output[i].rotate;
        if (!release) {
            const bool wrote=Copy(output[i])!=Copy(chain.base[i]);
            s.writes[i]={chain.base[i],output[i],wrote,wrote};
        }
    }
    if (tree.openHand) {
        for (unsigned i=0;i<finger::Count;++i) {
            if (Copy(fingerOut[i])!=Copy(fingerCurrent[i])) tree.finger[i]->local.rotate=fingerOut[i].rotate;
            if (!release) {
                const bool wrote=Copy(fingerOut[i])!=Copy(fingerBase[i]);
                s.fingers[i]={fingerBase[i],fingerOut[i],wrote,wrote};
            } else s.fingers[i]={};
        }
    }
    if (rightHandled) {
        for (unsigned i=0;i<3;++i) {
            if (Copy(rightOutput[i])!=Copy(rightCurrent[i])) tree.rightBone[i+1]->local.rotate=rightOutput[i].rotate;
            if (!release) {
                const bool wrote=Copy(rightOutput[i])!=Copy(rightChain.base[i]);
                s.rightWrites[i]={rightChain.base[i],rightOutput[i],wrote,wrote};
            }
        }
        if (tree.rightOpenHand) {
            for (unsigned i=0;i<finger::Count;++i) {
                if (Copy(rightFingerOut[i])!=Copy(rightFingerCurrent[i]))
                    tree.rightFinger[i]->local.rotate=rightFingerOut[i].rotate;
                if (!release) {
                    const bool wrote=Copy(rightFingerOut[i])!=Copy(rightFingerBase[i]);
                    s.rightFingers[i]={rightFingerBase[i],rightFingerOut[i],wrote,wrote};
                } else s.rightFingers[i]={};
            }
        }
    }
    s.last.owned=!release;
    s.rightLastOwned=!release && rightHandled && !handBack;
    tree.Propagate();
    const auto ns=Now()-start;
    s.fade=next; s.Phase(next.Name(s.enabled));
    if (!release) {
        if (rightHandled) ++s.bothApplied;
        ++s.applied; s.totalNs+=ns; s.peakNs=std::max(s.peakNs,ns);
    }
    Pose after;
    if (Capture(player,s.gen,after)!=Ok || after.tree!=p.tree ||
        after.values[2]!=Copy(output[0]) || after.values[4]!=Copy(output[1]) || after.values[6]!=Copy(output[2])) {
        s.Invalidate("postcheck");
        return s.Skip("postcheck_unknown");
    }
    if (tree.openHand)
        for (unsigned i=0;i<finger::Count;++i)
            if (Copy(tree.finger[i]->local)!=Copy(fingerOut[i])) {
                s.Invalidate("finger_postcheck");
                return s.Skip("finger_postcheck");
            }
    if (rightHandled)
        for (unsigned i=0;i<3;++i)
            if (Copy(tree.rightBone[i+1]->local)!=Copy(rightOutput[i])) {
                s.Invalidate("right_postcheck");
                return s.Skip("right_postcheck");
            }
    if (rightHandled && tree.rightOpenHand)
        for (unsigned i=0;i<finger::Count;++i)
            if (Copy(tree.rightFinger[i]->local)!=Copy(rightFingerOut[i])) {
                s.Invalidate("right_finger_postcheck");
                return s.Skip("right_finger_postcheck");
            }
    if (!tree.Coherent()) {
        ++s.worldMismatch;
        if (Selected(s.worldMismatch)) s.Detail("POSE_CHANGE phase=post_world source=unknown join={}",r.id);
    } else if (!release && weight>0.f && !handBack && nextHug==hugEnd && actionIndex<ActCount && !(s.verifiedActions&(1u<<actionIndex)) &&
               logLevel.load(std::memory_order_relaxed)<=2) {
        s.verifiedActions|=1u<<actionIndex;
        s.Note("POSE_OK gen={} action={} arms={} fingersL={} fingersR={}",s.gen,actNames[actionIndex],
            rightHandled?2:1,tree.openHand,rightHandled && tree.rightOpenHand);
    }
    if (release) { finish(); return; }
    if (s.snowPose && s.hugPhase!=nextHug && nextHug==hugEnd)
        s.Detail("SNOW settled={} arms={}",s.actionSource,useRightNow?2:1);
    s.hugPhase=nextHug;
    if (s.directActive) {
        s.directBlend=std::min(1.f,s.directBlend+elapsed/std::max(.05f,cfg.directSeconds));
        if (s.directBlend>=1.f) { s.directActive=false; s.directRightActive=false; }
    }
    if (!useRightNow && !s.directActive) {
        if (handBack) { s.rightArcs={}; s.rightFingerArcs={}; s.rightBend={}; }
        s.rightLastOwned=false;
        for (auto& w:s.rightWrites) w={};
        for (auto& w:s.rightFingers) w={};
    }
    for (unsigned i=0;i<3;++i) {
        s.lastLeft[i]=output[i].rotate;
        if (rightHandled) s.lastRight[i]=rightOutput[i].rotate;
    }
    for (unsigned i=0;i<finger::Count;++i) {
        s.lastLeftFinger[i]=fingerOut[i].rotate;
        if (rightHandled) s.lastRightFinger[i]=rightFingerOut[i].rotate;
    }
    const auto leftWorld=tree.bone[3]->world;
    s.lastLeftPalm=leftWorld*Vec{0,0,4};
    s.lastLeftWrist=leftWorld.translate;
    if (tree.rightAvailable && rightHandled) {
        const auto rightWorld=tree.rightBone[3]->world;
        s.lastRightPalm=rightWorld*Vec{0,0,4};
        s.lastRightWrist=rightWorld.translate;
    }
    s.haveLastOutput=true;
    s.lastUsedRight=rightHandled && !handBack;
    s.after=after; s.pending=r.id;
    if (!release && weight>=1.f && nextHug==hugEnd) {
        if (!s.holdingDetail) {
            s.holdingDetail=true; s.firstDetail=true;
            if (logLevel.load(std::memory_order_relaxed)<=1 && rightHandled && s.action==Act::Hug) {
                s.Detail("HUG hold t={:.2f} palmGap={:.2f} wristErrorL={:.2f} wristErrorR={:.2f}",
                    s.actionTime,(s.lastLeftPalm-s.lastRightPalm).Length(),
                    (s.lastLeftWrist-goal.hand).Length(),(s.lastRightWrist-rightGoal.hand).Length());
            }
        } else if (!s.midDetail && cfg.act[actionIndex].duration>0.f &&
            s.actionTime>=cfg.act[actionIndex].duration*0.5f) {
            s.midDetail=true; s.firstDetail=true;
        }
    }
    s.pendingDetail=logLevel.load(std::memory_order_relaxed)==0 &&
        (Selected(s.applied) || s.firstDetail) && s.detailLines<80;
    s.firstDetail=false;
    if (s.pendingDetail) {
        const auto& hand=tree.bone[3]->world;
        const auto actual=hand.translate;
        const auto center=hand*Vec{0,0,4};
        const auto back=hand.rotate*Vec{0,1,0};
        const auto fingers=hand.rotate*Vec{0,0,1};
        Vec rightWrist{},rightPalm{},rightElbow{},rightBack{},rightFingers{};
        if (tree.rightAvailable) {
            const auto& rhand=tree.rightBone[3]->world;
            rightWrist=rhand.translate;
            rightPalm=rhand*Vec{0,0,4};
            rightElbow=tree.rightBone[2]->world.translate;
            rightBack=rhand.rotate*Vec{0,1,0};
            rightFingers=rhand.rotate*Vec{0,0,1};
        }
        s.Raw("POSE_APPLY {} join={} AD={} nodes={} fingers={} ns={} POSE_BLEND state={} weight={} move={:.3f} hug={:.3f}",
            anyFresh?"BASE_FRESH":"BASE_REUSED",r.id,s.ad,tree.count,tree.openHand?finger::Count:0,ns,s.phase,weight,s.movePhase,hugMix);
        s.Raw("HAND_TARGET center={:.2f},{:.2f},{:.2f} wrist={:.2f},{:.2f},{:.2f} height={:.2f} forward={:.2f} left={:.2f}",
            goal.center.x,goal.center.y,goal.center.z,goal.hand.x,goal.hand.y,goal.hand.z,goal.height,goal.forward,goal.left);
        if (useRightNow)
            s.Raw("HAND_TARGET_R center={:.2f},{:.2f},{:.2f} wrist={:.2f},{:.2f},{:.2f} height={:.2f} forward={:.2f} left={:.2f}",
                rightGoal.center.x,rightGoal.center.y,rightGoal.center.z,rightGoal.hand.x,rightGoal.hand.y,rightGoal.hand.z,
                rightGoal.height,rightGoal.forward,rightGoal.left);
        s.Raw("IK_SOLVE end={:.2f},{:.2f},{:.2f} elbow={:.2f},{:.2f},{:.2f} flex={:.2f} clamped={} twistRaw={:.2f} twistApplied={:.2f} twistLimit={:.2f}",
            sol.end.x,sol.end.y,sol.end.z,sol.elbow.x,sol.elbow.y,sol.elbow.z,sol.flexDegrees,sol.clamped,
            twistRaw*57.29578f,twistApplied*57.29578f,twistLimit*57.29578f);
        s.Raw("HAND_ORIENTATION backUp={:.3f} forward={:.3f} inward={:.3f} TARGET_ERROR actualWrist={:.2f},{:.2f},{:.2f} wrist={:.3f} palm={:.3f} aboveHead={:.3f}",
            back.Dot(body.up),fingers.Dot(body.front),-fingers.Dot(body.left),actual.x,actual.y,actual.z,
            (actual-goal.hand).Length(),(center-goal.center).Length(),(center-body.head).Dot(body.up));
        if (tree.rightAvailable)
            s.Raw("HAND_ORIENTATION_R backUp={:.3f} forward={:.3f} inward={:.3f} R.wrist={:.2f},{:.2f},{:.2f}",
                rightBack.Dot(body.up),rightFingers.Dot(body.front),-rightFingers.Dot(body.left),
                rightWrist.x,rightWrist.y,rightWrist.z);
        if (rightHandled) {
            s.Raw("HUG_GEOM t={:.2f} palmGap={:.2f} elbowGap={:.2f} chestL={:.2f} chestR={:.2f}",
                s.actionTime,(center-rightPalm).Length(),(tree.bone[2]->world.translate-rightElbow).Length(),
                (center-body.chest).Length(),(rightPalm-body.chest).Length());
            s.Raw("IK_SOLVE_R elbow={:.2f},{:.2f},{:.2f} flex={:.2f} clamped={} wristError={:.3f} palmError={:.3f}",
                rightSol.elbow.x,rightSol.elbow.y,rightSol.elbow.z,rightSol.flexDegrees,rightSol.clamped,
                (rightWrist-rightGoal.hand).Length(),(rightPalm-rightGoal.center).Length());
        }
        s.Dump("before",r.id,p);
        s.Dump("after",r.id,after);
    }
}
