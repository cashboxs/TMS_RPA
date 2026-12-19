// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

using EndFn = void (*)(void*);
using JoinFn = void (*)();
extern "C" U32 CallJoinOnce(JoinFn);
std::atomic<EndFn> savedEnd{};
std::atomic<JoinFn> savedJoin{};
bool controllerVerified{};
using Byte = unsigned char;
using Body = std::array<Byte,62>;
Body installedBody{};
Addr waitCell{}, waitTarget{};
extern "C" {
    void RpaReplay();
    void RpaDispatch();
    Addr RpaSiteReturn{}, RpaServerCell{}, RpaContinue{}, RpaObserver{};
}

bool SameRoutine()
{
    Body current{};
    Addr target{};
    return diag::Read(jobs.sync,current) && current==installedBody &&
        diag::Read(waitCell,target) && target==waitTarget;
}

struct Server {
    Addr vt{};
    unsigned char pad[0x58]{};
    Addr done{};
    U32 request{}, state{};
    unsigned char shutdown{}, processing{};
};
static_assert(offsetof(Server, state) == 0x6C && offsetof(Server, processing) == 0x71);

bool Snapshot(Server& s, Addr& instance) noexcept
{
    Addr again{};
    return jobs.cell && diag::Read(jobs.cell, instance) && instance && !(instance & 7) &&
        diag::Read(instance, s) && jobs.vt && s.vt == jobs.vt && s.done && s.done != ~Addr{} &&
        !s.shutdown && diag::Read(jobs.cell, again) && again == instance;
}

const char* Transition(const Server& a, const Server& b, Addr first, Addr last) noexcept
{
    if (!first || first != last || a.done != b.done) return "server_changed";
    if (a.state != 1) return "not_jobs";
    if (b.state || b.request || b.processing) return "not_idle";
    return nullptr;
}

struct ListTable {
    Addr array{}, capacity{};
    U32 size{};
};
struct Manager { Addr local{}, done{}, end{}; };
bool ListContext(Record& r) noexcept
{
    ListTable table{}, check{};
    if (!jobs.lists || !jobs.descriptor || !diag::Read(jobs.lists, table) ||
        !table.array || !table.size || table.size > 32 || (table.array & 7)) return false;
    for (U32 i = 0; i < table.size; ++i) {
        const auto cell = table.array + i * sizeof(Addr);
        Addr item{}, again{};
        Manager m{}, last{};
        if (!diag::Read(cell, item) || !item || (item & 7) ||
            !diag::Read(item, m) || m.end != jobs.descriptor) continue;
        U64 version{}, verify{};
        if (!m.local || (m.local & 7) || !m.done || !diag::Read(m.local + 0xA0, version) ||
            !diag::Read(item, last) || last.local != m.local || last.end != m.end || last.done != m.done ||
            !diag::Read(cell, again) || again != item || !diag::Read(jobs.lists, check) ||
            check.array != table.array || check.size != table.size ||
            !diag::Read(m.local + 0xA0, verify) || version != verify) return false;
        r.list = Token(m.local);
        r.version = version;
        return true;
    }
    return false;
}

void Stamp(Sample& s) noexcept
{
    s.seq = ++order;
    s.ns = Now();
    s.concurrent = workers.load();
}

void BeginBoundary(Record& r, Hook h, U64 gen) noexcept
{
    r.hook = h;
    r.generation = gen;
    r.tid = W::GetCurrentThreadId();
    r.confirmed = verifiedThread.load();
    r.id = ++entries[h];
    r.depth = context.depth;
    r.anim = context.anim;
    r.update = context.update;
}

bool Selected(U64 n) noexcept { return n && (n-1) % cfg.every < cfg.burst; }

void OnEnd(void* arg)
{
    const auto originalEnd = savedEnd.load(std::memory_order_acquire);
    const auto gen = session.load();
    if (!(gen & 1)) return originalEnd(arg);
    const auto start = Now();
    Record r;
    BeginBoundary(r, ListEnd, gen);
    const bool sample = Selected(r.id);
    if (sample) Stamp(r.pre);
    const auto begin = Now();
    originalEnd(arg);
    r.originalNs = Now() - begin;
    const auto completed = ++endReturns;
    if (sample) {
        Stamp(r.post);
        r.endsAfter = completed;
        r.gate = arg ? "unexpected_arg" : ListContext(r) ? "list_return" : "unknown_list";
        if (gen != session.load()) r.gate = "session_changed";
    }
    try { Commit(r, sample, false, start); } catch (...) { ++endDrops; }
}

