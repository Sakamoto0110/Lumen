#include "CrewDistrict.hpp"

#include "CdcModelBindings.hpp"
#include "LumenScenes.hpp"
#include "ModelPose.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

namespace titan::crew {
namespace {

using Model = pixie::StaticModelInstance3D;
constexpr double kTop = 20., kHigh = 4., kLow = -16.;
constexpr double kLeafSeconds = .48;
constexpr std::array kStops{kLow,kHigh,kTop};

double Landing(double y) { return y< -6. ? kLow : y<12. ? kHigh : kTop; }
int Deck(double y) { return static_cast<int>(std::round((y-kLow)/4.)); }

void Load(pixie::CollisionWorld3D& world, std::string_view asset,Habitat* basin=nullptr) {
    std::string error;
    const auto model = pixie::LoadStaticGlb(ProjectAsset(asset), error);
    if (!model || model->parts.empty()) throw std::runtime_error(std::format("Crew collision {}: {}", asset, error));
    for (const auto& part : model->parts) {
        if (!world.AddStaticMesh(part.mesh)) throw std::runtime_error("Invalid crew collision surface");
        if (basin) basin->Rasterize(part.mesh);
    }
}

void Update(pixie::CollisionWorld3D& world, pixie::ColliderId3D& id,
            const pixie::Mesh3D& mesh, const pixie::Transform3D& transform, bool init) {
    if (init) id = world.AddStaticMesh(mesh, transform);
    if (id == 0 || (!init && !world.UpdateStaticMesh(id, mesh, transform)))
        throw std::runtime_error("Invalid moving collision surface in crew district");
}

double Ease(double t) { return t * t * (3 - 2 * t); }

} // namespace

bool District::Build(pixie::World& world, pixie::CollisionWorld3D& collisions) {
    if (!scenes::Find(world, kTransit, kConcourse)) return false; // Original bridge-only scenes.
    car_ = scenes::Find(world, kCore, kLiftCar);
    carMarker_=scenes::Find(world,kCore,kCarMarker);
    if (!car_ || !carMarker_) throw std::runtime_error("Missing crew lift A or its floor indicator");
    for (std::size_t i=0;i<fans_.size();++i) {
        fans_[i]=scenes::Find(world,kAirPlant,kFan+i);
        indicators_[i]=scenes::Find(world,kWaterWorks,kIndicator+i);
        if (!fans_[i] || !indicators_[i]) throw std::runtime_error("Incomplete life-support plant");
    }
    Load(collisions, "models/crew/bridge-collision.glb");
    Load(collisions, "models/crew/district-collision.glb",&plant_);
    for (std::size_t i = 0; i < gates_.size(); ++i) {
        const auto& opening = kPortals[i];
        auto& gate = gates_[i];
        for (std::size_t j = 0; j < gate.leaves.size(); ++j) {
            gate.leaves[j] = scenes::Find(world, opening.scope, opening.first + j);
            if (!gate.leaves[j]) throw std::runtime_error("Missing crew door leaf");
        }
        PlaceGate(i, collisions, true);
    }
    PlaceCar(collisions, true);
    return true;
}

void District::PlaceGate(std::size_t index, pixie::CollisionWorld3D& world, bool init) {
    const auto& def = kPortals[index];
    auto& gate = gates_[index];
    for (std::size_t j = 0; j < gate.leaves.size(); ++j) {
        auto& model = gate.leaves[j].Get<Model>();
        const double d = (j == 0 ? -1 : 1) * (def.width * .25 + Ease(gate.opening) * (def.width * .5 + .042));
        model.x = def.x + (def.alongX ? 0 : d);
        model.y = def.y + def.height * .5;
        model.z = def.z - (def.alongX ? d : 0);
        const pixie::Transform3D placement{ModelPosition(model), ModelRotation(model), {def.width*.5, def.height, 1}};
        Update(world, gate.colliders[j], leaf_, placement, init);
    }
}

void District::PlaceCar(pixie::CollisionWorld3D& world, bool init) {
    auto& car = car_.Get<Model>();
    car.y = elevation_;
    const auto center = ModelPosition(car);
    auto& marker=carMarker_.Get<Model>();
    marker.x=center.x-1.581;
    marker.y=elevation_+.817+.149*((elevation_+16.)/4.);
    marker.z=center.z+1.733;
    // Six walls/returns and the deck follow the authored cabin. Scale the same proxy box.
    auto part = [&](int index, pxVec3 offset, pxVec3 size) {
        size.z /= .102;
        Update(world, carBody_[index], leaf_, pixie::Transform3D{.position=center+offset, .scale=size}, init);
    };
    part(0,{0,-.073,0},{4.14,.16,4.14});
    part(1,{0,2.99,0},{4.14,.16,4.14});
    part(2,{-1.922,1.455,0},{.20,2.91,4.14});
    part(3,{1.922,1.455,0},{.20,2.91,4.14});
    part(4,{0,1.455,1.881},{4.14,2.91,.194});
    part(5,{-1.614,1.455,-1.986},{.828,2.91,.156});
    part(6,{1.614,1.455,-1.986},{.828,2.91,.156});
}

bool District::AtLanding(pxVec3 feet) const {
    return std::abs(feet.x - 21) < 1.47 && feet.z > .84 && feet.z < 3.38 &&
           std::abs(feet.y-Landing(feet.y)) < .45;
}

bool District::Aboard(pxVec3 feet) const {
    return std::abs(feet.x - 21) < 1.847 && feet.z >= 3.38 && feet.z < 6.94 &&
           std::abs(feet.y - elevation_) < .36;
}

void District::Dispatch(double destination, bool passenger) {
    if (!LiftPowered() || Busy() || elevation_ == destination) return;
    from_ = elevation_;
    target_ = destination;
    state_ = Travel::Closing;
    passenger_ = passenger;
    timer_ = 0;
}

bool District::CallBridgeLift() {
    if (!Enabled() || !LiftPowered() || Busy() || passenger_ || elevation_ == kHigh) return false;
    Dispatch(kHigh, false);
    return Busy();
}

InteriorLens District::ActiveLens() const {
    auto shot=kLenses.at(static_cast<std::size_t>(lens_));
    if (!responder_.Active()) return shot;
    const auto person=responder_.Center();
    if (lens_==8) {
        // Pan from the room opening to the moving responder. Keep a safe
        // distance between the pan head and the staged actor at either end.
        if (responder_.Station()==Habitat::Single) {
            shot.eye={22.73,-12.865,2.31};
            shot.target={27.89,-15.12,0.};
        } else if (responder_.Station()==Habitat::Commons) {
            shot.eye={21.62,-12.84,-2.39};
            shot.target={16.37,-15.15,.03};
        }
        const double pan=glm::smoothstep(.08,3.,responder_.Travel());
        shot.target=glm::mix(shot.target,person,std::lerp(.31,.94,pan));
        shot.fov=std::clamp(51.+(4.-glm::length(person-shot.eye))*8.,46.,73.);
    }
    if (lens_==9 && responder_.Station()==Habitat::Double) {
        // Stay on the same side of the flow as Drill. A lens mounted on the
        // opposite jamb loses the responder behind the deck sign mid-pan.
        shot.eye={27.81,-13.18,1.92};
        shot.target=person;
        shot.target.y+=.17*std::clamp(person.y-Habitat::base-.43,0.,1.);
        shot.fov=std::clamp(59.-(glm::length(person-shot.eye)-2.8)*7.,39.,61.);
    }
    return shot;
}

electrical::Demand District::GridDemand() const {
    using namespace electrical;
    Demand demand;
    demand.use[Id(Circuit::Air)] = std::array{.36, 1., 1.84}[fanSetting_];
    demand.use[Id(Circuit::Pumps)] = plant_.Recovery() ? 1.5 : plant_.Pumping() ? plant_.PumpCapacity() : 0.;
    demand.use[Id(Circuit::Lift)] = Busy() ? 1. : liftPowered_ && plant_.ShaftDry() ? .08 : 0.;
    demand.use[Id(Circuit::Lights)] = plant_.Lighting() == LightingMode::Normal ? 1. :
                                     plant_.Lighting() == LightingMode::Quiet ? .58 : .18;
    demand.use[Id(Circuit::Garden)] = .08 + .92 * gardenSun_;
    demand.use[Id(Circuit::Bridge)] = displays_.Load(grid_.seconds);
    return demand;
}

void District::Advance(double seconds) {
    if (!Enabled()) return;
    ambience_.Advance(seconds);
    plant_.Advance(seconds,{Ease(Open(5)),Ease(Open(6)),Ease(Open(7))},SupplyOn());
    if (seconds<=0 || !std::isfinite(seconds)) return;
    // Each rotor follows the same eased shaft speed even outside its render scope.
    const double target=std::array{5.,18.,37.}[fanSetting_]*grid_.Service(electrical::Circuit::Air), response=1.48;
    const double drift=(rpm_-target)*(1.-std::exp(-response*seconds));
    fanAngle_=std::fmod(fanAngle_+(target*seconds+drift/response)*6.,360.);
    rpm_-=drift;
    fans_[0].Get<Model>().rotationZ=fanAngle_;
    fans_[1].Get<Model>().rotationZ=11.-fanAngle_;
    // These moving columns are scaled indicators of the remote exercise
    // reservoir and its return circuit, not two additional sources of water.
    auto& marker=carMarker_.Get<Model>();
    marker.scaleX=marker.scaleY=marker.scaleZ=LiftPowered() || Busy() ? 1. : .0001;
    const double used=std::clamp(plant_.Volume()/Habitat::capacity,0.,1.);
    indicators_[0].Get<Model>().scaleY=std::max(.0001,4.2*(1.-used));
    indicators_[1].Get<Model>().scaleY=std::max(.0001,4.2*used);
    const double hour=gardenSetting_==1?ambience_.Hour():(gardenSetting_==2?12.:0.);
    gardenHour_+=std::remainder(hour-gardenHour_,24.)*(1.-std::exp(-2.57*seconds));
    gardenHour_=std::fmod(gardenHour_+24.,24.);
    const double altitude=std::sin((gardenHour_-6)*std::numbers::pi/12);
    gardenSun_=Ease(std::clamp((altitude+.243)/.616,0.,1.));
}

double District::WaterLevel(pxVec3 p) const {
    const auto depth=plant_.LevelAt(p.x,p.z);
    // A dry lift stays isolated. The bottom landing shares the promenade's
    // level and emerges naturally where the stair treads rise above it.
    return depth>.001 ? Habitat::base+depth : -1000.;
}

// Dip naturally through the lower-deck frames, including the open stair
// mouth. Start before the capsule touches a lintel and float back up on exit.
double District::FloatTarget(pxVec3 feet,double desired) const {
    if (feet.y>Habitat::base+2.71) return desired;
    const auto dip=[&](double along,double across,double halfWidth,double clear) {
        const double near=1.-glm::smoothstep(.7,2.28,std::abs(along));
        const double centered=1.-glm::smoothstep(halfWidth,halfWidth+.42,std::abs(across));
        desired=std::lerp(desired,std::min(desired,Habitat::base+clear-1.985),near*centered);
    };
    for (std::size_t i=4;i<kPortals.size();++i) {
        const auto& port=kPortals[i];
        if (port.y!=kLow || gates_[i].opening<=0.) continue;
        const double dx=feet.x-port.x,dz=feet.z-port.z;
        dip(port.alongX?dx:dz,port.alongX?dz:dx,port.width*.5,port.height);
    }
    dip(feet.z-2.86,feet.x-26.42,2.18,2.91);
    for (double x:{19.1,22.96}) dip(feet.x-x,feet.z,1.89,3.04);
    if (feet.x>29.16 || feet.z< -2.86)
        desired=std::min(desired,Habitat::base+1.72);
    return desired;
}

double District::Step(pixie::CollisionWorld3D& world, pxVec3 feet, double seconds, bool interact, int liftStop) {
    if (!Enabled()) return 0;
    responder_.Step(plant_,world,seconds);
    if (!Busy() && LiftPowered()) {
        if (AtLanding(feet)) Dispatch(Landing(feet.y), false);
        else if (Aboard(feet)) {
            if (liftStop>=0 && liftStop<static_cast<int>(kStops.size())) Dispatch(kStops[liftStop],true);
            else if (interact) Dispatch(elevation_==kHigh ? kLow : kHigh, true);
        }
    }
    bool allClosed=true;
    for (std::size_t i=0; i<gates_.size(); ++i) {
        const auto& def=kPortals[i];
        auto& gate=gates_[i];
        const double dx=std::abs(feet.x-def.x), dz=std::abs(feet.z-def.z);
        const double along=def.alongX ? dx : dz;
        const double lateral=def.alongX ? dz : dx;
        const double high=def.y<0 && plant_.Active()?2.46:.64;
        const bool nearby=feet.y>def.y-.64 && feet.y<def.y+high &&
                          along<(i==0?2.11:2.61) && lateral<def.width*.5+.53;
        const bool occupied=nearby && along<.46;
        const bool docked=!def.lift || (!Busy() && elevation_==def.y);
        // An occupied threshold may hold a closing leaf. Walking into a locked
        // door from the corridor must never create an opening from rest.
        const bool permit=!def.lift || LiftPowered() || feet.z>def.z || (occupied && gate.opening>.03);
        if (nearby && docked && permit) gate.hold=.81;
        else gate.hold=docked ? std::max(0.,gate.hold-seconds) : 0;
        // Always permit a passenger to step out, including after a power-down.
        const bool stay=docked && def.lift && Aboard(feet);
        const bool release=(i==5 && plant_.Held(Habitat::Commons)) ||
                           (i==6 && plant_.Held(Habitat::Single)) ||
                           (i==7 && plant_.Held(Habitat::Double));
        const bool crew=i>=5 && def.y==kLow && responder_.InDoor(def.x,def.z,def.alongX,def.width);
        const double desired=(gate.hold>0 || stay || release || crew) ? 1 : 0;
        const double opening=std::clamp(desired,gate.opening-seconds/kLeafSeconds,gate.opening+seconds/kLeafSeconds);
        if (def.lift && opening>0.) allClosed=false;
        if (opening!=gate.opening) {
            gate.opening=opening;
            PlaceGate(i,world,false);
        }
    }
    if (state_==Travel::Closing && allClosed) {
        state_=Travel::Moving;
        timer_=0;
    }
    if (state_!=Travel::Moving) return 0;
    // Smoothstep acceleration on journeys of any length, including 00 <-> 09.
    const double flight=1.2+.17*std::abs(target_-from_);
    timer_=std::min(flight,timer_+seconds);
    const double previous=elevation_;
    const bool carrying=passenger_;
    elevation_=std::lerp(from_,target_,Ease(timer_/flight));
    if (timer_>=flight) {
        elevation_=target_;
        state_=Travel::Landed;
        passenger_=false;
        for (std::size_t i=0;i<gates_.size();++i)
            if (kPortals[i].lift && kPortals[i].y==target_) gates_[i].hold=2.32;
    }
    PlaceCar(world,false);
    return carrying ? elevation_-previous : 0;
}

double District::StairTransition(pxVec3 before, pxVec3 after) const {
    // Two visually identical, opposed doglegs hide the service-deck span.
    // Seam is perpendicular to the path and cuts only the intermediate landing.
    // Cross it in reverse to return immediately, even mid-stride.
    if (!Enabled() || !compact_ || after.z < 3.02 || after.z >= 5.46) return 0;
    constexpr double seam = 26.42;
    if (before.x >= seam && after.x < seam && std::abs(after.y-16) < .17) return -8;
    if (before.x < seam && after.x >= seam && std::abs(after.y-8) < .17) return 8;
    if (before.x >= seam && after.x < seam && std::abs(after.y) < .17) return -12;
    if (before.x < seam && after.x >= seam && std::abs(after.y+12) < .17) return 12;
    return 0;
}

Location District::Locate(pxVec3 eye) const {
    using enum Location;
    if (!Enabled()) return Bridge;
    if (eye.z>=2.864 && eye.z<7.37 && eye.x>=18.83 && eye.x<23.24) return Lift;
    if (eye.z>=2.91 && eye.x>=23.91 && eye.x<28.95 && eye.z<11.4) return Stairs;
    if (eye.y>16.) {
        if (eye.x<2.84) return CabinC;
        if (eye.x>36.76) return WaterWorks;
        if (eye.z>2.86) return Garden;
        if (eye.z< -2.86) return eye.x<14.7 ? Equipment : eye.x<26.01 ? Infirmary : AirPlant;
        return Avenue;
    }
    if (eye.y< -3.81) {
        if (eye.x<15.04) return Commons;
        if (eye.x>29.16) return CabinA;
        if (eye.z< -2.86) return CabinB;
        return Promenade;
    }
    if (eye.x<16.09) return Bridge;
    if (eye.z< -15.58) return Workshop;
    if (eye.z< -2.86) {
        if (eye.x<21.34) return Electrical;
        if (eye.x<26.66) return Service;
        if (eye.z< -8.19 || eye.x<30.36) return Mechanical;
    }
    if (eye.x>30.36) return Engineering;
    return Concourse;
}

std::string_view District::Title(Location place) {
    using enum Location;
    switch (place) {
    case Bridge: return "05   /   Bridge";
    case Concourse: return "05   /   Concourse";
    case Engineering: return "05   /   Engineering control";
    case Workshop: return "05   /   Engineers' workshop";
    case Lift: return "A   /   Crew lift";
    case Stairs: return "A   /   Emergency stairs";
    case Promenade: return "00   /   Promenade";
    case Commons: return "00   /   Crew commons";
    case CabinA: return "00   /   Cabin A";
    case CabinB: return "00   /   Cabin B";
    case Avenue: return "09   /   Life support avenue";
    case WaterWorks: return "09   /   Water treatment";
    case AirPlant: return "09   /   Atmosphere plant";
    case Infirmary: return "09   /   Infirmary";
    case Equipment: return "09   /   CDC equipment";
    case CabinC: return "09   /   Quarters C";
    case Garden: return "09   /   Greenhouse";
    case Service: return "05   /   Service passage";
    case Mechanical: return "05   /   Mechanical maintenance";
    case Electrical: return "05   /   Electrical maintenance";
    }
    return "Crew deck";
}

pixie::ScopeId District::Scope(Location place) {
    using enum Location;
    switch (place) {
    case Bridge: return scenes::kBridge;
    case Concourse: return kTransit;
    case Engineering: return kEngineering;
    case Workshop: return kWorkshop;
    case Lift: case Stairs: return kCore;
    case Promenade: return kResidential;
    case Commons: return kCommons;
    case CabinA: return kCabinA;
    case CabinB: return kCabinB;
    case Avenue: return kAvenue;
    case WaterWorks: return kWaterWorks;
    case AirPlant: return kAirPlant;
    case Infirmary: return kInfirmary;
    case Equipment: return kEquipment;
    case CabinC: return kCabinC;
    case Garden: return kGarden;
    case Service: return kService;
    case Mechanical: return kMechanical;
    case Electrical: return kElectrical;
    }
    return {};
}

bool District::Visible(pixie::ScopeId scope, pxVec3 camera) const {
    if (!Enabled()) return scope==scenes::kBridge;
    using enum Location;
    const auto here=Scope(Locate(camera));
    if (scope==here) return true;
    const auto pass=[&](std::size_t i) { return gates_[i].opening>0; };
    const bool core=here==kCore;
    const bool lower=here==kResidential || here==kCabinA || here==kCabinB || here==kCommons ||
                     (core && camera.y< -10.89);
    const bool top=here==kAvenue || here==kEquipment || here==kInfirmary || here==kAirPlant ||
                   here==kWaterWorks || here==kGarden || here==kCabinC || (core && camera.y>17.99);
    const bool branch=here==kService || here==kWorkshop || here==kElectrical || here==kMechanical;
    const bool middle=here==kTransit || here==kEngineering ||
                      (here==scenes::kBridge && (pass(0) || camera.x>12.8)) ||
                      (branch && pass(2)) || (core && camera.y>1.98 && camera.y<9.11);
    // Closed leaves are part of the adjacent passage, not the room. A view
    // into a room can cross the branch and transit passages at the same time.
    if (scope==kTransit) return middle || here==scenes::kBridge || here==kService;
    if (scope==kResidential) return lower;
    if (scope==kAvenue) return top;
    if (scope==kCore) return middle || lower || top;
    if (scope==scenes::kBridge) return middle && pass(0);
    if (scope==kEngineering) return middle && pass(1);
    if (scope==kService) return branch || (middle && pass(2));
    if (scope==kWorkshop) return (branch || (middle && pass(2))) && pass(15);
    if (scope==kMechanical) return (branch || (middle && pass(2))) && pass(16);
    if (scope==kElectrical) return (branch || (middle && pass(2))) && pass(17);
    if (scope==kCommons) return lower && pass(5);
    if (scope==kCabinA) return lower && pass(6);
    if (scope==kCabinB) return lower && pass(7);
    if (scope==kWaterWorks) return top && pass(9);
    if (scope==kAirPlant) return top && pass(10);
    if (scope==kInfirmary) return top && pass(11);
    if (scope==kEquipment) return top && pass(12);
    if (scope==kCabinC) return top && pass(13);
    if (scope==kGarden) return top && pass(14);
    return false;
}

District::Station District::Console(pxVec3 feet) const {
    if (!Enabled()) return Station::None;
    const auto here=Locate(feet);
    for (const auto& station:stations) {
        // The bridge spans three floors in one scope. Do not activate the
        // ground-floor post from the walkway directly above it.
        if (station.id==Station::Engineer && std::abs(feet.y)>1.05) continue;
        if (here==station.place && std::abs(feet.x-station.x)<station.dx && std::abs(feet.z-station.z)<station.dz)
            return station.id;
    }
    return Station::None;
}

bool District::Locker(pxVec3 feet) const {
    if (!UniformAvailable() || Depth(feet)>.15) return false;
    const auto place=Locate(feet);
    return std::any_of(lockers.begin(),lockers.end(),[&](const auto& bank) {
        return bank.place==place && std::abs(feet.x-bank.x)<bank.dx && std::abs(feet.z-bank.z)<bank.dz;
    });
}

std::string District::Prompt(pxVec3 feet) const {
    if (!Enabled()) return {};
    if (Locker(feet)) return InUniform()?"E    Locker    /    Change into blazer":"E    Locker    /    Put on duty uniform";
    switch (Console(feet)) {
    case Station::Outlook: return "E    Panorama    /    Change view, time and lighting";
    case Station::HabitatDesk: return "Q    Use desk     ·     E    Open habitat console";
    case Station::Air: return "E    Air plant    /    Fan speed";
    case Station::Water: return "E    Water treatment    /    Exercise tank";
    case Station::Garden: return "E    Greenhouse    /    Growing lights";
    case Station::Equipment: return "E    View public cameras";
    case Station::Engineer: return "E    General engineering    /    Power distribution";
    case Station::Power: return "E    Local distribution    /    AC and DC services";
    case Station::Mechanical: return "E    Maintenance    /    Pump speed";
    default: break;
    }
    if (Busy() && (passenger_ || AtLanding(feet)))
        return std::format("Lift A    /    {}    ·    {:02}   to   {:02}",
                           passenger_ ? "In transit" : "Arriving", Deck(elevation_), Deck(target_));
    if (AtLanding(feet) || Aboard(feet)) {
        if (!LiftPowered()) return "Lift offline    /    Use the adjacent emergency stairs";
        if (Aboard(feet)) return std::format("1    Commons  00       2    Bridge  05       3    Life support  09       E    To  {:02}",
                                             elevation_==kHigh ? 0 : 5);
        return "Lift A    /    Step inside";
    }
    if (Locate(feet)==Location::Stairs) return "Stair A    /    00  Commons     ·     05  Bridge     ·     09  Life support";
    if (Locate(feet)==Location::Commons) return "F7    Panorama    /    Landscape and time";
    const auto post = BridgePost(feet);
    if (post != bridge::none) {
        if (!grid_.DisplaysOn()) return "Bridge displays offline    /    F5    Portable power panel";
        return std::format("E    {}    /    {}",bridge::stations[post].title,
                           displays_.Awake(post) ? "Bridge services" : "Wake display");
    }
    if (feet.x>11.9 && feet.x<16.1 && std::abs(feet.z)<2.55 && std::abs(feet.y-kHigh)<.61)
        return "Crew district    /    Double door opposite the map";
    return {};
}

pixie::Lighting3D District::Lighting(pxVec3 eye) {
    using enum Location;
    const auto area=Locate(eye);
    const bool soft=area==Commons || area==CabinA || area==CabinB || area==CabinC || area==Garden;
    const bool bridge=area==Bridge;
    pixie::Lighting3D result;
    result.ambient=soft ? pxVec3f(.695f,.654f,.626f) : pxVec3f(.635f,.672f,.732f);
    const pxVec3f warm(1.f,.822f,.656f), cool(.743f,.879f,1.f), neutral(.972f,.975f,1.f);
    int count=0;
    lights_[count++]={.kind=pixie::LightKind3D::Directional,.direction=glm::normalize(pxVec3(.44,-1,.27)),
                      .color=soft ? warm : neutral,.intensity=.257f};
    auto point=[&](double x,double y,double z,pxVec3f tint,float energy,float range) {
        lights_[count++]={.position={x,y,z},.color=tint,.intensity=energy,.range=range};
    };
    if (bridge) {
        for (int x : {-11,11}) for (int z : {-7,7}) point(x,9,z,cool,.62f,13);
        point(0,10,0,neutral,.72f,19);
        point(13,7.27,0,neutral,.54f,7);
    } else if (area==Engineering) {
        point(40.5,7.4,0,{.43f,.92f,1.f},1.12f,11);
        for (int z : {-5,5}) {
            point(34,9,z,neutral,.74f,10);
            point(43,9,z,cool,.73f,10);
        }
    } else if (area==Commons) {
        const float day=ambience_.Daylight(),link=static_cast<float>(ambience_.Link());
        const float gold=static_cast<float>(std::exp(-std::pow(ambience_.Altitude()*5,2)));
        const float sun=std::lerp(.67f,day,link);
        const auto sky=glm::mix(pxVec3f{.25f,.43f,.92f},cool,sun);
        const auto wash=glm::mix(sky,pxVec3f{1,.695f,.451f},gold*.716f*link);
        result.ambient=glm::mix(pxVec3f{.245f,.231f,.326f},pxVec3f{.731f,.707f,.683f},sun)
                       +pxVec3f(.113f,.042f,.011f)*(gold*link);
        lights_.front().color=glm::mix(warm,wash,link*.78f);
        lights_.front().intensity=.111f+.167f*sun;
        lights_.front().direction=glm::normalize(pxVec3(.765,-.869,
            std::cos(ambience_.Hour()*std::numbers::pi/12)*.63*link));
        point(-8.4,-10.51,0,wash,.61f+.71f*sun,17);
        for (int z : {-5,5}) {
            for (int x : {3,10}) point(x,-12.74,z,warm,1.02f-.31f*sun,7);
            point(-2.31,-12.95,z,{1,.618f,.347f},.94f-.55f*sun,6);
        }
        point(-2.8,-9.1,0,neutral,.29f+.31f*sun,14);
    } else if (area==Stairs || area==Lift) {
        for (int i=0;i<=9;++i) {
            const double lightY=22.91-i*4;
            if (std::abs(eye.y-lightY)<11.) point(26.4,lightY,6.33,cool,.56f,6);
        }
        point(21,elevation_+2.747,5,neutral,.56f,6);
    } else {
        const double floor=Landing(eye.y);
        for (int x : {18,23,28}) point(x,floor+3.59,0,neutral,.63f,7);
        if (area==CabinB) point(24,floor+3.21,-7.38,warm,.77f,8);
        if (area==Workshop) for (int x:{21,27}) point(x,7.24,-21.24,neutral,.89f,10);
        if (area==Service || area==Mechanical || area==Electrical) {
            point(24,7.34,-6.51,neutral,.62f,7);
            point(24,7.34,-13.44,cool,.62f,7);
            if (area==Mechanical) for (int x:{30,36}) point(x,7.11,-11.88,warm,.87f,8);
            if (area==Electrical) for (int z:{-6,-12}) point(18.75,7.1,z,cool,.84f,8);
        }
        if (area==Avenue) for (int x:{6,12,34}) point(x,23.49,0,cool,.74f,8);
        if (area==Equipment || area==AirPlant || area==Infirmary) {
            const double x=area==Equipment ? 9.18 : area==AirPlant ? 31.3 : 20.44;
            for (int z:{-6,-11}) point(x,23.17,z,area==Infirmary?neutral:cool,.93f,9);
        }
        if (area==WaterWorks) for (int z:{-4,4}) point(43,24.31,z,{.45f,.89f,1},1.09f,10);
        if (area==Garden) {
            const auto light=static_cast<float>(gardenSun_);
            result.ambient=glm::mix(pxVec3f(.214f,.265f,.355f),pxVec3f(.712f,.743f,.653f),light);
            lights_.front().intensity=.09f+.249f*light;
            lights_.front().color=glm::mix(cool,warm,light);
            for (int x:{7,14}) for (int z:{6,11})
                point(x,24.11,z,glm::mix(pxVec3f(.582f,.712f,1.f),pxVec3f(1,.967f,.745f),light),
                      .364f+.523f*light,9);
        }
        if (area==CabinC) for (int z:{-3,3}) point(-3.32,23.18,z,warm,.89f,9);
        if (area==CabinA) point(33.32,floor+3.171,0,warm,.874f,8);
    }
    const auto mode=plant_.Lighting();
    if (mode==LightingMode::Quiet) {
        result.ambient*=pxVec3f(.376f,.446f,.664f);
        for (int i=0;i<count;++i) {
            lights_[i].color*=pxVec3f(1,.811f,.716f);
            lights_[i].intensity*=.641f;
        }
    } else if (mode==LightingMode::Emergency) {
        result.ambient={.171f,.146f,.185f};
        const auto pulse=static_cast<float>(.58+.42*std::sin(plant_.Time()*3.25));
        for (int i=0;i<count;++i) {
            lights_[i].color=i%2==0 ? pxVec3f{1,.59f,.362f}:pxVec3f{1,.122f,.047f};
            lights_[i].intensity*=i%2==0 ? .437f : .612f+1.91f*pulse;
        }
    }
    // Egress lighting stays readable with the cabin circuits isolated. The
    // greenhouse also responds to its own growth-light relay.
    const double supply=grid_.Service(electrical::Circuit::Lights);
    double level=.24+.76*supply;
    if (area==Garden) level*=.49+.51*grid_.Service(electrical::Circuit::Garden);
    if (grid_.temperature>=.80 && !grid_.shed) level*=.96+.04*std::sin(plant_.Time()*5.13);
    const float gain=static_cast<float>(level);
    result.ambient*=.44f+.56f*gain;
    for (int i=0;i<count;++i) lights_[i].intensity*=gain;
    result.lights={lights_.data(),static_cast<std::size_t>(count)};
    return result;
}

} // namespace titan::crew
