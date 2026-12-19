// SPDX-License-Identifier: GPL-3.0-only
// Copyright (c) 2026 cashboxs (original project material only)
// TMS_RPA | See ADDITIONAL_TERMS.md and THIRD_PARTY_NOTICES.md.

struct BodyFrame {
    Vec left{},front{},up{},head{};
    float scale{};
    Vec chest{},neck{};
    bool Read(const ArmTree& tree)
    {
        unsigned slot=1;
        auto get=[&](const char* name){return FindBone(tree.root.get(),name,slot++);};
        auto* chest=get("NPC Spine2 [Spn2]");
        auto* neck=get("NPC Neck [Neck]");
        auto* skull=get("NPC Head [Head]");
        auto* right=get("NPC R UpperArm [RUar]");
        if (!chest || !neck || !skull || !right) return false;
        this->chest=chest->world.translate;
        this->neck=neck->world.translate;
        head=skull->world.translate;
        up=neck->world.translate-chest->world.translate;
        if (!ik::Unit(up)) return false;
        left=tree.bone[1]->world.translate-right->world.translate;
        front=left.Cross(up);
        if (!ik::Unit(front)) return false;
        left=up.Cross(front);
        return (head-tree.bone[1]->world.translate).Length()<55*scale;
    }
};

struct HandShape {
    float height{},forward{},left{},inward{};
};
struct Target {
    Vec center{},normal{},hand{},pole{};
    Rot wrist{};
    float height{},forward{},left{},inward{};
    bool BuildVec(const BodyFrame& f,float palmLength,const Vec& offset,Vec fingers,Vec dorsum,bool right=false)
    {
        height=offset.z; forward=offset.y; left=offset.x; inward=0;
        if (!ik::Unit(fingers)) return false;
        Vec n=dorsum-fingers*dorsum.Dot(fingers);
        if (!ik::Unit(n)) return false;
        normal=n;
        if (!ik::Frame(normal.Cross(fingers),fingers,wrist)) return false;
        center=f.head+(f.left*offset.x+f.front*offset.y+f.up*offset.z)*f.scale;
        hand=center-fingers*palmLength;
        pole=(right?-1.f:1.f)*f.left+f.front*.55f-f.up*.20f;
        return Rotation(wrist);
    }
    bool Build(const BodyFrame& f,float palmLength,const HandShape& shape,bool right=false)
    {
        height=shape.height; forward=shape.forward; left=shape.left; inward=shape.inward;
        const float angle=shape.inward*.01745329252f;
        const auto fingers=right
            ?f.front*std::cos(angle)+f.left*std::sin(angle)
            :f.front*std::cos(angle)-f.left*std::sin(angle);
        return BuildVec(f,palmLength,Vec{shape.left,shape.forward,shape.height},fingers,f.up,right);
    }
    bool Build(const BodyFrame& f,float palmLength)
    {
        return Build(f,palmLength,HandShape{cfg.height,cfg.forward,cfg.left,cfg.inward});
    }
};