#include "RPAArmPose.h"

void OnJoin()
{
    const auto originalJoin = savedJoin.load(std::memory_order_acquire);
    const auto gen = session.load();
    if (!(gen & 1)) return originalJoin();
    const auto start = Now();
    Record r;
    BeginBoundary(r, Join, gen);
    static thread_local U64 lastAD{};
    const auto ad = entries[Update].load();
    const bool sample = Selected(r.id) || (ad != lastAD && Selected(ad));
    lastAD = ad;
    bool poseThread=installedJoin.load() && r.confirmed && r.tid==r.confirmed && !r.depth;
    if (poseThread) {
        try { arm.Reset(gen); arm.Poll(); }
        catch (...) { poseThread=false; }
    }
    const bool observe=sample || (poseThread && arm.Wanted());
    Server a{}, b{};
    Addr first{}, last{};
    bool valid{};
    if (observe) {
        Stamp(r.pre);
        r.endsBefore = endReturns.load();
        valid = r.confirmed && r.tid == r.confirmed && Snapshot(a, first);
        if (valid) {
            r.server = Token(first);
            r.event = Token(a.done);
            r.before = a.state;
        }
    }
    const auto begin = Now();
    const auto eax = CallJoinOnce(originalJoin);
    r.originalNs = Now() - begin;
    const auto pulse=poseThread ? animationPulse.exchange(0) : 0;
    const auto epoch=workerEpoch.load();
    if (observe) {
        Stamp(r.post);
        r.endsAfter = endReturns.load();
        if (!r.confirmed || r.tid != r.confirmed) {
            r.gate = "thread";
            r.post.status = r.confirmed ? Worker : ThreadMismatch;
        } else if (!valid || !Snapshot(b, last)) r.gate = "unknown_server";
        else if (!SameRoutine()) r.gate = "routine_changed";
        else {
            r.after = b.state;
            const auto reason = Transition(a, b, first, last);
            if (!reason) r.waitCode = eax;
            if (reason) r.gate = reason;
            else if (eax != WAIT_OBJECT_0) r.gate = "wait_unsuccessful";
            else if (!controllerVerified) r.gate = "controller_unverified";
            else if (r.depth || r.post.concurrent || session.load() != gen) r.gate = "busy_or_closed";
            else {
                r.gate = "jobs_to_idle";
                if (sample) ListContext(r);
                if (MatrixGate(r.tid)) {
                    try {
                        auto* self = Player::GetSingleton();
                        r.post.actor = Token(reinterpret_cast<Addr>(self));
                        r.post.status = Capture(self, gen, r.post.pose);
                        Server c{};
                        Addr current{};
                        if (r.post.status == Ok && (!Snapshot(c, current) ||
                            Transition(a, c, first, current) || session.load() != gen))
                            r.post.status = Changed;
                    } catch (...) { r.post.status = Error; }
                }
            }
        }
    }
    if (poseThread) {
        try { ApplyArm(r,a,first,epoch,pulse); arm.Flush(); }
        catch (...) { arm.last.owned=false; arm.enabled=false; }
    }
    try { Commit(r, sample, false, start); } catch (...) {}
}

Addr Rip(Addr next, const Byte* operand)
{
    std::int32_t d{};
    std::memcpy(&d, operand, 4);
    return next + d;
}

bool JoinShape(const Body& bytes, Addr entry, Addr serverCell, Addr& import)
{
    constexpr Body expected{
        0x40,0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x1d,0,0,0,0,0x48,0x85,0xdb,
        0x74,0x26,0x83,0x7b,0x6c,1,0x75,0x20,0x48,0x8b,0x4b,0x60,0x45,0x33,0xc0,
        0xba,0xff,0xff,0xff,0xff,0xc7,0x43,0x68,0,0,0,0,0xff,0x15,0,0,0,0,
        0xc7,0x43,0x6c,0,0,0,0,0x48,0x83,0xc4,0x20,0x5b,0xc3 };
    for (unsigned i = 0; i < bytes.size(); ++i)
        if (!(i >= 9 && i < 13) && !(i >= 45 && i < 49) && bytes[i] != expected[i]) return false;
    if (Rip(entry+13, bytes.data()+9) != serverCell) return false;
    import = Rip(entry+49, bytes.data()+45);
    return true;
}

