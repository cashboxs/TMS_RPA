// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

#pragma once
namespace ik {
using V=RE::NiPoint3;
using R=RE::NiMatrix3;
using Q=RE::NiQuaternion;
inline bool Unit(V& v)
{
    return v.Unitize()>1.e-5f && std::abs(v.SqrLength()-1.f)<0.001f;
}
inline R Matrix(Q q)
{
    float inv=1.f/std::sqrt(std::max(1.e-18f,q.Dot(q)));
    q.w*=inv; q.x*=inv; q.y*=inv; q.z*=inv;
    R r;
    q.ToRotation(r);
    return r;
}
inline R Blend(const R& base,const R& goal,float w,Q* history=nullptr)
{
    Q a{1,0,0,0},b(base.Transpose()*goal);
    if (b.w<0) b.Neg();
    if (history && b.w<.35f && history->Dot(b)<0) b.Neg();
    if (history) *history=b;
    if (w<=0) return base;
    if (w>=1) return Matrix(Q(goal));
    float d=std::clamp(a.Dot(b),-.999f,1.f),x=1-w,y=w;
    if (d<0.9995f) {
        float h=std::acos(d),k=1.f/std::sin(h);
        x=std::sin(x*h)*k; y=std::sin(y*h)*k;
    }
    return base*Matrix({a.w*x+b.w*y,a.x*x+b.x*y,a.y*x+b.y*y,a.z*x+b.z*y});
}
inline R Swing(V a,V b,V guide)
{
    Unit(a);Unit(b);
    const auto c=a.Cross(b);
    const float d=1+a.Dot(b);
    if (d>1.e-5f) return Matrix({d,c.x,c.y,c.z});
    auto axis=a.Cross(guide);
    if (!Unit(axis)) { axis=a.Cross(std::abs(a.x)<0.8f?V{1,0,0}:V{0,1,0}); Unit(axis); }
    return Matrix({0,axis.x,axis.y,axis.z});
}
inline bool Frame(V x,V z,R& r)
{
    if (!Unit(z)) return false;
    auto y=z.Cross(x);
    if (!Unit(y)) return false;
    x=y.Cross(z);
    for (unsigned i=0;i<3;++i) {
        r.entry[i][0]=x[i]; r.entry[i][1]=y[i]; r.entry[i][2]=z[i];
    }
    return true;
}
struct Solution {
    V elbow{}, end{}, bend{};
    float flexDegrees{}, error{};
    bool clamped{};
};
inline bool Solve(V shoulder,V goal,float a,float b,V pole,V previous,Solution& out)
{
    if (!(a>0.01f && b>0.01f && std::isfinite(a+b))) return false;
    V u=goal-shoulder;
    float requested=u.Length();
    if (!Unit(u)) return false;
    float lo=std::sqrt(a*a+b*b-1.812616f*a*b);
    float hi=std::sqrt(a*a+b*b+1.956295f*a*b);
    float d=std::clamp(requested,lo,hi);
    V side=pole-u*pole.Dot(u),old=previous-u*previous.Dot(u);
    const bool history=Unit(old);
    if (!Unit(side)) {
        if (!history) return false;
        side=old;
    }
    if (history) {
        if (side.Dot(old)<0) side=-side;
        side=side+old*0.25f;
        if (!Unit(side)) return false;
    }
    float along=(a*a-b*b+d*d)/(2*d);
    float height=std::sqrt(std::max(0.f,a*a-along*along));
    out.elbow=shoulder+u*along+side*height;
    out.end=shoulder+u*d; out.bend=side;
    out.flexDegrees=57.29578f*std::acos(std::clamp((d*d-a*a-b*b)/(2*a*b),-1.f,1.f));
    out.clamped=requested!=d;
    out.error=std::abs(requested-d);
    return std::isfinite(height+out.error+out.flexDegrees) && height>0;
}

struct Fade {
    float phase{};
    float Weight() const { return phase*phase*(3.f-2.f*phase); }
    void Step(bool up,float seconds,float raise,float lower)
    {
        phase=std::clamp(phase+std::max(0.f,seconds)*(up?1.f/raise:-1.f/lower),0.f,1.f);
    }
    const char* Name(bool up) const {
        return up?(phase>=1?"HOLDING":"RAISING"):(phase<=0?"INACTIVE":"LOWERING");
    }
};
}