inline bool BuildActionGoal(Act id,float time,const BodyFrame& body,float leftPalm,float rightPalm,
    Target& leftGoal,Target& rightGoal,bool& useLeft,bool& useRight)
{
    useLeft=useRight=false;
    if (id==Act::None || id==Act::Rain) return false;
    const auto index=static_cast<unsigned>(id);
    if (index>=ActCount) return false;
    if (id==Act::Hug) {
        struct HugSide { Vec palm{}, fingers{}, dorsum{}, pole{}; };
        const HugSide left{
            {-5.8908f, 15.5337f, -24.4056f},
            {-0.9376f, -0.0037f, 0.3477f},
            {0.2863f, 0.5591f, 0.7781f},
            {0.0020f, 0.6691f, -0.7432f}};
        const HugSide right{
            {3.5150f, 19.3292f, -27.3336f},
            {0.9906f, -0.0740f, 0.1147f},
            {0.0726f, 0.9972f, 0.0164f},
            {0.0070f, 0.6114f, -0.7913f}};
        const auto world=[&](const Vec& v){return body.left*v.x+body.front*v.y+body.up*v.z;};
        auto buildHug=[&](Target& goal,const HugSide& side,float palmLength,bool rightSide)->bool {
            Vec fingers=world(side.fingers), dorsum=world(side.dorsum);
            if (!ik::Unit(fingers) || !ik::Unit(dorsum)) return false;
            if (!goal.BuildVec(body,palmLength,side.palm,fingers,dorsum,rightSide)) return false;
            Vec pole=world(side.pole);
            if (!ik::Unit(pole)) return false;
            goal.pole=pole;
            return true;
        };
        useLeft=true;
        useRight=true;
        return buildHug(leftGoal,left,leftPalm,false) &&
            buildHug(rightGoal,right,rightPalm,true);
    }
    const auto& t=cfg.act[index];
    Vec lo{t.lx,t.ly,t.lz}, lf{t.lfx,t.lfy,t.lfz}, ld{t.ldx,t.ldy,t.ldz};
    const float u=std::clamp(time/std::max(0.2f,t.duration),0.f,1.f);
    auto smooth=[](float x){x=std::clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);};
    switch (id) {
    case Act::Wipe: {
        const float a=std::max(0.5f,t.amp);
        const Vec start{lo.x+a*1.25f,lo.y+1.5f,lo.z-1.0f};
        const Vec left{lo.x+a,lo.y,lo.z};
        const Vec right{lo.x-a,lo.y,lo.z};
        const Vec center{lo.x,lo.y,lo.z};
        if (u<=0.18f) lo=start+(left-start)*smooth(u/0.18f);
        else if (u<=0.42f) lo=left+(right-left)*smooth((u-0.18f)/0.24f);
        else if (u<=0.66f) lo=right+(left-right)*smooth((u-0.42f)/0.24f);
        else if (u<=0.86f) lo=left+(center-left)*smooth((u-0.66f)/0.20f);
        else lo=center;
        break;
    }
    default: break;
    }
    useLeft=true;
    useRight=false;
    const auto world=[&](const Vec& v){return body.left*v.x+body.front*v.y+body.up*v.z;};
    if (!leftGoal.BuildVec(body,leftPalm,lo,world(lf),world(ld),false)) return false;
    return true;
}

inline bool BuildSnowGoal(const BodyFrame& body,float leftPalm,float rightPalm,float mix,
    Target& goal,Target& rightGoal)
{
    const HandShape visor{cfg.moveHeight,cfg.moveForward,cfg.moveLeft,cfg.inward};
    if (mix<=0.f) return goal.Build(body,leftPalm,visor);
    bool leftUsed{},rightUsed{};
    if (!BuildActionGoal(Act::Hug,0.f,body,leftPalm,rightPalm,goal,rightGoal,leftUsed,rightUsed))
        return false;
    if (mix>=1.f) return true;
    Target cover;
    if (!cover.Build(body,leftPalm,visor)) return false;
    const float arc=12.f*mix*(1.f-mix);
    goal.height=cover.height+(goal.height-cover.height)*mix;
    goal.forward=cover.forward+(goal.forward-cover.forward)*mix+arc;
    goal.left=cover.left+(goal.left-cover.left)*mix;
    goal.center=cover.center+(goal.center-cover.center)*mix+body.front*(body.scale*arc);
    goal.wrist=ik::Blend(cover.wrist,goal.wrist,mix);
    goal.normal=goal.wrist*Vec{0,1,0};
    goal.hand=goal.center-(goal.wrist*Vec{0,0,1})*leftPalm;
    goal.pole=cover.pole+(goal.pole-cover.pole)*mix;
    return ik::Unit(goal.pole) && Rotation(goal.wrist);
}