bool InGame(Addr a, std::size_t n, REL::Segment::Name section)
{
    const auto& mod = REL::Module::get();
    const diag::Page p(a);
    return a && p.owner() == mod.base() && p.image() && p.readable() &&
        In(mod.segment(section), a, n) && (section != REL::Segment::textx || p.executable());
}

std::vector<Byte> Function(Addr entry, bool includeChain = false)
{
    DWORD64 image{};
    RUNTIME_FUNCTION f{};
    if (!InGame(entry, 1, REL::Segment::textx)) return {};
    const auto* meta = RtlLookupFunctionEntry(entry, &image, nullptr);
    if (!meta || image != REL::Module::get().base() ||
        !diag::Read(reinterpret_cast<Addr>(meta), f) || entry != image + f.BeginAddress ||
        f.EndAddress <= f.BeginAddress || f.EndAddress - f.BeginAddress > 0x2000) return {};
    auto end = f.EndAddress;
    if (includeChain) {
        DWORD64 owner{};
        RUNTIME_FUNCTION part{}, parent{};
        const auto* link = RtlLookupFunctionEntry(image + end, &owner, nullptr);
        std::array<Byte,4> header{};
        if (link && owner == image && diag::Read(reinterpret_cast<Addr>(link),part) &&
            part.BeginAddress == end && part.EndAddress > end && part.EndAddress-f.BeginAddress <= 0x2000 &&
            diag::Read(image+part.UnwindData,header) && header[0]==0x21 &&
            diag::Read(image+part.UnwindData+4+((header[2]+1)&~1)*2,parent) &&
            parent.BeginAddress==f.BeginAddress && parent.EndAddress==end && parent.UnwindData==f.UnwindData)
            end = part.EndAddress;
    }
    std::vector<Byte> bytes(end - f.BeginAddress);
    SIZE_T got{};
    if (!InGame(entry, bytes.size(), REL::Segment::textx) ||
        !ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(entry), bytes.data(), bytes.size(), &got)
        || got != bytes.size()) return {};
    return bytes;
}

bool ImportIs(Addr cell, const char* name)
{
    Addr target{};
    const auto api = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), name);
    return api && diag::Page(cell).owner() == REL::Module::get().base() &&
        diag::Read(cell, target) && target == reinterpret_cast<Addr>(api);
}

bool FindImportCall(const std::vector<Byte>& code, Addr entry, const char* name, Addr* import=nullptr)
{
    for (std::size_t i=0; i+6<=code.size(); ++i) {
        if (code[i]!=0xff || code[i+1]!=0x15) continue;
        const auto cell=Rip(entry+i+6,code.data()+i+2);
        if (ImportIs(cell,name)) {
            if (import) *import=cell;
            return true;
        }
    }
    return false;
}

bool ReferencesAddress(const std::vector<Byte>& code, Addr entry, Addr target)
{
    for (std::size_t i=0; i+4<=code.size(); ++i) {
        std::int32_t displacement{};
        std::memcpy(&displacement,code.data()+i,4);
        if (static_cast<Addr>(static_cast<std::int64_t>(entry+i+4)+displacement)==target) return true;
    }
    return false;
}

void LogCodeBytes(const char* tag, Addr base, const std::vector<Byte>& bytes)
{
    for (std::size_t offset=0; offset<bytes.size(); offset+=64) {
        const auto count=std::min<std::size_t>(64,bytes.size()-offset);
        std::string hex;
        hex.reserve(count*2);
        for (std::size_t i=0; i<count; ++i) fmt::format_to(std::back_inserter(hex),"{:02X}",bytes[offset+i]);
        spdlog::debug("{} base={:X} off={:X} bytes={}",tag,base,offset,hex);
    }
}

