// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#include "RPAPCH.h"
#include "RPAConfig.h"
#include "RPAActions.h"
#include "RPAMenu.h"
#include "SKSEMenuFramework.h"

void PrepareTrace();

    using MenuBlockedFn=bool(*)();
    MenuBlockedFn gMenuBlocked{};
    std::atomic<std::uint64_t> gLastMenuDraw{0};
    int gBindingAction{-1}, gBindingStartFrame{-1}, gLastMenuFrame{-1};
    std::string gMenuNotice;

    struct BindableKey {
        ImGuiMCP::ImGuiKey key;
        unsigned code;
        const char* label;
    };
    constexpr BindableKey kBindableKeys[]{
        {ImGuiMCP::ImGuiKey_Tab, 15, "Tab"},
        {ImGuiMCP::ImGuiKey_LeftArrow, 203, "Left"},
        {ImGuiMCP::ImGuiKey_RightArrow, 205, "Right"},
        {ImGuiMCP::ImGuiKey_UpArrow, 200, "Up"},
        {ImGuiMCP::ImGuiKey_DownArrow, 208, "Down"},
        {ImGuiMCP::ImGuiKey_PageUp, 201, "Page Up"},
        {ImGuiMCP::ImGuiKey_PageDown, 209, "Page Down"},
        {ImGuiMCP::ImGuiKey_Home, 199, "Home"},
        {ImGuiMCP::ImGuiKey_End, 207, "End"},
        {ImGuiMCP::ImGuiKey_Insert, 210, "Insert"},
        {ImGuiMCP::ImGuiKey_Delete, 211, "Delete"},
        {ImGuiMCP::ImGuiKey_Backspace, 14, "Backspace"},
        {ImGuiMCP::ImGuiKey_Space, 57, "Space"},
        {ImGuiMCP::ImGuiKey_Enter, 28, "Enter"},
        {ImGuiMCP::ImGuiKey_LeftCtrl, 29, "Left Ctrl"},
        {ImGuiMCP::ImGuiKey_LeftShift, 42, "Left Shift"},
        {ImGuiMCP::ImGuiKey_LeftAlt, 56, "Left Alt"},
        {ImGuiMCP::ImGuiKey_RightCtrl, 157, "Right Ctrl"},
        {ImGuiMCP::ImGuiKey_RightShift, 54, "Right Shift"},
        {ImGuiMCP::ImGuiKey_RightAlt, 184, "Right Alt"},
        {ImGuiMCP::ImGuiKey_0, 11, "0"}, {ImGuiMCP::ImGuiKey_1, 2, "1"},
        {ImGuiMCP::ImGuiKey_2, 3, "2"}, {ImGuiMCP::ImGuiKey_3, 4, "3"},
        {ImGuiMCP::ImGuiKey_4, 5, "4"}, {ImGuiMCP::ImGuiKey_5, 6, "5"},
        {ImGuiMCP::ImGuiKey_6, 7, "6"}, {ImGuiMCP::ImGuiKey_7, 8, "7"},
        {ImGuiMCP::ImGuiKey_8, 9, "8"}, {ImGuiMCP::ImGuiKey_9, 10, "9"},
        {ImGuiMCP::ImGuiKey_A, 30, "A"}, {ImGuiMCP::ImGuiKey_B, 48, "B"},
        {ImGuiMCP::ImGuiKey_C, 46, "C"}, {ImGuiMCP::ImGuiKey_D, 32, "D"},
        {ImGuiMCP::ImGuiKey_E, 18, "E"}, {ImGuiMCP::ImGuiKey_F, 33, "F"},
        {ImGuiMCP::ImGuiKey_G, 34, "G"}, {ImGuiMCP::ImGuiKey_H, 35, "H"},
        {ImGuiMCP::ImGuiKey_I, 23, "I"}, {ImGuiMCP::ImGuiKey_J, 36, "J"},
        {ImGuiMCP::ImGuiKey_K, 37, "K"}, {ImGuiMCP::ImGuiKey_L, 38, "L"},
        {ImGuiMCP::ImGuiKey_M, 50, "M"}, {ImGuiMCP::ImGuiKey_N, 49, "N"},
        {ImGuiMCP::ImGuiKey_O, 24, "O"}, {ImGuiMCP::ImGuiKey_P, 25, "P"},
        {ImGuiMCP::ImGuiKey_Q, 16, "Q"}, {ImGuiMCP::ImGuiKey_R, 19, "R"},
        {ImGuiMCP::ImGuiKey_S, 31, "S"}, {ImGuiMCP::ImGuiKey_T, 20, "T"},
        {ImGuiMCP::ImGuiKey_U, 22, "U"}, {ImGuiMCP::ImGuiKey_V, 47, "V"},
        {ImGuiMCP::ImGuiKey_W, 17, "W"}, {ImGuiMCP::ImGuiKey_X, 45, "X"},
        {ImGuiMCP::ImGuiKey_Y, 21, "Y"}, {ImGuiMCP::ImGuiKey_Z, 44, "Z"},
        {ImGuiMCP::ImGuiKey_F1, 59, "F1"}, {ImGuiMCP::ImGuiKey_F2, 60, "F2"},
        {ImGuiMCP::ImGuiKey_F3, 61, "F3"}, {ImGuiMCP::ImGuiKey_F4, 62, "F4"},
        {ImGuiMCP::ImGuiKey_F5, 63, "F5"}, {ImGuiMCP::ImGuiKey_F6, 64, "F6"},
        {ImGuiMCP::ImGuiKey_F7, 65, "F7"}, {ImGuiMCP::ImGuiKey_F8, 66, "F8"},
        {ImGuiMCP::ImGuiKey_F9, 67, "F9"}, {ImGuiMCP::ImGuiKey_F10, 68, "F10"},
        {ImGuiMCP::ImGuiKey_F11, 87, "F11"}, {ImGuiMCP::ImGuiKey_F12, 88, "F12"},
        {ImGuiMCP::ImGuiKey_Apostrophe, 40, "Apostrophe"},
        {ImGuiMCP::ImGuiKey_Comma, 51, "Comma"},
        {ImGuiMCP::ImGuiKey_Minus, 12, "Minus"},
        {ImGuiMCP::ImGuiKey_Period, 52, "Period"},
        {ImGuiMCP::ImGuiKey_Slash, 53, "Slash"},
        {ImGuiMCP::ImGuiKey_Semicolon, 39, "Semicolon"},
        {ImGuiMCP::ImGuiKey_Equal, 13, "Equal"},
        {ImGuiMCP::ImGuiKey_LeftBracket, 26, "Left Bracket"},
        {ImGuiMCP::ImGuiKey_Backslash, 43, "Backslash"},
        {ImGuiMCP::ImGuiKey_RightBracket, 27, "Right Bracket"},
        {ImGuiMCP::ImGuiKey_GraveAccent, 41, "Grave"},
        {ImGuiMCP::ImGuiKey_CapsLock, 58, "Caps Lock"},
        {ImGuiMCP::ImGuiKey_ScrollLock, 70, "Scroll Lock"},
        {ImGuiMCP::ImGuiKey_NumLock, 69, "Num Lock"},
        {ImGuiMCP::ImGuiKey_PrintScreen, 183, "Print Screen"},
        {ImGuiMCP::ImGuiKey_Pause, 197, "Pause"},
        {ImGuiMCP::ImGuiKey_Keypad0, 82, "Numpad 0"},
        {ImGuiMCP::ImGuiKey_Keypad1, 79, "Numpad 1"},
        {ImGuiMCP::ImGuiKey_Keypad2, 80, "Numpad 2"},
        {ImGuiMCP::ImGuiKey_Keypad3, 81, "Numpad 3"},
        {ImGuiMCP::ImGuiKey_Keypad4, 75, "Numpad 4"},
        {ImGuiMCP::ImGuiKey_Keypad5, 76, "Numpad 5"},
        {ImGuiMCP::ImGuiKey_Keypad6, 77, "Numpad 6"},
        {ImGuiMCP::ImGuiKey_Keypad7, 71, "Numpad 7"},
        {ImGuiMCP::ImGuiKey_Keypad8, 72, "Numpad 8"},
        {ImGuiMCP::ImGuiKey_Keypad9, 73, "Numpad 9"},
        {ImGuiMCP::ImGuiKey_KeypadDecimal, 83, "Numpad ."},
        {ImGuiMCP::ImGuiKey_KeypadDivide, 181, "Numpad /"},
        {ImGuiMCP::ImGuiKey_KeypadMultiply, 55, "Numpad *"},
        {ImGuiMCP::ImGuiKey_KeypadSubtract, 74, "Numpad -"},
        {ImGuiMCP::ImGuiKey_KeypadAdd, 78, "Numpad +"},
        {ImGuiMCP::ImGuiKey_KeypadEnter, 156, "Numpad Enter"},
    };

    const char* const prettyAct[ActCount]{
        "None", "Rain cover", "Sun shade", "Wipe face", "Cold hug"};

    bool MenuIsOpen()
    {
        if (gMenuBlocked && gMenuBlocked()) return true;
        const auto last=gLastMenuDraw.load();
        return last && GetTickCount64()-last<200;
    }

    std::wstring WideAscii(std::string_view text)
    {
        std::wstring out; out.reserve(text.size());
        for (const auto c:text) out.push_back(static_cast<wchar_t>(static_cast<unsigned char>(c)));
        return out;
    }
    void SaveIniText(const std::string& section,const std::string& key,const std::string& value)
    {
        if (iniPath.empty()) return;
        const auto s=WideAscii(section), k=WideAscii(key), v=WideAscii(value);
        if (!WritePrivateProfileStringW(s.c_str(),k.c_str(),v.c_str(),iniPath.c_str()))
            spdlog::warn("MENU_SAVE_FAILED section={} key={} win32={}",section,key,GetLastError());
    }
    void SaveFloat(const std::string& section,const std::string& key,float value)
    {
        SaveIniText(section,key,fmt::format("{:.4f}",value));
    }
    void SaveUInt(const std::string& section,const std::string& key,unsigned value)
    {
        SaveIniText(section,key,std::to_string(value));
    }

    std::string HotkeyName(unsigned code)
    {
        if (!code) return "Unbound";
        for (const auto& entry:kBindableKeys) {
            if (entry.code!=code) continue;
            const auto* name=ImGuiMCP::GetKeyName(entry.key);
            return name && *name ? name : entry.label;
        }
        return fmt::format("DIK {}",code);
    }
    void CancelBinding()
    {
        gBindingAction=-1; gBindingStartFrame=-1;
    }
    void SetActionKey(int action,unsigned code)
    {
        CancelBinding();
        if (action<=0 || action>=static_cast<int>(ActCount)) return;
        if (code && (!ActionVK(code) || ActionVK(code)==static_cast<unsigned>(cfg.key))) {
            gMenuNotice=fmt::format("DIK {} is unavailable or reserved (F8).",code);
            return;
        }
        if (code) {
            for (unsigned b=1;b<ActCount;++b) {
                if (static_cast<int>(b)==action || ActionVK(actionKey[b].load())!=ActionVK(code)) continue;
                actionKey[b].store(0); SaveUInt("Hotkeys",actNames[b],0);
            }
        }
        actionKey[action].store(code);
        SaveUInt("Hotkeys",actNames[action],code);
        gMenuNotice.clear();
        spdlog::debug("MENU hotkey action={} code={}",actNames[action],code);
    }
    void BeginMenuFrame()
    {
        const auto now=GetTickCount64();
        const auto previous=gLastMenuDraw.exchange(now);
        const int frame=ImGuiMCP::GetFrameCount();
        if (gBindingAction>=0 && (frame<gLastMenuFrame || frame-gLastMenuFrame>1 || (previous && now-previous>1000)))
            CancelBinding();
        gLastMenuFrame=frame;
        if (gBindingAction>=0) {
            ImGuiMCP::SetNextFrameWantCaptureKeyboard(true);
            if (frame<=gBindingStartFrame) return;
            if (ImGuiMCP::IsKeyPressed(ImGuiMCP::ImGuiKey_Escape,false)) { CancelBinding(); gMenuNotice.clear(); return; }
            for (const auto& entry:kBindableKeys) {
                if (!ImGuiMCP::IsKeyPressed(entry.key,false)) continue;
                SetActionKey(gBindingAction,entry.code);
                return;
            }
        }
    }
    bool EditFloat(const char* label,float& target,float low,float high,const std::string& section,const std::string& key)
    {
        float value=target;
        if (!ImGuiMCP::SliderFloat(label,&value,low,high,"%.3f")) return false;
        target=std::clamp(value,low,high);
        SaveFloat(section,key,target);
        return true;
    }
    void __stdcall RenderControl()
    {
        BeginMenuFrame();
        ImGuiMCP::TextUnformatted("Runtime Procedural Animation");
        ImGuiMCP::SeparatorText("General");
        bool enabled=masterEnabled.load();
        if (ImGuiMCP::Checkbox("Enable mod",&enabled)) {
            masterEnabled.store(enabled);
            SaveUInt("General","Enabled",enabled?1:0);
        }
        bool automatic=autoWeather.load();
        if (ImGuiMCP::Checkbox("Auto weather actions",&automatic)) {
            autoWeather.store(automatic);
            SaveUInt("General","AutoWeather",automatic?1:0);
        }
        const char* levels[]{"Trace","Debug","Info","Warning","Error","Critical","Off"};
        int level=static_cast<int>(logLevel.load());
        if (ImGuiMCP::Combo("Log level",&level,levels,static_cast<int>(std::size(levels))) && level>=0 && level<=6) {
            logLevel.store(static_cast<unsigned>(level));
            spdlog::set_level(static_cast<spdlog::level::level_enum>(level));
            PrepareTrace();
            SaveUInt("General","LogLevel",static_cast<unsigned>(level));
        }

        ImGuiMCP::SeparatorText("Action hotkeys");
        if (gBindingAction>=0) ImGuiMCP::TextDisabled("Press a keyboard key. Esc cancels.");
        if (!gMenuNotice.empty()) ImGuiMCP::TextUnformatted(gMenuNotice.c_str());
        for (unsigned a=1;a<ActCount;++a) {
            ImGuiMCP::TextUnformatted(prettyAct[a]);
            ImGuiMCP::SameLine(180.0f);
            const std::string shown=(gBindingAction==static_cast<int>(a))?"Press a key...":HotkeyName(actionKey[a].load());
            const auto buttonLabel=fmt::format("{}##tms_hotkey_{}",shown,a);
            if (ImGuiMCP::Button(buttonLabel.c_str(),ImGuiMCP::ImVec2(130.0f,0.0f))) {
                gBindingAction=static_cast<int>(a);
                gBindingStartFrame=ImGuiMCP::GetFrameCount();
                gMenuNotice.clear();
                ImGuiMCP::SetNextFrameWantCaptureKeyboard(true);
            }
            ImGuiMCP::SameLine();
            if (ImGuiMCP::SmallButton(fmt::format("Clear##tms_clear_{}",a).c_str())) SetActionKey(static_cast<int>(a),0);
            ImGuiMCP::SameLine();
            if (ImGuiMCP::SmallButton(fmt::format("Play##tms_play_{}",a).c_str()))
                actionRequest.store(static_cast<int>(a));
        }
    }

    void __stdcall RenderTuning()
    {
        BeginMenuFrame();
        ImGuiMCP::TextUnformatted("Runtime Procedural Animation - arm tuning");
        std::scoped_lock lock(editLock);
        auto arm=[&](const char* title,float& forward,float& left,float& height,
                      const char* section,const char* fkey,const char* lkey,const char* hkey,
                      float defF,float defL,float defH,float lowF,float highF,float lowL,float highL,float lowH,float highH) {
            if (!ImGuiMCP::CollapsingHeader(title)) return;
            EditFloat(fmt::format("Forward##tms_{}",fkey).c_str(),forward,lowF,highF,section,fkey);
            EditFloat(fmt::format("Left##tms_{}",lkey).c_str(),left,lowL,highL,section,lkey);
            EditFloat(fmt::format("Height##tms_{}",hkey).c_str(),height,lowH,highH,section,hkey);
            if (ImGuiMCP::SmallButton(fmt::format("Reset {} defaults##tms_reset_{}",title,fkey).c_str())) {
                forward=defF; left=defL; height=defH;
                SaveFloat(section,fkey,forward); SaveFloat(section,lkey,left); SaveFloat(section,hkey,height);
            }
        };
        arm("Rain standing",edit.forward,edit.left,edit.height,
            "Hand","Forward","Left","Height",7.567f,2.429f,18.288f,0.f,15.f,-5.f,12.f,12.f,26.f);
        arm("Rain running / SunShade",edit.moveForward,edit.moveLeft,edit.moveHeight,
            "Hand","MoveForward","MoveLeft","MoveHeight",13.049f,4.503f,8.548f,0.f,15.f,-5.f,12.f,4.f,20.f);
        arm("Wipe face",edit.act[static_cast<unsigned>(Act::Wipe)].ly,edit.act[static_cast<unsigned>(Act::Wipe)].lx,
            edit.act[static_cast<unsigned>(Act::Wipe)].lz,
            "Actions","Wipe.LeftY","Wipe.LeftX","Wipe.LeftZ",11.193f,4.504f,5.8f,-15.f,30.f,-30.f,30.f,-45.f,30.f);
    }

    void RegisterMenu()
    {
        static bool registered=false;
        if (registered) return;
        const auto module=GetModuleHandleW(L"SKSEMenuFramework.dll");
        if (!module) {
            spdlog::info("MENU framework unavailable; INI mode");
            return;
        }
        gMenuBlocked=reinterpret_cast<MenuBlockedFn>(GetProcAddress(module,"IsAnyBlockingWindowOpened"));
        SKSEMenuFramework::SetSection("Runtime Procedural Animation");
        SKSEMenuFramework::AddSectionItem("Control",RenderControl);
        SKSEMenuFramework::AddSectionItem("Tuning",RenderTuning);
        registered=true;
        spdlog::info("MENU registered");
    }
