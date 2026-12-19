// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#include "RPAPluginInfo.h"
#include <intrin.h>
#include <REL/Offset2ID.h>
#define SI_NO_CONVERSION
#include <SimpleIni.h>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <memory>
#include <mutex>
#include "RPADiagnostics.h"
#include "RPAChain.h"
#include "RPATwoBone.h"
#include "RPAActions.h"
#include "RPAConfig.h"
#include "SKSEMenuFramework.h"
#undef MEM_COMMIT
#undef PAGE_READWRITE

    bool MenuIsOpen();

    void ApplyEditToCfg()
    {
        cfg.raise=edit.raise; cfg.lower=edit.lower;
        cfg.height=edit.height; cfg.forward=edit.forward; cfg.left=edit.left; cfg.inward=edit.inward;
        cfg.moveHeight=edit.moveHeight; cfg.moveForward=edit.moveForward; cfg.moveLeft=edit.moveLeft;
        cfg.modeSeconds=edit.modeSeconds;
        cfg.directSeconds=edit.directSeconds;
        cfg.pollNs=edit.pollNs; cfg.startNs=edit.startNs; cfg.cellNs=edit.cellNs; cfg.holdNs=edit.holdNs;
        for (unsigned i=0;i<ActCount;++i) cfg.act[i]=edit.act[i];
        cfg.sunDamageMin=edit.sunDamageMin; cfg.sunGlareMin=edit.sunGlareMin;
        cfg.wetSeconds=edit.wetSeconds;
    }

    unsigned ActionVK(unsigned scan)
    {
        switch (scan) {
        case 0: return 0;
        case 69: return VK_NUMLOCK;
        case 183: return VK_SNAPSHOT;
        case 197: return VK_PAUSE;
        case 156: return VK_RETURN;
        default: break;
        }
        const unsigned code=(scan&0x80u)?(0xE000u|(scan&0x7Fu)):scan;
        return ::MapVirtualKeyW(code,MAPVK_VSC_TO_VK_EX);
    }

    void ReadConfig(const std::filesystem::path& file)
    {
        CSimpleIniA ini;
        diag::ReadIni(ini, file);
        for (unsigned i=0;i<Count;++i) cfg.enabled[i]=true;
        cfg.matrices=true; cfg.join=true; cfg.end=true;
        cfg.every=120; cfg.burst=3; cfg.seconds=5; cfg.epsilon=10.e-6f;
        cfg.automatic=true;
        cfg.key=119;
        auto real=[&](const char* section,const char* k,double def,double lo,double hi){
            const double v=ini.GetDoubleValue(section,k,def);
            return float(std::isfinite(v)?std::clamp(v,lo,hi):def);
        };
        cfg.raise=.6f; cfg.lower=.5f;
        cfg.height=real("Hand","Height",18.288,12,26);
        cfg.forward=real("Hand","Forward",7.567,0,15);
        cfg.left=real("Hand","Left",2.429,-5,12);
        cfg.inward=60.f;
        cfg.moveHeight=real("Hand","MoveHeight",8.548,4,20);
        cfg.moveForward=real("Hand","MoveForward",13.049,0,15);
        cfg.moveLeft=real("Hand","MoveLeft",4.503,-5,12);
        cfg.modeSeconds=.30f;
        cfg.directSeconds=.35f;
        cfg.pollNs=150'000'000ULL;
        cfg.startNs=200'000'000ULL;
        cfg.cellNs=650'000'000ULL;
        cfg.holdNs=800'000'000ULL;
        cfg.sunDamageMin=1.f;
        cfg.sunGlareMin=1.f;
        cfg.wetSeconds=30.f;

        iniPath = file.wstring();
        masterEnabled.store(ini.GetBoolValue("General","Enabled",true));
        autoWeather.store(ini.GetBoolValue("General","AutoWeather",true));
        const auto level = std::clamp<long>(ini.GetLongValue("General","LogLevel",2),0,6);
        logLevel.store(static_cast<unsigned>(level));
        spdlog::set_level(static_cast<spdlog::level::level_enum>(level));
        for (unsigned i=0;i<ActCount;++i) {
            const auto key = std::clamp<long>(ini.GetLongValue("Hotkeys",actNames[i],0),0,255);
            unsigned scan=static_cast<unsigned>(key);
            const auto vk=ActionVK(scan);
            if (scan && (!vk || vk==static_cast<unsigned>(cfg.key))) {
                spdlog::warn("HOTKEY {} ignored scan={} (invalid or reserved)",actNames[i],scan);
                scan=0;
            }
            for (unsigned j=1;scan && j<i;++j) {
                if (vk==ActionVK(actionKey[j].load())) {
                    spdlog::warn("HOTKEY {} duplicates {} (ignored)",actNames[i],actNames[j]);
                    scan=0;
                }
            }
            actionKey[i].store(scan);
        }

        edit.raise=cfg.raise; edit.lower=cfg.lower;
        edit.height=cfg.height; edit.forward=cfg.forward; edit.left=cfg.left; edit.inward=cfg.inward;
        edit.moveHeight=cfg.moveHeight; edit.moveForward=cfg.moveForward; edit.moveLeft=cfg.moveLeft;
        edit.modeSeconds=cfg.modeSeconds;
        edit.directSeconds=cfg.directSeconds;
        edit.pollNs=cfg.pollNs; edit.startNs=cfg.startNs; edit.cellNs=cfg.cellNs; edit.holdNs=cfg.holdNs;
        for (unsigned i=0;i<ActCount;++i) edit.act[i]=actDefaults[i];
        const auto wi=static_cast<unsigned>(Act::Wipe);
        auto wipe=[&](const char* key,float ActionTune::* member,double low,double high) {
            const double def=double(edit.act[wi].*member);
            const double raw=ini.GetDoubleValue("Actions",key,def);
            if (std::isfinite(raw)) edit.act[wi].*member=static_cast<float>(std::clamp(raw,low,high));
        };
        wipe("Wipe.LeftX",&ActionTune::lx,-30,30);
        wipe("Wipe.LeftY",&ActionTune::ly,-15,30);
        wipe("Wipe.LeftZ",&ActionTune::lz,-45,30);
        edit.sunDamageMin=cfg.sunDamageMin;
        edit.sunGlareMin=cfg.sunGlareMin;
        edit.wetSeconds=cfg.wetSeconds;
        ApplyEditToCfg();
        spdlog::info("CONFIG enabled={} autoWeather={} logLevel={}",masterEnabled.load(),autoWeather.load(),logLevel.load());
        spdlog::debug("INI menu-only enabled={} autoWeather={} logLevel={} standing=({:.3f},{:.3f},{:.3f}) moving=({:.3f},{:.3f},{:.3f}) wipe=({:.3f},{:.3f},{:.3f}) ini={}",
            masterEnabled.load(),autoWeather.load(),logLevel.load(),
            cfg.height,cfg.forward,cfg.left,cfg.moveHeight,cfg.moveForward,cfg.moveLeft,
            edit.act[wi].lz,edit.act[wi].ly,edit.act[wi].lx,diag::Utf8(iniPath));
    }

    U32 loadThread{}, dataThread{};
    std::atomic<U32> verifiedThread{};
    std::atomic<U64> session{};
    std::atomic<U64> entries[Total]{}, order{}, workerEpoch{}, endReturns{}, endDrops{};
    std::atomic<bool> installedJoin{}, installedEnd{};
    struct JobAddresses {
        Addr main{}, sync{}, cell{}, vt{}, controller{}, lists{}, descriptor{}, tail{}, player{};
    } jobs;
    std::atomic<unsigned> workers{};
    const auto origin = Clock::now();
    U64 Now() noexcept
    {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - origin).count();
    }

    struct Targets {
        Addr table{}, fn[Count]{}, mainCell{}, mainVtable{};
        bool globals{};
    } targets;
    std::atomic<bool> ready{};
    std::atomic<bool> linked[Count]{};
    constexpr unsigned slots[]{ 0xAD, 0x7D, 0x79 };
    struct ChainStats {
        std::atomic<U64> callbacks{}, forwarded{}, returned{}, reentry{};
        Addr saved{}, probe{};
    } chains[Count];
    thread_local bool inside[Count]{};

    const char* Head(unsigned h, Addr& value) noexcept
    {
        if (!linked[h].load()) return "not_installed";
        if (!diag::Read(targets.table + slots[h]*sizeof(Addr), value)) return "unreadable";
        return value == chains[h].probe ? "self" : "changed";
    }

    constexpr Addr threadOffset = 0x28;
    struct Identity {
        Addr instance{}, vtable{};
        U32 tid{};
        const char* failure{};
    };
    Identity ObserveMain(Addr cell, Addr primary) noexcept
    {
        Identity m;
        Addr check{};
        if (!cell || !diag::Read(cell, m.instance)) m.failure = "main_cell_unavailable";
        else if (!m.instance) m.failure = "main_null";
        else if (m.instance % 8 || !diag::Read(m.instance, m.vtable)) m.failure = "main_unreadable";
        else if (!primary || primary != m.vtable) m.failure = "main_vtable_mismatch";
        else if (!diag::Read(m.instance + threadOffset, m.tid)) m.failure = "tid_unreadable";
        else if (!m.tid) m.failure = "tid_field_zero";
        else if (!diag::Read(cell, check) || check != m.instance) m.failure = "main_changed";
        return m;
    }

    U32 Confirm(const Identity& m, U32 current, U32 loader) noexcept
    {
        return !m.failure && m.tid && m.tid == current && m.tid == loader ? m.tid : 0;
    }
    bool MatrixGate(U32 tid) noexcept
    {
        return cfg.matrices && targets.globals && tid &&
            (linked[Update].load() || linked[Animation].load());
    }
    U32 CheckPhase(const char* phase, bool live)
    {
        const auto m = ObserveMain(targets.mainCell, targets.mainVtable);
        const auto current = W::GetCurrentThreadId();
        const auto confirmed = live ? Confirm(m, current, loadThread) : 0;
        spdlog::debug("MAIN phase={} loadTid={} dataTid={} currentTid={} cell={:X} instance={:X} vptr={:X} expectedVptr={:X} offset=28 engineTid={} status={} verifiedTid={}",
            phase, loadThread, dataThread, current, targets.mainCell, m.instance, m.vtable, targets.mainVtable,
            m.tid, m.failure ? m.failure : "read_ok", confirmed);
        spdlog::debug("GATE phase={} requested={} live={} globals={} thread={} AD={} 7D={} 79={} matrices={} every={} burst={} seconds={} epsilon={}",
            phase, cfg.matrices, live, targets.globals, confirmed != 0, linked[Update].load(),
            linked[Animation].load(), linked[Modify].load(), MatrixGate(confirmed),
            cfg.every, cfg.burst, cfg.seconds, cfg.epsilon);
        return confirmed;
    }

    using TraceMatrix = std::array<float, 13>;
    TraceMatrix Copy(const RE::NiTransform& t) noexcept
    {
        const auto& r = t.rotate.entry;
        return { r[0][0], r[0][1], r[0][2], r[1][0], r[1][1], r[1][2],
            r[2][0], r[2][1], r[2][2], t.translate.x, t.translate.y, t.translate.z, t.scale };
    }
    struct Pose {
        U64 tree{};
        TraceMatrix values[8]{};
        U32 stamps[4]{};
    };
    enum Status : unsigned { Ok, Timing, Worker, ThreadMismatch, Busy, Paused, Inactive, Camera, Invalid,
        Missing, Chain, Nonfinite, Changed, Error, NumStatus };
    constexpr const char* statusNames[]{ "ok","timing","worker","thread","busy","paused","inactive","camera",
        "invalid","no3d","chain","nonfinite","unstable","error" };
    static_assert(std::size(statusNames) == NumStatus);

    RE::NiAVObject* FindBone(RE::NiAVObject* root,const char* name,unsigned id)
    {
        struct Route { U64 gen{},rootKey{},endKey{}; unsigned count{}; std::uint16_t steps[64]{}; };
        static thread_local Route paths[36];
        if (!root || id>=std::size(paths)) return nullptr;
        auto& path=paths[id];
        const auto gen=session.load();
        const auto key=reinterpret_cast<Addr>(root)*1099511628211ULL;
        if (path.count && path.gen==gen && path.rootKey==key) {
            auto* node=root;
            for (auto i=path.count;i>0 && node;--i) {
                auto* parent=node->AsNode();
                if (!parent) { node=nullptr; break; }
                auto& kids=parent->GetChildren();
                auto index=path.steps[i-1];
                node=index<kids.free_idx() && index<kids.capacity()?kids[index].get():nullptr;
                if (node && node->parent!=parent) node=nullptr;
            }
            if (node && node->name==std::string_view{name} &&
                reinterpret_cast<Addr>(node)*1099511628211ULL==path.endKey) return node;
        }
        path={};
        auto* found=root->GetObjectByName(RE::BSFixedString(name));
        auto* node=found;
        while (node && node!=root && path.count<64) {
            auto* parent=node->parent;
            if (!parent) break;
            auto& kids=parent->GetChildren();
            unsigned index=node->parentIndex;
            if (kids.free_idx()>kids.capacity()) break;
            if (index>=kids.free_idx() || kids[std::uint16_t(index)].get()!=node) {
                index=0;
                while (index<kids.free_idx() && kids[std::uint16_t(index)].get()!=node) ++index;
                if (index==kids.free_idx()) break;
            }
            path.steps[path.count++]=std::uint16_t(index);
            node=parent;
        }
        if (node==root) {
            path.gen=gen; path.rootKey=key;
            path.endKey=reinterpret_cast<Addr>(found)*1099511628211ULL;
        } else path.count=0;
        return found;
    }

    Status Capture(Player* self, U64 generation, Pose& out)
    {
        if (session.load() != generation || !(generation & 1)) return Inactive;
        const auto current = W::GetCurrentThreadId();
        if (verifiedThread.load() != current || !MatrixGate(current)) return ThreadMismatch;
        const auto identity = ObserveMain(targets.mainCell, targets.mainVtable);
        if (!Confirm(identity, current, loadThread)) return ThreadMismatch;
        const auto epoch = workerEpoch.load();
        if (workers.load()) return Busy;
        auto* main = RE::Main::GetSingleton();
        if (!main || reinterpret_cast<Addr>(main) != identity.instance) return Inactive;
        const auto& state = main->GetRuntimeData();
        if (state.quitGame || state.resetGame || state.fullReset || state.reloadContent) return Inactive;
        auto* ui = RE::UI::GetSingleton();
        if (!ui) return Inactive;
        if (ui->GameIsPaused()) return Paused;
        auto* camera = RE::PlayerCamera::GetSingleton();
        if (!camera || !camera->IsInThirdPerson()) return Camera;
        if (!self || self != Player::GetSingleton() || self->IsDeleted() || self->IsDisabled()) return Invalid;
        RE::NiPointer<RE::NiAVObject> root{ self->Get3D(false) };
        if (!root) return Missing;
        const RE::NiAVObject* node = FindBone(root.get(),bones[3],0);
        int next = 3;
        U64 hash = 14695981039346656037ULL;
        for (unsigned hop = 0; node && hop < 64; ++hop, node = node->parent) {
            hash = (hash ^ reinterpret_cast<std::uintptr_t>(node)) * 1099511628211ULL;
            if (node == root.get()) {
                if (next >= 0) return Chain;
                if (session.load() != generation || workers.load() || workerEpoch.load() != epoch ||
                    self->Get3D(false) != root.get()) return Changed;
                out.tree = hash;
                return Ok;
            }
            if (next < 0 || !(node->name == std::string_view{ bones[next] })) continue;
            out.stamps[next] = node->GetLastUpdatedFrameCounter();
            for (int world = 0; world <= 1; ++world) {
                auto& m = out.values[2 * next + world];
                m = Copy(world ? node->world : node->local);
                for (float f : m) if (!std::isfinite(f)) return Nonfinite;
            }
            --next;
        }
        return Chain;
    }

    struct Sample {
        U64 seq{}, ns{};
        U64 actor{};
        unsigned concurrent{};
        Status status{ Timing };
        bool treeSwitch{};
        Pose pose{};
    };
    struct Record {
        U64 generation{}, id{}, update{}, anim{}, originalNs{};
        U32 tid{}, depth{}, confirmed{};
        Hook hook{};
        Sample pre{}, post{};
        const char* gate{ "timing" };
        U64 server{}, event{}, list{}, version{}, endsBefore{}, endsAfter{};
        U32 before{99}, after{99};
        U64 waitCode{0x100000000ULL};
    };
    struct Stats {
        U64 count{}, off{}, unknown{}, nested{}, sampled{}, repeat{}, both{}, trees{}, changed{}, native{}, probe{}, peak{};
        U64 reasons[NumStatus]{}, postOK{};
    };
    struct Batch {
        std::array<Record, 256> records{};
        Stats stats[Total]{};
        unsigned size{}, dropped{};
        U64 since{};
    };
    std::unique_ptr<Batch[]> buffers;
    Batch* active{};
    std::mutex batchLock;
    std::atomic_flag draining{};
    U64 previousDrainNs{};
    void PrepareTrace()
    {
        if (logLevel.load(std::memory_order_relaxed)!=0) return;
        std::scoped_lock guard(batchLock);
        if (buffers) return;
        try {
            auto fresh=std::make_unique<Batch[]>(2);
            fresh[0].since=fresh[1].since=Now();
            buffers=std::move(fresh);
            active=&buffers[0];
        } catch (...) {}
    }
    thread_local U64 lastTree{}, lastGeneration{};
    thread_local struct Context {
        U64 update{}, anim{};
        unsigned depth{}, animInUpdate{};
        bool sampling{};
    } context;

    struct Diff {
        unsigned mask{};
        float local{}, world{};
    };
    Diff Compare(const Pose& a, const Pose& b) noexcept
    {
        Diff d;
        for (unsigned i = 0; i < 8; ++i) {
            float max = 0;
            for (unsigned j = 0; j < 13; ++j)
                max = std::max(max, std::abs(a.values[i][j] - b.values[i][j]));
            if (max > cfg.epsilon) d.mask |= 1u << i;
            auto& peak = (i & 1) ? d.world : d.local;
            peak = std::max(peak, max);
        }
        return d;
    }

    void AppendPose(std::string& out, const Sample& s, unsigned mask)
    {
        if (s.status != Ok) return;
        fmt::format_to(std::back_inserter(out), "\n  seq={} tree={:X} stamps={},{},{},{}",
            s.seq, s.pose.tree, s.pose.stamps[0], s.pose.stamps[1], s.pose.stamps[2], s.pose.stamps[3]);
        for (unsigned i = 0; i < 8; ++i) {
            if (!(mask & (1u << i))) continue;
            fmt::format_to(std::back_inserter(out), "\n    {}{} ", tags[i/2], (i & 1) ? 'W' : 'L');
            for (float f : s.pose.values[i]) fmt::format_to(std::back_inserter(out), "{:.9g} ", f);
        }
    }

    void Report(const Batch& b, U64 end)
    {
        if (logLevel.load(std::memory_order_relaxed)!=0) return;
        const double sec = static_cast<double>(end - b.since) / 1.e9;
        std::string out = fmt::format("window_s={:.3f} records={} dropped={} previous_flush_us={:.1f}",
            sec, b.size, b.dropped, previousDrainNs / 1.e3);
        auto it = std::back_inserter(out);
        for (unsigned h = 0; h < Total; ++h) {
            const auto& s = b.stats[h];
            const double n = static_cast<double>(std::max<U64>(1, s.count));
            fmt::format_to(it, "\nSUM {} calls={} Hz={:.2f} off={} unverified={} nested={} repeat={} samples={} pairs={} changed={} treeSwitch={} original_us={:.3f} probe_us={:.3f} peak_us={:.3f}",
                names[h], s.count, s.count / sec, s.off, s.unknown, s.nested, s.repeat, s.sampled, s.both, s.changed,
                s.trees, s.native / n / 1.e3, s.probe / n / 1.e3, s.peak / 1.e3);
            for (unsigned i = 0; i < NumStatus; ++i)
                if (s.reasons[i]) fmt::format_to(it, " {}={}", statusNames[i], s.reasons[i]);
            if (h >= Count) {
                fmt::format_to(it, "\nBOUND {} installed={} calls={} postOK={} endReturns={} endDrops={}",
                    names[h], h == Join ? installedJoin.load() : installedEnd.load(), entries[h].load(),
                    s.postOK, endReturns.load(), endDrops.load());
                continue;
            }
            const auto& c = chains[h];
            Addr top{};
            const auto head = Head(h, top);
            const auto done = c.returned.load();
            const auto blocked = c.reentry.load();
            fmt::format_to(it, "\nCHAIN {} head={} current={:X} saved={:X} callbacks={} forwarded={} returned={} reentry={} postOK={} state={}",
                names[h], head, top, c.saved, c.callbacks.load(), c.forwarded.load(), done, blocked, s.postOK,
                !linked[h].load() ? "skipped" : blocked ? "reentry_blocked" :
                s.count ? "returned_this_window" : "reachability_unknown");
        }
        for (unsigned i = 0; i < b.size; ++i) {
            const auto& r = b.records[i];
            const auto& a = r.pre;
            const auto& z = r.post;
            fmt::format_to(it, "\nPAIR gen={} hook={} id={} U={} A={} tid={} depth={} pre={}@{}:{} post={}@{}:{} original_ns={}",
                r.generation, names[r.hook], r.id, r.update, r.anim, r.tid, r.depth, a.seq, a.ns,
                statusNames[a.status], z.seq, z.ns, statusNames[z.status], r.originalNs);
            fmt::format_to(it, " actor={:X} workers={},{}", z.actor, a.concurrent, z.concurrent);
            if (r.hook >= Count)
                fmt::format_to(it, " gate={} server={:X} event={:X} state={},{} list={:X} version={} ends={},{} waitCode={:X}",
                    r.gate, r.server, r.event, r.before, r.after, r.list, r.version, r.endsBefore, r.endsAfter, r.waitCode);
            unsigned mask = 255;
            if (a.status == Ok && z.status == Ok && a.pose.tree == z.pose.tree) {
                auto diff = Compare(a.pose, z.pose);
                mask = diff.mask;
                fmt::format_to(it, " mask={:02X} dL={:.7g} dW={:.7g}", mask, diff.local, diff.world);
            }
            AppendPose(out, a, 255);
            AppendPose(out, z, mask);
        }
        std::string_view rest{out};
        while (!rest.empty()) {
            const auto eol=rest.find('\n');
            const auto row=rest.substr(0,eol);
            if (!row.empty()) spdlog::trace("{}",row);
            if (eol==std::string_view::npos) break;
            rest.remove_prefix(eol+1);
        }
    }

    void Commit(const Record& r, bool sampled, bool repeated, U64 start)
    {
        if (logLevel.load(std::memory_order_relaxed)!=0) return;
        std::unique_lock guard(batchLock, std::defer_lock);
        if (r.hook == ListEnd) {
            if (!guard.try_lock()) { ++endDrops; return; }
        } else guard.lock();
        if (!buffers) {
            try {
                auto fresh=std::make_unique<Batch[]>(2);
                fresh[0].since=fresh[1].since=Now();
                buffers=std::move(fresh);
                active=&buffers[0];
            } catch (...) { return; }
        }
        auto& b = *active;
        auto& s = b.stats[r.hook];
        ++s.count;
        s.native += r.originalNs;
        s.off += r.confirmed && r.tid != r.confirmed;
        s.unknown += !r.confirmed;
        s.nested += r.depth != 0;
        s.repeat += repeated;
        if (sampled) {
            ++s.sampled;
            s.trees += r.pre.treeSwitch + r.post.treeSwitch;
            ++s.reasons[r.pre.status];
            ++s.reasons[r.post.status];
            s.postOK += r.post.status == Ok;
            if (r.pre.status == Ok && r.post.status == Ok && r.pre.pose.tree == r.post.pose.tree) {
                ++s.both;
                s.changed += Compare(r.pre.pose, r.post.pose).mask != 0;
            }
            if (b.size < b.records.size()) b.records[b.size++] = r;
            else ++b.dropped;
        }
        const auto end = Now();
        const auto cost = end - start - r.originalNs;
        s.probe += cost;
        s.peak = std::max(s.peak, cost);
        if (r.hook == ListEnd || (r.confirmed && r.tid != r.confirmed && b.stats[Update].count &&
            b.stats[Update].count > b.stats[Update].off) || r.depth ||
            end - b.since < cfg.seconds * 1'000'000'000ULL || draining.test_and_set()) return;
        active = &buffers[&b == &buffers[0] ? 1 : 0];
        active->since = end;
        active->size = active->dropped = 0;
        for (auto& stats : active->stats) stats = {};
        guard.unlock();
        try { Report(b, end); } catch (...) {}
        previousDrainNs = Now() - end;
        draining.clear();
    }

    U64 Token(Addr value) noexcept { return value * 1099511628211ULL; }

    std::atomic<U64> animationPulse{};
    U64 Pulse(Player* self, U64 gen) noexcept
    {
        return (Token(reinterpret_cast<Addr>(self)) ^ gen) | 1;
    }
    void PoseAD(Player*, const Record&, float, bool) noexcept;

    void Mark(Sample& sample, const Record& r, Player* self) noexcept
    {
        sample.seq = ++order;
        sample.ns = Now();
        sample.actor = Token(reinterpret_cast<Addr>(self));
        sample.concurrent = workers.load();
        if (!r.confirmed) sample.status = ThreadMismatch;
        else if (r.tid != r.confirmed) sample.status = Worker;
        else if (cfg.matrices && r.hook != Modify && linked[r.hook].load()) {
            try { sample.status = Capture(self, r.generation, sample.pose); }
            catch (...) { sample.status = Error; }
            if (sample.status == Ok) {
                sample.treeSwitch = lastGeneration == r.generation && lastTree != sample.pose.tree;
                lastGeneration = r.generation;
                lastTree = sample.pose.tree;
            }
        }
    }

    template <Hook H>
    using Arg = std::conditional_t<H == Modify, RE::BSAnimationUpdateData&, float>;
    template <Hook H>
    using Fn = void (*)(Player*, Arg<H>);
    template <Hook H>
    std::atomic<Fn<H>> original{};
    static_assert(std::is_same_v<decltype(&RE::Actor::UpdateAnimation), void(RE::Actor::*)(float)>);
    static_assert(std::is_same_v<decltype(&RE::Actor::ModifyAnimationUpdateData),
        void(RE::Actor::*)(RE::BSAnimationUpdateData&)>);
    static_assert(std::is_same_v<decltype(&RE::Actor::Update), void(RE::Actor::*)(float)>);
    static_assert(sizeof(Addr) == 8);

    template <Hook H>
    void Thunk(Player* self, Arg<H> arg)
    {
        auto& c = chains[H];
        ++c.callbacks;
        if (inside[H]) { ++c.reentry; return; }
        struct Guard {
            bool& flag;
            explicit Guard(bool& f) : flag(f) { flag = true; }
            ~Guard() { flag = false; }
        } guard(inside[H]);
        const auto previous = original<H>.load(std::memory_order_acquire);
        const auto invoke = [&]() {
            ++c.forwarded;
            previous(self, arg);
            ++c.returned;
        };
        const auto gen = session.load();
        if (!(gen & 1)) return invoke();
        const auto start = Now();
        Record r;
        r.generation = gen;
        r.hook = H;
        r.id = ++entries[H];
        r.tid = W::GetCurrentThreadId();
        r.confirmed = verifiedThread.load();
        const bool worker = r.tid != r.confirmed;
        if (worker) { ++workers; ++workerEpoch; }
        const bool repeated = H == Animation && context.update && context.animInUpdate++ > 0;
        const auto saved = context;
        struct Restore {
            Context prior;
            bool worker;
            ~Restore() { context = prior; if (worker) --workers; }
        };
        bool sampled{};
        {
            Restore reset{ saved, worker };
            r.depth = context.depth++;
            if constexpr (H == Update) {
                context.update = r.id;
                context.animInUpdate = 0;
            }
            if constexpr (H == Animation) context.anim = r.id;
            r.update = context.update;
            r.anim = context.anim;
            sampled = context.sampling || (r.id - 1) % cfg.every < cfg.burst;
            context.sampling = sampled;
            if (sampled) Mark(r.pre, r, self);
            if constexpr (H == Update)
                if (!worker && !r.depth) PoseAD(self, r, arg, sampled);
            const auto begin = Now();
            invoke();
            r.originalNs = Now() - begin;
            if constexpr (H == Animation)
                if (self && arg > 0 && std::isfinite(arg) && gen == session.load())
                    animationPulse.store(Pulse(self,gen),std::memory_order_release);
            if (sampled) Mark(r.post, r, self);
        }
        try { Commit(r, sampled, repeated, start); } catch (...) {}
    }

    bool In(REL::Segment segment, std::uintptr_t ptr, std::size_t bytes)
    {
        return segment.size() >= bytes && ptr >= segment.address() &&
            ptr - segment.address() <= segment.size() - bytes;
    }

#include "RPAEntryGate.h"

    template <Hook H>
    void Inspect(const char* phase, bool install)
    {
        const auto& module = REL::Module::get();
        const auto game = module.base();
        const auto target = targets.fn[H];
        const auto addr = targets.table ? targets.table + slots[H] * sizeof(void*) : 0;
        const auto ours = reinterpret_cast<Addr>(&Thunk<H>);
        const auto* name = names[H];
        Addr actual{};
        const bool valid = addr && addr % 8 == 0 && In(module.segment(REL::Segment::rdata), addr, 8)
            && diag::Page(addr).owner() == game && diag::Read(addr, actual);
        const bool originalValid = target && In(module.segment(REL::Segment::textx), target, 16) &&
            diag::Page(target).owner() == game && diag::Page(target).executable();
        const auto disk = valid ? diag::DiskRva(diag::PathOf(nullptr), game, addr) : 0;
        spdlog::trace("SLOT phase={} hook={} slot={:X} table={:X} cell={:X} AL={:X} current={:X} diskRVA={:X} diskMatchesAL={} diskMatchesCurrent={} ours={}",
            phase, name, slots[H], targets.table, addr, target, actual, disk,
            disk && target - game == disk, disk && actual - game == disk, actual == ours);
        diag::Describe("cell", addr);
        diag::Describe("expected", target);
        if (!install) {
            if (actual == ours) diag::Describe("current-own-probe", actual);
            else if (valid && actual) diag::Trace("later-head", actual, game);
            spdlog::trace("RECHECK {} linked={} head={} saved={:X} callbacks={} returned={} reentry={} action=observe_only",
                name, linked[H].load(), !valid ? "unknown" : actual == ours ? "self" :
                linked[H].load() ? "changed" : "not_installed", chains[H].saved,
                chains[H].callbacks.load(), chains[H].returned.load(), chains[H].reentry.load());
            return;
        }
        const auto path = valid && actual ? diag::Trace("current", actual, game) : diag::PathKind::Incomplete;
        if (originalValid && actual != target) diag::Trace("expected", target, game);
        chain::Lease lease;
        const char* why = !cfg.enabled[H] ? "INI" : linked[H].load() ? "already_linked" :
            !valid ? "invalid_table_or_cell" : !originalValid ? "invalid_AL_target" :
            chain::Validate(game, target, actual, disk, path, ours, lease);
        for (unsigned k = 0; !why && k < Count; ++k) {
            if (k == H) continue;
            Addr other{};
            if (actual == targets.fn[k] || actual == chains[k].saved ||
                (diag::Read(targets.table + slots[k]*sizeof(Addr), other) && other == actual))
                why = "ambiguous_slot_alias";
        }
        if (!why) {
            auto* cell = reinterpret_cast<Addr*>(addr);
            U32 old{}, ignored{};
            const auto protect = diag::Page(addr).info.Protect & 0xff;
            const bool writable = protect == PAGE_EXECUTE_READWRITE || protect == W::PAGE_READWRITE;
            if (!writable && !W::VirtualProtect(cell, sizeof(*cell), W::PAGE_READWRITE, &old)) why = "page_protection";
            else {
                why = chain::Publish(cell, actual, &Thunk<H>, original<H>, lease);
                if (!why) {
                    chains[H].saved = actual;
                    chains[H].probe = ours;
                    linked[H].store(true);
                }
                if (!writable && !W::VirtualProtect(cell, sizeof(*cell), old, &ignored))
                    spdlog::error("Could not restore vtable page protection");
            }
        }
        if (why) spdlog::warn("SKIP {} slot={:X} reason={}", name, slots[H], why);
        else spdlog::debug("ON {} slot={:X} mode={} saved={:X} probe={:X} abi={} state=installed_awaiting_callback",
            name, slots[H], actual == target ? "native" : "chained_image", actual, ours,
            H == Modify ? "player_update_data_ref" : "player_float");
    }

    void InspectAll(const char* phase, bool install)
    {
        Inspect<Update>(phase, install);
        Inspect<Animation>(phase, install);
        Inspect<Modify>(phase, install);
    }

#include "RPABoundary.h"
#include "RPAMenu.h"

    void Start()
    {
        dataThread = W::GetCurrentThreadId();
        ReadConfig(std::filesystem::path(diag::PathOf(nullptr)).parent_path() / L"Data/SKSE/Plugins/TMS_RPA.ini");
        RegisterMenu();
        RegisterMenuGate();
        if (REL::Module::IsVR()) {
            spdlog::warn("SKIP all three player probes: VR target IDs and thread layout unverified");
            return;
        }
        const bool ae = REL::Module::IsAE();
        const auto& mod = REL::Module::get();
        const auto game = mod.base();
        diag::Describe("game", game);
        const REL::Offset2ID index;
        const U64 ids[]{ ae ? 208040u : 261916u, ae ? 40447u : 39375u, ae ? 40521u : 39445u,
            ae ? 40758u : 39671u, ae ? 403449u : 516943u, ae ? 403521u : 517014u,
            ae ? 400802u : 514642u, ae ? 400327u : 514178u, ae ? 207105u : 259551u,
            ae ? 36564u : 35565u, ae ? 35409u : 34553u, ae ? 403107u : 516848u,
            ae ? 206313u : 258314u, ae ? 35423u : 0u, ae ? 403104u : 0u,
            ae ? 380506u : 0u, ae ? 39066u : 38110u, ae ? 39055u : 38099u,
            ae ? 37491u : 36492u, ae ? 37952u : 36927u, ae ? 38590u : 37637u,
            ae ? 37243u : 36259u, ae ? 37953u : 36928u, ae ? 29924u : 29090u, ae ? 13878u : 13789u };
        constexpr const char* labels[]{ "PlayerVT", "AD", "7D", "79", "MainCell", "PlayerCell",
            "CameraCell", "UICell", "MainVT", "MainUpdate", "JoinCandidate", "ServerCell",
            "ServerVT", "ServerProc", "Managers", "EndDescriptor", "EndFunc", "PlayerJob","Ragdoll","Blocking","Attacking","Midair","Moving","ConditionItem","Sky" };
        Addr addresses[std::size(ids)]{};
        unsigned hits[std::size(ids)]{};
        for (const auto& item : index) {
            for (unsigned i = 0; i < std::size(ids); ++i)
                if (ids[i] && item.id == ids[i] && item.offset) {
                    ++hits[i];
                    addresses[i] = game + item.offset;
                }
        }
        for (unsigned i = 0; i < std::size(ids); ++i) {
            if (!ids[i]) continue;
            const Addr direct = hits[i] == 1 ? REL::ID(ids[i]).address() : 0;
            spdlog::trace("AL key={} id={} matches={} indexVA={:X} forwardVA={:X} RVA={:X}",
                labels[i], ids[i], hits[i], addresses[i], direct, direct ? direct-game : 0);
            if (!direct || direct != addresses[i]) {
                spdlog::warn("AL invalid or ambiguous ID {}", ids[i]);
                addresses[i] = 0;
            }
        }
        targets.table = addresses[0];
        poseQueriesAvailable=InGame(addresses[18],8,REL::Segment::textx) &&
            InGame(addresses[19],8,REL::Segment::textx) && InGame(addresses[20],8,REL::Segment::textx) &&
            InGame(addresses[21],8,REL::Segment::textx) && InGame(addresses[22],8,REL::Segment::textx);
        weatherAvailable=InGame(addresses[23],8,REL::Segment::textx) && InGame(addresses[24],8,REL::Segment::textx);
        static_assert(std::size(ids)==std::size(labels));
        unsigned resolved{},requested{};
        for (unsigned i=0;i<std::size(ids);++i) {
            requested+=ids[i]!=0;
            resolved+=addresses[i]!=0;
        }
        spdlog::info("AL route={} ids={}/{} pose={} weather={}",ae?"AE":"SE",resolved,requested,
            poseQueriesAvailable,weatherAvailable);
        jobs = { addresses[9], addresses[10], addresses[11], addresses[12], addresses[13],
                 addresses[14], addresses[15], addresses[16], addresses[17] };
        diag::Describe("PlayerVT", targets.table);
        for (unsigned h = 0; h < Count; ++h) targets.fn[h] = addresses[h+1];
        targets.globals = true;
        for (unsigned i = 4; i < 8; ++i) {
            if (!In(mod.segment(REL::Segment::data), addresses[i], 8) ||
                !diag::Page(addresses[i]).readable() || diag::Page(addresses[i]).owner() != game) {
                targets.globals = false;
                addresses[i] = 0;
                spdlog::warn("matrix gate invalid data ID {}", ids[i]);
            }
        }
        targets.mainCell = addresses[4];
        if (In(mod.segment(REL::Segment::rdata), addresses[8], 8)) targets.mainVtable = addresses[8];
        PrepareTrace();
        InspectAll("DataLoaded", true);
        CheckPhase("DataLoaded", false);
        ready.store(true);
    }

    void OnMessage(SKSE::MessagingInterface::Message* msg)
    {
        if (!msg) return;
        using M = SKSE::MessagingInterface;
        if (msg->type == M::kDataLoaded) {
            static std::once_flag once;
            try { std::call_once(once, Start); }
            catch (...) { spdlog::error("RPA probe initialization failed"); }
        } else if (msg->type == M::kPreLoadGame || msg->type == M::kPostLoadGame || msg->type == M::kNewGame) {
            if (!ready.load()) return;
            const bool live = msg->type == M::kNewGame || (msg->type == M::kPostLoadGame && msg->data != nullptr);
            const auto phase = msg->type == M::kNewGame ? "NewGame" :
                msg->type == M::kPreLoadGame ? "PreLoadGame" : "PostLoadGame";
            if (msg->type == M::kPreLoadGame || msg->type == M::kNewGame) ResetMenuGate(phase);
            const auto gen = (session.load() + 2) & ~U64{1};
            session.store(gen);
            verifiedThread.store(0);
            try {
                if (live) InspectAll(phase, false);
                const auto tid = CheckPhase(phase, live);
                if (tid) {
                    static std::once_flag attempted;
                    std::call_once(attempted, []() noexcept {
                        try { InstallBoundaries(); } catch (...) { spdlog::error("Boundary initialization failed"); }
                    });
                }
                if (live) {
                    std::scoped_lock guard(batchLock);
                    if (active && !active->stats[Update].count && !active->stats[Animation].count &&
                        !active->stats[Modify].count) active->since = Now();
                    verifiedThread.store(tid);
                    session.store(gen | 1);
                }
                if (live) {
                    const auto* block = !tid ? "thread" : !targets.globals ? "globals" :
                        !linked[Update].load() ? "AD" : !linked[Animation].load() ? "7D" :
                        !poseQueriesAvailable ? "pose_queries" : !controllerVerified ? "controller" :
                        !installedJoin.load() ? "MainJoin" : nullptr;
                    if (block) spdlog::warn("COMPAT gen={} blocked={} AD={} 7D={} controller={} MainJoin={}",
                        session.load(),block,linked[Update].load(),linked[Animation].load(),controllerVerified,installedJoin.load());
                    else spdlog::info("COMPAT gen={} hooks=ready AD=on 7D=on MainJoin=on weather={}",
                        session.load(),weatherAvailable);
                } else spdlog::debug("SESSION {} gen={} live=false",phase,session.load());
            } catch (...) { spdlog::error("Lifecycle diagnostic failed, generation closed"); }
        }
    }

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* skse)
{
    if (!skse || skse->IsEditor()) return false;
    SKSE::Init(skse);
    loadThread = W::GetCurrentThreadId();
    spdlog::info("TMS_RPA 1.0.9 runtime={} SKSE={} SE={} AE={} VR={}",
        REL::Module::get().version().string(), REL::Version::unpack(skse->SKSEVersion()).string(),
        REL::Module::IsSE(), REL::Module::IsAE(), REL::Module::IsVR());
    const auto* messaging = SKSE::GetMessagingInterface();
    return messaging && messaging->RegisterListener("SKSE", OnMessage);
}