bool Controller()
{
    Addr proc{};
    if (!InGame(jobs.vt, 16, REL::Segment::rdata) || !diag::Read(jobs.vt+8, proc) ||
        (jobs.controller && jobs.controller != proc)) return false;
    const auto code = Function(proc,true);
    spdlog::debug("SERVER proc={:X} bytes={} AL={:X}",proc,code.size(),jobs.controller);
    constexpr Byte before[]{0x48,0x8b,0x4f,8,0x45,0x33,0xc0,0xba,0xff,0xff,0xff,0xff,0xff,0x15};
    constexpr Byte after[]{0x48,0x8b,0x47,0x10,0x48,0x85,0xc0,0x74,4,0x33,0xc9,0xff,0x10};
    constexpr Byte signal[]{0x49,0x8b,0x4e,0x60,0xff,0x15};
    bool waited{};
    for (std::size_t i=0; i+10<=code.size(); ++i) {
        const auto* p = code.data()+i;
        if (i+31<=code.size() && !std::memcmp(p,before,14) && !std::memcmp(p+18,after,13) &&
            ImportIs(Rip(proc+i+18,p+14), "WaitForSingleObjectEx")) waited = true;
        if (waited && !std::memcmp(p,signal,6) && ImportIs(Rip(proc+i+10,p+6), "SetEvent")) return true;
    }
    if (!REL::Module::IsAE()) {
        const bool wait=FindImportCall(code,proc,"WaitForSingleObjectEx");
        const bool signal=FindImportCall(code,proc,"SetEvent");
        spdlog::debug("CONTROLLER SE check wait={} signal={} bytes={}",wait,signal,code.size());
        if (!wait || !signal) LogCodeBytes("SE_SERVER_HEX",proc,code);
        return wait && signal;
    }
    return false;
}

Addr MainSite(const std::vector<Byte>& code, Addr main, Addr target)
{
    Addr found{};
    for (std::size_t i=0; i+5<=code.size(); ++i) {
        if (code[i] != 0xe8 || Rip(main+i+5,code.data()+i+1) != target) continue;
        if (found || i<17 || i+14>code.size()) return 0;
        const auto* p = code.data()+i;
        if (p[-14] != 0x74 || p[-13] != 12 || p[-12] != 0x48 || p[-11] != 0x8b ||
            p[-10] != 0x0d || p[-5] != 0xe8 || p[5] != 0x83 || p[6] != 0x3d || p[11] != 2 ||
            p[12] != 0x74) return 0;
        found = main+i;
    }
    return found;
}

bool ReplaceOperand(Addr site, Addr oldTarget, Addr relay)
{
    const auto cell = (site+1) & ~Addr{7};
    const auto offset = (site+1)-cell;
    U64 expected{};
    if (offset > 4 || !diag::Read(cell, expected)) return false;
    auto desired = expected;
    auto* p = reinterpret_cast<Byte*>(&desired)+offset;
    if (Rip(site+5,p) != oldTarget) return false;
    const auto delta = static_cast<std::int64_t>(relay) - static_cast<std::int64_t>(site+5);
    if (delta < INT32_MIN || delta > INT32_MAX) return false;
    const auto disp = static_cast<std::int32_t>(delta);
    std::memcpy(p, &disp, sizeof disp);
    auto* ptr = reinterpret_cast<U64*>(cell);
    DWORD old{}, ignored{};
    if (!::VirtualProtect(ptr, 8, PAGE_EXECUTE_READWRITE, &old)) return false;
    Byte opcode{};
    const bool ok = diag::Read(site,opcode) && opcode == 0xe8 &&
        std::atomic_ref(*ptr).compare_exchange_strong(expected, desired);
    if (ok) FlushInstructionCache(GetCurrentProcess(), ptr, 8);
    if (!::VirtualProtect(ptr, 8, old, &ignored)) spdlog::error("MainJoin protection restore failed");
    return ok;
}

