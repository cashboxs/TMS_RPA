// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

namespace finger {
    inline constexpr unsigned Count=15;
    inline constexpr const char* Names[Count]{
        "NPC L Finger00 [LF00]","NPC L Finger01 [LF01]","NPC L Finger02 [LF02]",
        "NPC L Finger10 [LF10]","NPC L Finger11 [LF11]","NPC L Finger12 [LF12]",
        "NPC L Finger20 [LF20]","NPC L Finger21 [LF21]","NPC L Finger22 [LF22]",
        "NPC L Finger30 [LF30]","NPC L Finger31 [LF31]","NPC L Finger32 [LF32]",
        "NPC L Finger40 [LF40]","NPC L Finger41 [LF41]","NPC L Finger42 [LF42]"};
    inline constexpr const char* RightNames[Count]{
        "NPC R Finger00 [RF00]","NPC R Finger01 [RF01]","NPC R Finger02 [RF02]",
        "NPC R Finger10 [RF10]","NPC R Finger11 [RF11]","NPC R Finger12 [RF12]",
        "NPC R Finger20 [RF20]","NPC R Finger21 [RF21]","NPC R Finger22 [RF22]",
        "NPC R Finger30 [RF30]","NPC R Finger31 [RF31]","NPC R Finger32 [RF32]",
        "NPC R Finger40 [RF40]","NPC R Finger41 [RF41]","NPC R Finger42 [RF42]"};
    inline constexpr ik::Q Open[Count]{
        {0.771783f,0.043821f,-0.367372f,0.517173f},{1,0,0,0},{1,0,0,0},
        {0.974106f,0.219211f,-0.018486f,-0.052166f},{1,0,0,0},{1,0,0,0},
        {0.966316f,0.242477f,0.004069f,-0.086152f},{1,0,0,0},{1,0,0,0},
        {0.937789f,0.245204f,0.054522f,-0.239694f},{1,0,0,0},{1,0,0,0},
        {0.933246f,0.209120f,0.085334f,-0.279353f},{1,0,0,0},{1,0,0,0}};
    inline constexpr ik::Q RightOpen[Count]{
        {0.771783f,0.043817f,0.367367f,-0.517177f},{1,0,0,0},{1,0,0,0},
        {0.974106f,0.219211f,0.018487f,0.052166f},{1,0,0,0},{1,0,0,0},
        {0.966316f,0.242477f,-0.004068f,0.086152f},{1,0,0,0},{1,0,0,0},
        {0.937793f,0.245191f,-0.054521f,0.239694f},{1,0,0,0},{1,0,0,0},
        {0.933249f,0.209108f,-0.085333f,0.279353f},{1,0,0,0},{1,0,0,0}};
    inline const std::array<Rot,Count>& OpenRot()
    {
        static const auto value=[] {
            std::array<Rot,Count> out{};
            for (unsigned i=0;i<Count;++i) out[i]=ik::Matrix(Open[i]);
            return out;
        }();
        return value;
    }
    inline const std::array<Rot,Count>& RightOpenRot()
    {
        static const auto value=[] {
            std::array<Rot,Count> out{};
            for (unsigned i=0;i<Count;++i) out[i]=ik::Matrix(RightOpen[i]);
            return out;
        }();
        return value;
    }
    inline Rot Curl(const Rot& base,float degrees)
    {
        if (degrees<=0.f) return base;
        const float half=degrees*0.01745329252f*0.5f;
        return base*ik::Matrix(ik::Q{std::cos(half),std::sin(half),0.f,0.f});
    }
}
