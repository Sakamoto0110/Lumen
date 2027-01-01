#pragma once

#include "CrewResponder.hpp"
#include "pixie/runtime/ModelInstance3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>

namespace titan::crew {

// Additive layer in the imported skeleton's rest axes. Neither movement nor
// the drill needs a second character mesh, a baked cutscene or a network call.
class WaterPose {
    using Model=pixie::ModelInstance3D;
    using Rotation=glm::dquat;
    static constexpr double pi=std::numbers::pi;
    static Rotation X(double a) { return glm::angleAxis(a,pxVec3(1,0,0)); }
    static Rotation Y(double a) { return glm::angleAxis(a,pxVec3(0,1,0)); }
    static Rotation Z(double a) { return glm::angleAxis(a,pxVec3(0,0,1)); }

    struct Bone {
        std::size_t index=0;
        Rotation parent{1,0,0,0};
        pixie::Transform3D rest;
        void Bind(const Model& actor,const std::string& name) {
            const auto id=actor.FindNode(name);
            if (!id || !actor.Asset().nodes[*id].rest) throw std::runtime_error("Missing water pose joint "+name);
            index=*id;
            const auto& nodes=actor.Asset().nodes;
            rest=*nodes[index].rest;
            parent={1,0,0,0};
            for (auto p=nodes[index].parent;p;p=nodes[*p].parent) {
                if (nodes[*p].rest) parent=nodes[*p].rest->rotation*parent;
            }
            parent=glm::normalize(parent);
        }
        void Rotate(Model& actor,Rotation rotation,double weight,bool gaze=false) const {
            auto& initial=actor.Edit(index).local;
            const auto base=gaze?initial.rotation:rest.rotation;
            const auto goal=glm::normalize(glm::conjugate(parent)*rotation*parent*base);
            initial.rotation=glm::normalize(glm::slerp(initial.rotation,goal,weight));
        }
        void Shift(Model& actor,pxVec3 translation,double weight) const {
            auto& p=actor.Edit(index).local.position;
            p=glm::mix(p,rest.position+glm::conjugate(parent)*translation,weight);
        }
    };
    struct Side { Bone shoulder,upper,elbow,palm,thigh,knee,foot,toes; };
    Bone pelvis_,spine_,chest_,neck_,head_;
    std::array<Side,2> limb_;
    double phase_=0,drive_=0,lateral_=0;
public:
    void Bind(const Model& actor) {
        pelvis_.Bind(actor,"pelvis"); spine_.Bind(actor,"spine"); chest_.Bind(actor,"chest");
        neck_.Bind(actor,"neck"); head_.Bind(actor,"head");
        for (int i=0;i<2;++i) {
            const std::string side=i?".R":".L";
            auto& l=limb_[i];
            l.shoulder.Bind(actor,"clavicle"+side);
            l.upper.Bind(actor,"upper"+side); l.elbow.Bind(actor,"fore"+side); l.palm.Bind(actor,"hand"+side);
            l.thigh.Bind(actor,"thigh"+side); l.knee.Bind(actor,"calf"+side);
            l.foot.Bind(actor,"foot"+side); l.toes.Bind(actor,"toes"+side);
        }
    }

    void Swim(Model& actor,double weight,pxVec2 motion,bool submerged,double seconds) {
        if (weight<=.0001) { drive_=lateral_=0.; return; }
        const double forward=glm::smoothstep(.13,1.97,std::max(0.,motion.y)+.362*std::abs(motion.x));
        const double mix=1.-std::exp(-seconds*5.73);
        const double glide=submerged?.54+.46*forward:forward;
        drive_=std::lerp(drive_,glide,mix);
        lateral_=std::lerp(lateral_,std::clamp(motion.x/2.,-1.,1.),mix);
        const double speed=std::clamp(glm::length(motion)*.48,0.,1.);
        phase_=std::fmod(phase_+seconds*(3.27+speed*2.43),2*pi);
        const double angle=phase_;
        const double reach=.5+.5*std::cos(angle);
        const double push=std::pow(.5+.5*std::sin(angle),1.63);
        const double pull=std::pow(.5-.5*std::sin(angle),1.7);
        const double lean=.19+.934*drive_+.058*std::cos(angle)+(submerged?.23:0.);
        const double sway=.063*std::sin(angle)+.142*lateral_;
        // Rotate about the hips and preserve eye clearance in the glide.
        // The player capsule stays vertical and can still clear a doorway.
        pelvis_.Shift(actor,{0.,.016+.203*drive_+.019*std::sin(angle),-.251*drive_},weight);
        pelvis_.Rotate(actor,Y(-.33*lateral_)*X(lean)*Z(sway),weight);
        spine_.Rotate(actor,X(-.113*lean)*Z(-.65*sway),weight);
        chest_.Rotate(actor,X(-.18*lean)*Y(.089*std::cos(angle)),weight);
        neck_.Rotate(actor,X(-.259*lean),weight,true);
        head_.Rotate(actor,X(-.37*lean-.065*std::sin(angle))*Z(-.47*sway),weight,true);
        for(int i=0;i<2;++i) {
            const auto& l=limb_[i];
            const double sign=i?-1.:1.;
            const double scull=std::sin(angle+sign*.51);
            const double kick=std::sin(angle+sign*pi*.5);
            // Broad symmetrical breaststroke with a bent-elbow recovery.
            // At rest the hands scull and the knees alternate under the body.
            const double open=std::lerp(.898+.347*scull,.139+1.19*push,drive_);
            const double elevation=std::lerp(.612+.168*std::cos(angle+sign*.75),.984+.616*reach,drive_);
            const double flex=std::lerp(.881+.26*scull,.114+1.064*pull+.279*push,drive_);
            l.shoulder.Rotate(actor,Y(-sign*.127*reach)*Z(sign*(.071+.12*drive_)),weight);
            l.upper.Rotate(actor,X(-lean*.707)*Y(sign*open)*X(-elevation)*Z(sign*.217),weight);
            l.elbow.Rotate(actor,Y(-sign*(.344+.715*pull))*X(-flex),weight);
            l.palm.Rotate(actor,X(.19*std::sin(angle+.61))*Z(-sign*(.16+.228*push)),weight);
            const double flutter=submerged?.184*kick:0.;
            const double fold=std::lerp(.418+.24*kick,.104+.555*pull+flutter,drive_);
            const double split=std::lerp(.182+.091*scull,.091+.417*pull,drive_);
            l.thigh.Rotate(actor,Z(sign*split)*X(-fold)*Y(sign*.147*pull),weight);
            l.knee.Rotate(actor,X(.279+1.26*fold+.86*flutter),weight);
            l.foot.Rotate(actor,X(-.37-.279*reach)*Y(-sign*.15*pull),weight);
            l.toes.Rotate(actor,X(-.081),weight);
        }
        actor.Rebuild();
    }

