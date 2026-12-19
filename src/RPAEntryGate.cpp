// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#include "RPAPCH.h"
#include "RPAConfig.h"
#include "RPAEntryGate.h"

void RegisterMenuGate()
{
    if (g_menuGateRegistered) return;
    auto* ui=RE::UI::GetSingleton();
    if (!ui) { spdlog::warn("MENU_GATE ui_unavailable"); return; }
    auto* source=ui->GetEventSource<RE::MenuOpenCloseEvent>();
    if (!source) { spdlog::warn("MENU_GATE source_unavailable"); return; }
    static MenuGateSink sink;
    source->AddEventSink(&sink);
    g_menuGateRegistered=true;
    spdlog::debug("MENU_GATE sink=registered");
}

void ResetMenuGate(const char* why)
{
    g_menuGate.Reset();
    spdlog::debug("MENU_GATE cleared reason={}",why);
}