enum class Publication { Call64, Call128, Split };
constexpr Publication Plan(Addr site)
{
    if (((site+1)&7)<=4) return Publication::Call64;
    return ((site+1)&15)<=12 ? Publication::Call128 : Publication::Split;
}
struct alignas(16) Word16 { long long lo{},hi{}; };
static_assert(sizeof(Word16)==16);
bool Compare16(Word16* dst, Word16 expected, Word16 desired)
{
    if ((reinterpret_cast<Addr>(dst)&15) || !IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128)) return false;
    return _InterlockedCompareExchange128(&dst->lo,desired.hi,desired.lo,&expected.lo)!=0;
}
bool Publish16(Addr base, Word16 expected, Word16 desired)
{
    if ((base&15) || !InGame(base,16,REL::Segment::textx)) return false;
    auto* dest=reinterpret_cast<Word16*>(base);
    DWORD old{},ignored{};
    if (!::VirtualProtect(dest,16,PAGE_EXECUTE_READWRITE,&old)) return false;
    const bool ok=Compare16(dest,expected,desired);
    if (ok) FlushInstructionCache(GetCurrentProcess(),dest,16);
    if (!::VirtualProtect(dest,16,old,&ignored)) spdlog::error("MainJoin wide protection restore failed");
    return ok;
}
bool Redirect16(Word16& word, Addr base, Addr ip, Addr relay, bool load)
{
    const auto pos=ip-base;
    if ((base&15) || pos>(load?9u:11u)) return false;
    auto* p=reinterpret_cast<Byte*>(&word)+pos;
    if (load) {
        if (pos!=6 || p[0]!=0x48 || p[1]!=0x8B || p[2]!=0x1D ||
            Rip(ip+7,p+3)!=jobs.cell) return false;
    } else if (p[0]!=0xE8 || Rip(ip+5,p+1)!=jobs.sync) return false;
    const auto distance=static_cast<std::int64_t>(relay)-static_cast<std::int64_t>(ip+5);
    if (distance<INT32_MIN || distance>INT32_MAX) return false;
    const auto delta=static_cast<std::int32_t>(distance);
    if (load) { p[0]=0xE9; p[5]=p[6]=0x90; }
    std::memcpy(p+1,&delta,4);
    return true;
}

const char* InstallSeJoin()
{
    if (!cfg.join) return "INI";
    if (!InGame(jobs.cell,8,REL::Segment::data) || !InGame(jobs.vt,16,REL::Segment::rdata))
        return "server_ids";
    const auto code=Function(jobs.main);
    if (code.empty()) return "se_main_unreadable";
    struct Candidate { Addr site{}, target{}, wait{}; std::size_t bytes{}; };
    Candidate found{};
    unsigned count{};
    for (std::size_t i=0; i+5<=code.size(); ++i) {
        if (code[i]!=0xe8) continue;
        const auto target=Rip(jobs.main+i+5,code.data()+i+1);
        if (!InGame(target,1,REL::Segment::textx)) continue;
        const auto f=Function(target);
        if (f.empty() || f.size()<16 || f.size()>512) continue;
        Addr wait{};
        if (!FindImportCall(f,target,"WaitForSingleObjectEx",&wait)) continue;
        if (!ReferencesAddress(f,target,jobs.cell)) continue;
        ++count;
        spdlog::debug("SE_JOIN_CAND call={:X} target={:X} bytes={} wait={:X}",
            jobs.main+i,target,f.size(),wait);
        if (count==1) found={jobs.main+i,target,wait,f.size()};
    }
    if (!count) {
        LogCodeBytes("SE_MAIN_HEX",jobs.main,code);
        return "se_join_candidate_missing";
    }
    if (count!=1) return "se_join_candidate_ambiguous";
    jobs.sync=found.target;
    const auto site=found.site;
    const auto plan=Plan(site);
    spdlog::debug("SE_JOIN site={:X} target={:X} bytes={} method={} mod16={}",
        site,jobs.sync,found.bytes,
        plan==Publication::Call64?"call64":plan==Publication::Call128?"call128":"filtered_load",
        (site+1)&15);
    if (plan==Publication::Split) return "se_join_split_unsupported";
    Body body{};
    if (!diag::Read(jobs.sync,body)) return "se_join_body_unreadable";
    installedBody=body;
    waitCell=found.wait;
    if (!diag::Read(waitCell,waitTarget) || !ImportIs(waitCell,"WaitForSingleObjectEx")) return "wait_changed";
    const auto* pool=SKSE::GetTrampolineInterface();
    if (!pool || !pool->Version()) return "no_branch_pool";
    auto* stub=static_cast<Byte*>(pool->AllocateFromBranchPool(14));
    const diag::Page page(reinterpret_cast<Addr>(stub));
    if (!stub || !page.executable() || (page.info.Protect & 0xff)!=PAGE_EXECUTE_READWRITE)
        return "no_writable_executable_relay";
    const Byte jump[]{0xff,0x25,0,0,0,0};
    const Addr callback=reinterpret_cast<Addr>(&OnJoin);
    std::memcpy(stub,jump,6);
    std::memcpy(stub+6,&callback,8);
    if (!FlushInstructionCache(GetCurrentProcess(),stub,14)) return "relay_flush";
    const auto fresh=Function(jobs.main);
    const auto offset=site-jobs.main;
    if (fresh.size()<offset+5 || fresh[offset]!=0xe8 ||
        Rip(site+5,fresh.data()+offset+1)!=jobs.sync) return "se_changed";
    Body current{};
    if (!diag::Read(jobs.sync,current) || current!=body) return "se_join_body_changed";
    savedJoin.store(reinterpret_cast<JoinFn>(jobs.sync),std::memory_order_release);
    if (plan==Publication::Call64) {
        if (!ReplaceOperand(site,jobs.sync,reinterpret_cast<Addr>(stub))) return "call_race_or_range";
    } else {
        const auto base=site&~Addr{15};
        Word16 expected{};
        if (!diag::Read(base,expected)) return "call128_unreadable";
        auto desired=expected;
        if (!Redirect16(desired,base,site,reinterpret_cast<Addr>(stub),false)) return "call128_shape";
        if (!Publish16(base,expected,desired)) return "call128_cas_rejected";
    }
    installedJoin=true;
    return nullptr;
}