Transform Relative(const Transform& parent,const Transform& child)
{
    Transform t;
    const auto inv=parent.rotate.Transpose();
    t.rotate=inv*child.rotate;
    t.scale=child.scale/parent.scale;
    t.translate=(inv*(child.translate-parent.translate))/parent.scale;
    return t;
}
struct ChainPose {
    Transform base[3]{},parent[3]{},world[3]{},helper[2]{};
    float a{},b{};
    bool Rebuild(const ArmTree& tree,bool right=false)
    {
        for (unsigned i=0;i<3;++i) {
            auto* bone=right?tree.rightBone[i+1]:tree.bone[i+1];
            if (!bone) return false;
            if (!bone->parent || !(bone->world.scale>0.001f) || !Rotation(base[i].rotate)) return false;
            parent[i]=bone->parent->world;
            if (i) {
                helper[i-1]=Relative((right?tree.rightBone[i]:tree.bone[i])->world,parent[i]);
                parent[i]=world[i-1]*helper[i-1];
            }
            world[i]=parent[i]*base[i];
            if (!Rotation(world[i].rotate)) return false;
        }
        a=(world[1].translate-world[0].translate).Length();
        b=(world[2].translate-world[1].translate).Length();
        return a>0.1f && b>0.1f && a+b<400;
    }
    bool Rotations(const ik::Solution& sol,const Target& goal,Rot (&local)[3],float wristLimit=1.40f,
        float twistLimit=3.14159265f,float* twistRaw=nullptr,float* twistApplied=nullptr) const
    {
        const auto from=world[1].translate-world[0].translate;
        const auto to=sol.elbow-world[0].translate;
        const auto swing=ik::Swing(sol.bend,to,goal.normal)*ik::Swing(from,sol.bend,goal.normal);
        const auto upper=swing*world[0].rotate;
        auto line=sol.end-sol.elbow;
        auto lower=ik::Swing(swing*(world[2].translate-world[1].translate),line,sol.bend)*swing*world[1].rotate;
        if (!ik::Unit(line)) return false;
        const Rot neutral=lower*helper[1].rotate*base[2].rotate;
        const ik::Q delta(goal.wrist*neutral.Transpose());
        const float proj=Vec{delta.x,delta.y,delta.z}.Dot(line);
        float measuredTwist{}, appliedTwist{};
        if (proj*proj+delta.w*delta.w>0.001f) {
            float angle=2.f*std::atan2(proj,delta.w);
            if (angle>3.14159265f) angle-=6.28318530718f;
            else if (angle<-3.14159265f) angle+=6.28318530718f;
            measuredTwist=angle;
            appliedTwist=std::clamp(angle,-twistLimit,twistLimit);
            const float half=appliedTwist*0.5f;
            lower=ik::Matrix({std::cos(half),line.x*std::sin(half),line.y*std::sin(half),line.z*std::sin(half)})*lower;
        }
        if (twistRaw) *twistRaw=measuredTwist;
        if (twistApplied) *twistApplied=appliedTwist;
        const auto rest=lower*helper[1].rotate*base[2].rotate;
        const auto q=ik::Q(rest.Transpose()*goal.wrist);
        const float deviation=2.f*std::acos(std::clamp(std::abs(q.w),0.f,1.f));
        const auto wrist=ik::Blend(rest,goal.wrist,deviation>wristLimit ? wristLimit/deviation : 1.f);
        local[0]=parent[0].rotate.Transpose()*upper;
        local[1]=(upper*helper[0].rotate).Transpose()*lower;
        local[2]=(lower*helper[1].rotate).Transpose()*wrist;
        return Rotation(local[0]) && Rotation(local[1]) && Rotation(local[2]);
    }
    bool UpperPath(const ik::Solution& sol,const Target& goal,float weight,Rot& local) const
    {
        const auto from=world[1].translate-world[0].translate;
        const auto to=sol.elbow-world[0].translate;
        const Rot first=ik::Swing(from,sol.bend,goal.normal);
        const Rot second=ik::Swing(sol.bend,to,goal.normal);
        const Rot identity{};
        Rot worldRot;
        if (weight<=0.5f)
            worldRot=ik::Blend(identity,first,std::clamp(weight*2.f,0.f,1.f))*world[0].rotate;
        else
            worldRot=ik::Blend(identity,second,std::clamp(weight*2.f-1.f,0.f,1.f))*
                (first*world[0].rotate);
        local=parent[0].rotate.Transpose()*worldRot;
        return Rotation(local) && Rotation(worldRot);
    }
};
