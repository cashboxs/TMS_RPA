// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#pragma once
#include <Windows.h>
#include <filesystem>
#include <fstream>
#include <limits>

namespace diag
{
    using Addr = std::uintptr_t;
    namespace fs = std::filesystem;

    inline std::wstring PathOf(HMODULE module)
    {
        std::wstring name(32768, L'\0');
        auto n = GetModuleFileNameW(module, name.data(), static_cast<DWORD>(name.size()));
        if (!n || n >= name.size()) return {};
        name.resize(n);
        return name;
    }

    inline std::string Utf8(const std::wstring& path)
    {
        const auto bytes = fs::path(path).u8string();
        return { reinterpret_cast<const char*>(bytes.data()), bytes.size() };
    }

    struct File {
        HANDLE handle;
        ~File() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
    };

    inline bool ReadIni(CSimpleIniA& ini, const fs::path& file)
    {
        const auto path = fs::absolute(file);
        File f{ CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr) };
        if (f.handle == INVALID_HANDLE_VALUE) {
            const auto error = GetLastError();
            spdlog::warn("INI request={} open=false win32={} defaults=true", Utf8(path.wstring()), error);
            return false;
        }
        std::wstring actual(32768, L'\0');
        auto n = GetFinalPathNameByHandleW(f.handle, actual.data(), static_cast<DWORD>(actual.size()), 0);
        if (n && n < actual.size()) actual.resize(n);
        else actual = L"<unavailable>";
        LARGE_INTEGER length{};
        if (!GetFileSizeEx(f.handle, &length) || length.QuadPart <= 0 || length.QuadPart > 65536) {
            spdlog::warn("INI request={} handlePath={} size_invalid={} defaults=true",
                Utf8(path.wstring()), Utf8(actual), length.QuadPart);
            return false;
        }
        std::string data(static_cast<std::size_t>(length.QuadPart), '\0');
        DWORD got{};
        const bool ok = ReadFile(f.handle, data.data(), static_cast<DWORD>(data.size()), &got, nullptr) &&
            got == data.size() && data.find('\0') == std::string::npos;
        const auto rc = ok ? ini.LoadData(data) : SI_FILE;
        spdlog::debug("INI request={} handlePath={} bytes={} read={} parse={} defaults={}",
            Utf8(path.wstring()), Utf8(actual), got, ok, int(rc), rc < 0);
        if (rc < 0) ini.Reset();
        return rc >= 0;
    }

    struct Page {
        MEMORY_BASIC_INFORMATION info{};
        explicit Page(Addr address)
        {
            if (address) VirtualQuery(reinterpret_cast<const void*>(address), &info, sizeof info);
        }
        Addr owner() const { return reinterpret_cast<Addr>(info.AllocationBase); }
        bool image() const { return info.Type == MEM_IMAGE; }
        bool readable() const
        {
            return info.State == MEM_COMMIT && !(info.Protect & PAGE_GUARD) && (info.Protect & 0xEE);
        }
        bool executable() const { return readable() && (info.Protect & 0xF0); }
    };

    template <class T>
    bool Read(Addr address, T& value)
    {
        static_assert(std::is_trivially_copyable_v<T>);
        Page p(address);
        const auto start = reinterpret_cast<Addr>(p.info.BaseAddress);
        if (!p.readable() || address < start || sizeof(T) > p.info.RegionSize ||
            address - start > p.info.RegionSize - sizeof(T)) return false;
        SIZE_T got{};
        return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address),
            &value, sizeof value, &got) && got == sizeof value;
    }

    inline void Describe(const char* role, Addr address)
    {
        Page p(address);
        const auto& m = p.info;
        const auto name = p.image() && p.owner() ? PathOf(reinterpret_cast<HMODULE>(p.owner())) : L"";
        spdlog::trace("ADDR {} va={:X} module={} rva={} allocation={:X} region={:X}+{:X} type={} state={:X} protect={:X}",
            role, address, name.empty() ? "<unknown>" : Utf8(name),
            p.image() ? fmt::format("{:X}", address - p.owner()) : "n/a", p.owner(),
            reinterpret_cast<Addr>(m.BaseAddress), m.RegionSize,
            p.image() ? "IMAGE" : m.Type == MEM_PRIVATE ? "PRIVATE" : m.Type == MEM_MAPPED ? "MAPPED" : "unknown",
            m.State, m.Protect);
    }

    struct Jump { const char* kind{}; Addr next{}, cell{}; };
    inline Jump Decode(Addr ip, const std::array<unsigned char, 16>& b)
    {
        auto relative = [&](unsigned offset) {
            std::int32_t displacement{};
            std::memcpy(&displacement, b.data() + offset, 4);
            return ip + offset + 4 + static_cast<Addr>(displacement);
        };
        if (b[0] == 0xE9) return { "rel32", relative(1) };
        if (b[0] == 0xEB) return { "rel8", ip + 2 + static_cast<Addr>(static_cast<std::int8_t>(b[1])) };
        const unsigned prefix = b[0] == 0x48 ? 1 : 0;
        if (b[prefix] == 0xFF && b[prefix+1] == 0x25) {
            Jump j{ "rip_indirect", 0, relative(prefix+2) };
            if (!Read(j.cell, j.next)) j.next = 0;
            return j;
        }
        if (b[0] == 0x48 && b[1] == 0xB8 && b[10] == 0xFF && b[11] == 0xE0) {
            Addr target{};
            std::memcpy(&target, b.data()+2, 8);
            return { "mov_rax_jmp", target };
        }
        return {};
    }

    enum class PathKind { Plain, InternalJump, External, Anonymous, Incomplete };
    inline PathKind Trace(const char* label, Addr entry, Addr game)
    {
        Addr visited[5]{};
        bool external = false, anonymous = false;
        for (unsigned i = 0; i < std::size(visited); ++i) {
            Describe(i ? "hop" : label, entry);
            const Page p(entry);
            if (!p.executable()) {
                spdlog::warn("PATH {} stop=not_readable_executable", label);
                return PathKind::Incomplete;
            }
            if (std::find(visited, visited+i, entry) != visited+i) {
                spdlog::warn("PATH {} stop=cycle", label);
                return PathKind::Incomplete;
            }
            visited[i] = entry;
            external |= p.image() && p.owner() != game;
            anonymous |= !p.image();
            std::array<unsigned char,16> bytes{};
            if (!Read(entry, bytes)) {
                spdlog::warn("PATH {} stop=read_failed", label);
                return PathKind::Incomplete;
            }
            const auto j = Decode(entry, bytes);
            if (!j.kind) {
                spdlog::trace("PATH {} depth={} stop=no_recognized_transfer first={:02X}{:02X}{:02X}{:02X}",
                    label, i, bytes[0], bytes[1], bytes[2], bytes[3]);
                return external ? PathKind::External : anonymous ? PathKind::Anonymous :
                    i ? PathKind::InternalJump : PathKind::Plain;
            }
            spdlog::trace("PATH {} depth={} op={} cell={:X} next={:X}", label, i, j.kind, j.cell, j.next);
            if (!j.next) return PathKind::Incomplete;
            entry = j.next;
        }
        spdlog::warn("PATH {} stop=limit", label);
        return PathKind::Incomplete;
    }

    inline Addr DiskRva(const fs::path& path, Addr game, Addr slot)
    {
        if (!game || slot < game) return 0;
        std::ifstream file(path, std::ios::binary);
        IMAGE_DOS_HEADER dos{};
        IMAGE_NT_HEADERS64 nt{}, loaded{};
        if (!file.read(reinterpret_cast<char*>(&dos), sizeof dos) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
            dos.e_lfanew <= 0 || dos.e_lfanew > 0x100000) return 0;
        file.seekg(dos.e_lfanew);
        if (!file.read(reinterpret_cast<char*>(&nt), sizeof nt) || nt.Signature != IMAGE_NT_SIGNATURE ||
            nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            nt.FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER64) ||
            nt.FileHeader.NumberOfSections > 96 || !Read(game + dos.e_lfanew, loaded) ||
            loaded.Signature != nt.Signature || loaded.FileHeader.TimeDateStamp != nt.FileHeader.TimeDateStamp ||
            loaded.OptionalHeader.SizeOfImage != nt.OptionalHeader.SizeOfImage) return 0;
        const auto rva = slot - game;
        for (unsigned i=0; i<nt.FileHeader.NumberOfSections; ++i) {
            IMAGE_SECTION_HEADER s{};
            if (!file.read(reinterpret_cast<char*>(&s), sizeof s)) break;
            if (rva < s.VirtualAddress || s.SizeOfRawData < 8 || rva-s.VirtualAddress > s.SizeOfRawData-8) continue;
            file.seekg(static_cast<std::streamoff>(s.PointerToRawData + (rva-s.VirtualAddress)));
            Addr raw{};
            if (!file.read(reinterpret_cast<char*>(&raw), 8)) break;
            const auto result = raw - nt.OptionalHeader.ImageBase;
            return result < nt.OptionalHeader.SizeOfImage ? result : 0;
        }
        return 0;
    }

    inline const char* Refusal(Addr game, Addr expected, Addr actual, Addr disk, PathKind path)
    {
        if (!expected || !actual) return "unresolved_or_empty";
        if (disk && expected - game != disk)
            return actual - game == disk ? "address_library_vs_image" : "multiple_mismatches";
        if (path == PathKind::External) return "external_module_transfer";
        if (path == PathKind::Anonymous) return "unattributed_executable";
        if (path == PathKind::Incomplete) return "incomplete_path";
        if (actual != expected) return "different_in_image_target";
        if (path == PathKind::InternalJump) return "in_image_thunk_unverified";
        return nullptr;
    }
}
