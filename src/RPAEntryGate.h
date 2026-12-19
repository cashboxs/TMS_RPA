// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#pragma once
#include "RPAConfig.h"
struct MenuGateEvent {
    U64 seq{}, ns{};
    unsigned char kind{};
    bool opening{};
};

struct MenuGateQueue {
    static constexpr unsigned capacity=64;
    std::array<MenuGateEvent,capacity> slots{};
    unsigned read{},write{};
    U64 emitted{}, dropped{};
    std::mutex lock;
    void Push(bool fader,bool opening,U64 ns)
    {
        std::scoped_lock guard(lock);
        if (write-read>=capacity) { ++dropped; return; }
        slots[write%capacity]=MenuGateEvent{++emitted,ns,static_cast<unsigned char>(fader?1:2),opening};
        ++write;
    }
    bool Pop(MenuGateEvent& out,U64& dropCount)
    {
        std::scoped_lock guard(lock);
        dropCount=dropped;
        if (read==write) return false;
        out=slots[read%capacity];
        ++read;
        return true;
    }
    void Reset()
    {
        std::scoped_lock guard(lock);
        read=write=0; dropped=0;
    }
};

inline MenuGateQueue g_menuGate;

struct MenuGateSink final : RE::BSTEventSink<RE::MenuOpenCloseEvent> {
    RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* event,
        RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
    {
        if (!event) return RE::BSEventNotifyControl::kContinue;
        const bool fader=event->menuName==std::string_view{"Fader Menu"};
        const bool loading=event->menuName==std::string_view{"Loading Menu"};
        if (fader || loading) g_menuGate.Push(fader,event->opening,Now());
        return RE::BSEventNotifyControl::kContinue;
    }
};

inline bool g_menuGateRegistered{};

void RegisterMenuGate();
void ResetMenuGate(const char* why);