const char* InstallJoin()
{
    if (!cfg.join) return "INI";
    if (!REL::Module::IsAE()) return InstallSeJoin();
    if (!InGame(jobs.cell,8,REL::Segment::data) || !InGame(jobs.vt,16,REL::Segment::rdata))
        return "server_ids";
    const auto code = Function(jobs.main);
    const auto site = MainSite(code,jobs.main,jobs.sync);
    Body body{};
    Addr import{};
    if (!jobs.sync || Function(jobs.sync).size()!=body.size() || !diag::Read(jobs.sync,body))
        return "join_boundary";
    const auto shape = JoinShape(body,jobs.sync,jobs.cell,import);
    spdlog::debug("JOIN MainBytes={} site={:X} offset={:X} callee={:X} shape={} waitCell={:X} controller={}",
        code.size(), site, site ? site-jobs.main : 0, jobs.sync, shape, import, controllerVerified);
    if (!shape || !ImportIs(import,"WaitForSingleObjectEx")) return "join_shape_or_wait_import";
    if (!site) return "missing_ambiguous_or_modified_call";
    const auto plan=Plan(site);
    const bool split=plan==Publication::Split;
    spdlog::debug("JOIN_PLAN method={} operand_mod16={} cx16={}",
        split?"filtered_load":plan==Publication::Call128?"call128":"call64",
        (site+1)&15,IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128)!=0);
    if (plan!=Publication::Call64 && !IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128))
        return "split_operand_no_cx16";
    if (split && ((jobs.sync&15) || !controllerVerified)) return "split_operand_unsafe_entry";
    const auto* pool = SKSE::GetTrampolineInterface();
    if (!pool || !pool->Version()) return "no_branch_pool";
    auto* stub = static_cast<Byte*>(pool->AllocateFromBranchPool(14));
    const diag::Page page(reinterpret_cast<Addr>(stub));
    if (!stub || !page.executable() || (page.info.Protect & 0xff)!=PAGE_EXECUTE_READWRITE)
        return "no_writable_executable_relay";
    const Addr callback = split ? reinterpret_cast<Addr>(&RpaDispatch) : reinterpret_cast<Addr>(&OnJoin);
    const Byte jump[]{0xff,0x25,0,0,0,0};
    std::memcpy(stub,jump,6);
    std::memcpy(stub+6,&callback,8);
    if (!FlushInstructionCache(GetCurrentProcess(),stub,14)) return "relay_flush";
    Body check{};
    if (MainSite(Function(jobs.main),jobs.main,jobs.sync)!=site ||
        !diag::Read(jobs.sync,check) || check!=body) return "changed";
    waitCell = import;
    installedBody = body;
    if (!diag::Read(waitCell,waitTarget) || !ImportIs(waitCell,"WaitForSingleObjectEx")) return "wait_changed";
    if (plan==Publication::Call64) {
        savedJoin.store(reinterpret_cast<JoinFn>(jobs.sync), std::memory_order_release);
        if (!ReplaceOperand(site,jobs.sync,reinterpret_cast<Addr>(stub))) return "call_race_or_range";
    } else {
        const auto ip=split?jobs.sync+6:site;
        const auto base=ip&~Addr{15};
        Word16 expected{};
        if (!diag::Read(base,expected)) return "split_operand_unreadable";
        if (split && std::memcmp(&expected,body.data(),16)) return "split_entry_changed";
        auto desired=expected;
        if (!Redirect16(desired,base,ip,reinterpret_cast<Addr>(stub),split)) return "split_redirect_range_or_shape";
        if (split) {
            RpaSiteReturn=site+5;
            RpaServerCell=jobs.cell;
            RpaContinue=jobs.sync+13;
            RpaObserver=reinterpret_cast<Addr>(&OnJoin);
            std::memcpy(installedBody.data(),&desired,16);
        }
        if (MainSite(Function(jobs.main),jobs.main,jobs.sync)!=site ||
            !diag::Read(jobs.sync,check) || check!=body || !ImportIs(import,"WaitForSingleObjectEx"))
            return "split_precommit_changed";
        savedJoin.store(split?&RpaReplay:reinterpret_cast<JoinFn>(jobs.sync),std::memory_order_release);
        if (!Publish16(base,expected,desired)) return "split_cas_rejected";
    }
    installedJoin = true;
    return nullptr;
}

