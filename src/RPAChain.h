// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#pragma once
#include "RPADiagnostics.h"

namespace chain
{
    using diag::Addr;

    struct Lease {
        HMODULE handle{};
        Lease() = default;
        Lease(const Lease&) = delete;
        Lease& operator=(const Lease&) = delete;
        ~Lease() { if (handle) FreeLibrary(handle); }
        void retain() noexcept { handle = nullptr; }
    };

    inline const char* External(Addr entry, Addr probe, Lease& lease)
    {
        const diag::Page initial(entry);
        if (!initial.image() || !initial.executable()) return "not_executable_image";
        if (initial.owner() == diag::Page(probe).owner()) return "self_module";
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                reinterpret_cast<LPCWSTR>(entry), &lease.handle)) return "module_unavailable";
        const auto base = reinterpret_cast<Addr>(lease.handle);
        const diag::Page page(entry);
        if (!base || base != initial.owner() || page.owner() != base || !page.image() ||
            !page.executable() || (page.info.Protect & 0xff) != PAGE_EXECUTE_READ)
            return "unstable_or_writable_code";
        IMAGE_DOS_HEADER dos{};
        IMAGE_NT_HEADERS64 nt{};
        if (!diag::Read(base, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
            dos.e_lfanew <= 0 || dos.e_lfanew > 0x100000 ||
            !diag::Read(base + dos.e_lfanew, nt) || nt.Signature != IMAGE_NT_SIGNATURE ||
            nt.FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
            !(nt.FileHeader.Characteristics & IMAGE_FILE_DLL) ||
            nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            nt.FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER64) ||
            nt.FileHeader.NumberOfSections > 96 || entry - base >= nt.OptionalHeader.SizeOfImage)
            return "bad_amd64_image";
        const auto load = reinterpret_cast<Addr>(GetProcAddress(lease.handle, "SKSEPlugin_Load"));
        if (!load || diag::Page(load).owner() != base || !diag::Page(load).executable() || load == entry)
            return "unknown_plugin_abi";
        for (auto exportName : { "SKSEPlugin_Query", "SKSEPlugin_Version", "SKSEPlugin_PreLoad" })
            if (entry == reinterpret_cast<Addr>(GetProcAddress(lease.handle, exportName)))
                return "plugin_export_not_hook";
        DWORD64 image{};
        const auto* metadata = RtlLookupFunctionEntry(entry, &image, nullptr);
        RUNTIME_FUNCTION function{};
        if (!metadata || image != base || !diag::Read(reinterpret_cast<Addr>(metadata), function) ||
            diag::Page(reinterpret_cast<Addr>(metadata)).owner() != base ||
            function.BeginAddress != entry - base || function.EndAddress <= function.BeginAddress ||
            function.EndAddress > nt.OptionalHeader.SizeOfImage) return "unknown_function_boundary";
        bool code = false;
        for (unsigned i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
            IMAGE_SECTION_HEADER section{};
            if (!diag::Read(base + dos.e_lfanew + sizeof nt + i * sizeof section, section))
                return "section_unreadable";
            const auto flags = section.Characteristics;
            if (section.VirtualAddress <= function.BeginAddress &&
                function.EndAddress - section.VirtualAddress <= section.Misc.VirtualSize &&
                (flags & IMAGE_SCN_CNT_CODE) && (flags & IMAGE_SCN_MEM_EXECUTE) &&
                !(flags & IMAGE_SCN_MEM_WRITE)) { code = true; break; }
        }
        if (!code) return "outside_image_code";
        std::array<unsigned char,16> bytes{};
        if (!diag::Read(entry, bytes) || diag::Decode(entry, bytes).kind ||
            bytes[0] == 0 || bytes[0] == 0xCC || bytes[0] == 0xC3 || bytes[0] == 0xC2 ||
            (bytes[0] == 0x0F && bytes[1] == 0x0B))
            return "unverified_stub";
        return nullptr;
    }

    inline const char* Validate(Addr game, Addr native, Addr observed, Addr diskRva,
        diag::PathKind path, Addr probe, Lease& lease)
    {
        if (!observed || observed == probe) return "empty_or_recursive";
        if (!native || native <= game) return "bad_native_target";
        if (observed == native || path != diag::PathKind::External)
            return diag::Refusal(game, native, observed, diskRva, path);
        if (!diskRva || native - game != diskRva) return "external_without_native_proof";
        if (diag::Page(observed).owner() == game) return "in_image_redirect";
        return External(observed, probe, lease);
    }

    template <class Fn>
    const char* Publish(Addr* cell, Addr observed, Fn replacement,
        std::atomic<Fn>& previous, Lease& lease) noexcept
    {
        static_assert(std::atomic<Fn>::is_always_lock_free);
        static_assert(std::atomic_ref<Addr>::is_always_lock_free);
        if (!cell || reinterpret_cast<Addr>(cell) % std::atomic_ref<Addr>::required_alignment ||
            !observed || !replacement || observed == reinterpret_cast<Addr>(replacement))
            return "invalid_publication";
        Fn vacant{};
        if (!previous.compare_exchange_strong(vacant, reinterpret_cast<Fn>(observed),
                std::memory_order_release, std::memory_order_relaxed))
            return "already_published";
        auto expected = observed;
        if (!std::atomic_ref(*cell).compare_exchange_strong(expected, reinterpret_cast<Addr>(replacement))) {
            previous.store(nullptr, std::memory_order_release);
            return "slot_changed";
        }
        lease.retain();
        return nullptr;
    }
}