    void Impact(Model& actor,const Responder& body,double seconds) {
        if (!body.Active()) return;
        const double t=body.Lean(), force=body.Brace();
        const double reactive=std::max({t,force,body.Swim()});
        if (reactive<.0001) return;
        const double blend=glm::smoothstep(.0,.172,reactive);
        const double reachPhase=body.Time()*4.13;
        const double effort=t*t*(1.-body.Swim())*glm::smoothstep(.035,.43,body.Depth());
        const double reach=std::sin(reachPhase)*effort;
        const double tilt=1.517*t-.083*effort*(1.+std::sin(reachPhase-.76));
        const double roll=body.Roll()+.533*reach;
        const double tuck=std::sin(t*pi);
        const double brace=force*(1.-t);
        const double phase=body.State()==Responder::Motion::Rising?1.:0.;
        const double kneeUp=.35*tuck+.23*brace+.58*phase*tuck;
        // The external placement carries the centre of mass. Rotate around
        // the anatomical pelvis, not the origin between the shoes.
        pelvis_.Shift(actor,{0.,-.052*brace,.016*brace},blend);
        pelvis_.Rotate(actor,X(-tilt-.126*brace)*Y(.31*roll)*Z(.037*tuck),blend);
        spine_.Rotate(actor,X(.093*t+.093*tuck+.353*phase*tuck+.117*effort),blend);
        chest_.Rotate(actor,X(.184*brace+.093*tuck+.074*effort)*Y(.23*roll),blend);
        neck_.Rotate(actor,X(.067*t+.123*tuck),blend);
        head_.Rotate(actor,X(.087*t+.118*brace+.101*effort)*Y(.086*tuck-.37*roll),blend);
        for(int i=0;i<2;++i) {
            const auto& l=limb_[i];
            const double sign=i?-1.:1.;
            l.shoulder.Rotate(actor,Z(sign*.063*brace),blend);
            const double recover=phase*tuck;
            const double flinch=std::max(0.,sign*roll);
            const double seek=.5*(effort+sign*reach);
            const double plant=.5*effort*(1.+sign*std::cos(reachPhase));
            l.upper.Rotate(actor,Z(sign*(.23*brace+.65*t+.396*tuck-.19*flinch+.6*plant))*
                X(-.72*brace-.326*tuck-.241*t-.264*flinch+.63*sign*recover-1.01*seek),blend);
            l.elbow.Rotate(actor,X(-.37*t-.621*brace-.345*tuck-.363*flinch-.42*recover-.677*plant),blend);
            l.palm.Rotate(actor,X(-.134*brace+.168*t),blend);
            const double kick=.26*effort*(1.-sign*std::sin(reachPhase*1.34));
            l.thigh.Rotate(actor,Z(sign*(.163*t+.076*brace))*X(-kneeUp-.162*t-sign*.128*t-kick),blend);
            l.knee.Rotate(actor,X(1.52*kneeUp+.297*t+sign*.17*t+1.35*kick),blend);
            l.foot.Rotate(actor,X(-.643*kneeUp-.242*t),blend);
        }
        actor.Rebuild();
        Swim(actor,body.Swim(),pxVec2(0.,0.),false,seconds);
    }
};

} // namespace titan::crew