template<std::size_t N>
bool Descriptor(Addr location, Addr expected, const char (&label)[N])
{
    Addr fn{}, name{};
    char text[N]{};
    const auto base = REL::Module::get().base();
    return !(location&7) && InGame(location,16,REL::Segment::data) &&
        InGame(expected,16,REL::Segment::textx) && diag::Read(location,fn) && fn==expected &&
        diag::DiskRva(diag::PathOf(nullptr),base,location)==fn-base &&
        diag::Read(location+8,name) && InGame(name,N,REL::Segment::rdata) &&
        diag::Read(name,text) && !std::memcmp(text,label,N);
}

const char* InstallEnd()
{
    if (!cfg.end) return "INI";
    if (!controllerVerified) return "controller_unverified";
    const auto d = jobs.descriptor;
    if (!d || !jobs.controller || !InGame(jobs.lists,sizeof(ListTable),REL::Segment::data))
        return "descriptor_ids";
    if (!Descriptor(d,jobs.tail,"JobListEnd") ||
        !Descriptor(d-0x100,jobs.player,"Player animation")) return "descriptor_mismatch_or_taken";
    constexpr Byte prefix[]{0xba,4,0,0,0,0x8d,0x4a,0xfd,0xe9};
    std::array<Byte,13> tail{};
    if (!diag::Read(jobs.tail,tail) || std::memcmp(prefix,tail.data(),9) ||
        !InGame(Rip(jobs.tail+13,tail.data()+9),1,REL::Segment::textx)) return "end_body";
    if ((diag::Page(d).info.Protect & 0xff) != W::PAGE_READWRITE) return "descriptor_protection";
    Record contextCheck;
    if (!ListContext(contextCheck)) return "no_live_manager";
    spdlog::debug("END descriptor={:X} original={:X} managerList={:X} version={}",
        d,jobs.tail,contextCheck.list,contextCheck.version);
    chain::Lease empty;
    const auto reason = chain::Publish(reinterpret_cast<Addr*>(d),jobs.tail,&OnEnd,savedEnd,empty);
    installedEnd = !reason;
    return reason;
}

void InstallBoundaries()
{
    controllerVerified = Controller();
    const auto end = InstallEnd();
    spdlog::debug("{} JobListEnd result={} controller={}",end?"SKIP":"ON",end?end:"timing_only",controllerVerified);
    const auto join = InstallJoin();
    if (join) spdlog::warn("SKIP MainJoin reason={} controller={}",join,controllerVerified);
    else spdlog::debug("ON MainJoin result=call_published controller={}",controllerVerified);
}
