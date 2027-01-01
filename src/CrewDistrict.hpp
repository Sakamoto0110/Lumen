#pragma once

#include "CrewLayout.generated.hpp"
#include "CrewAmbience.hpp"
#include "BridgeNetwork.hpp"
#include "CrewHabitat.hpp"
#include "sim/PowerRecorder.hpp"
#include "CrewResponder.hpp"
#include "pixie/runtime/CharacterMotor3D.hpp"
#include "pixie/runtime/StaticModel3D.hpp"
#include "pixie/render/3d/MeshRenderer3D.hpp"

#include <array>
#include <string>
#include <string_view>

namespace titan::crew {

enum class Location {
    Bridge, Concourse, Engineering, Workshop, Lift, Stairs, Promenade, Commons, CabinA, CabinB,
    Avenue, WaterWorks, AirPlant, Infirmary, Equipment, CabinC, Garden, Service, Mechanical, Electrical
};

struct InteriorLens {
    std::string_view title;
    pxVec3 eye, target;
    double fov;
};

// Fixed installation points, separate from the player and lift transforms.
// The views show public areas. No surveillance cameras inside living quarters.
inline const std::array<InteriorLens,18> kLenses{{
    {"05    Concourse", {17.54,6.73,1.76}, {23.9,5.36,-.36}, 58.},
    {"05    Engineering", {31.28,8.77,-4.33}, {38.11,5.87,.81}, 61.},
    {"05    Workshop", {19.06,7.11,-17.14}, {24.2,5.14,-21.38}, 62.},
    {"05    Bridge", {11.19,7.48,6.286}, {1.27,4.09,.71}, 58.},
    {"00    Promenade", {27.81,-13.09,-1.82}, {22.32,-14.71,.76}, 61.},
    {"00    Commons", {12.32,-9.88,-7.98}, {1.84,-12.86,.1}, 57.},
    {"00    Stair A", {28.48,-11.9,10.66}, {26.81,-14.54,5.03}, 66.},
    {"00    Waterline", {15.82,-14.41,1.96}, {24.,-14.55,-.74}, 64.},
    {"00    Drill", {28.25,-12.89,1.31}, {24.37,-15.27,-.27}, 59.},
    {"00    Landing", {24.31,-12.82,3.59}, {26.67,-15.36,4.54}, 71.},
    {"05    Service", {22.64,6.69,-5.77}, {24.41,5.25,-11.34}, 60.},
    {"05    Mechanical", {28.02,6.363,-11.04}, {34.19,5.34,-11.98}, 61.},
    {"05    Electrical", {19.77,6.05,-4.91}, {18.38,5.44,-10.76}, 67.},
    {"09    Avenue", {33.17,22.67,1.718}, {23.14,21.31,-.28}, 61.},
    {"09    Water", {38.85,23.76,.082}, {47.38,22.74,0}, 71.},
    {"09    Air plant", {31.365,23.36,-3.633}, {31.32,22.45,-12.1}, 67.},
    {"09    Equipment", {8.53,22.77,-3.69}, {9.26,20.87,-9.56}, 62.},
    {"09    Greenhouse", {12.038,23.26,3.79}, {10.017,22.82,10.71}, 72.}
}};

/// All placements are authored in main.scene. Runtime owns partial door travel,
/// the moving car and the portal mask, never a second copy of the outside World.
class District {
public:
    bool Build(pixie::World& world, pixie::CollisionWorld3D& collisions);
    bool Enabled() const { return static_cast<bool>(car_); }
    // Fixed-step motion, returning the vertical displacement of the cabin passenger.
    double Step(pixie::CollisionWorld3D& world, pxVec3 feet, double seconds, bool interact, int liftStop=-1);
    bool Riding() const { return passenger_; }
    bool Busy() const { return state_ != Travel::Landed; }
    bool LiftPowered() const { return SupplyOn() && plant_.ShaftDry(); }
    bool LiftCommanded() const { return liftPowered_; }
    bool CallBridgeLift();
    bridge::Network& Displays() { return displays_; }
    const bridge::Network& Displays() const { return displays_; }
    std::size_t BridgePost(pxVec3 feet) const {
        if (!Enabled() || Locate(feet) != Location::Bridge) return bridge::none;
        if (Console(feet) == Station::Engineer) return bridge::engineering;
        return bridge::Nearest(feet);
    }
    electrical::Policy& GridControls() { return controls_; }
    const electrical::Policy& GridControls() const { return controls_; }
    const electrical::Meters& Grid() const { return grid_; }
    const electrical::PowerRecorder& Log() const { return log_; }
    electrical::PowerRecorder& Log() { return log_; }
    electrical::Demand GridDemand() const;
    void Supply(const electrical::Meters& meters) {
        grid_ = meters;
        log_.Observe(grid_);
        plant_.PumpSupply(grid_.Service(electrical::Circuit::Pumps));
    }
    bool SupplyOn() const { return liftPowered_ && grid_.Service(electrical::Circuit::Lift) >= .90; }
    void PowerLift(bool on) { liftPowered_ = on; }
    double Elevation() const { return elevation_; }
    bool Previewing() const { return preview_; }
    void Preview(bool on) { preview_=on; }
    void Watch(int selected) {
        lens_=(selected>=0 && selected<static_cast<int>(kLenses.size()))?selected:-1;
    }
    int Lens() const { return lens_; }
    InteriorLens ActiveLens() const;
    bool RemoteView() const { return lens_>=0 || preview_ || desk_; }
    void Desk(bool value) { desk_=value; }
    bool AtDesk() const { return desk_; }
    Ambience& Outlook() { return ambience_; }
    const Ambience& Outlook() const { return ambience_; }
    enum class Station { None, Air, Water, Garden, Equipment, Power, Mechanical, HabitatDesk, Outlook, Engineer };
    struct Workstation {
        Station id;
        Location place;
        double x,z,dx,dz;
    };
    // Both the map marker and the prompt use the center of the usable floor
    // area. Furniture can extend beyond the interaction rectangle.
    static constexpr std::array<Workstation,9> stations{{
        {Station::Engineer,Location::Bridge,-13.11,.70,1.36,5.96},
        {Station::Air,Location::AirPlant,31.30,-9.55,2.69,1.35},
        {Station::Water,Location::WaterWorks,44.57,0,1.16,1.84},
        {Station::Garden,Location::Garden,8.30,4.72,1.49,1.26},
        {Station::Equipment,Location::Equipment,9.18,-11.31,1.84,1.11},
        {Station::Power,Location::Electrical,18.70,-13.02,1.38,1.11},
        {Station::Mechanical,Location::Mechanical,37.38,-11.88,1.03,1.83},
        {Station::HabitatDesk,Location::Engineering,33.54,0,1.18,1.92},
        {Station::Outlook,Location::Commons,.8,.935,1.50,1.385}
    }};
    Station Console(pxVec3 feet) const;
    struct LockerBank {
        Location place;
        double x,z,dx,dz;
    };
    static constexpr std::array<LockerBank,6> lockers{{
        {Location::CabinA,35.80,-2.12,1.18,1.43},
        {Location::CabinB,26.515,-7.02,1.185,2.18},
        {Location::CabinC,-7.245,-3.96,.73,.86},
        {Location::CabinC,-2.467,-3.96,.73,.86},
        {Location::CabinC,.605,3.96,.73,.86},
        {Location::CabinC,-4.173,3.96,.73,.86}
    }};
    bool Locker(pxVec3 feet) const;
    void EnableUniform(bool available) { uniformAvailable_=available; uniform_=available; }
    bool UniformAvailable() const { return uniformAvailable_; }
    bool InUniform() const { return uniform_; }
    void ChangeClothes() { if (uniformAvailable_) uniform_=!uniform_; }
    void FanSetting(int value) { fanSetting_=std::clamp(value,0,2); }
    int FanSetting() const { return fanSetting_; }
    double FanSpeed() const { return rpm_; }
    double FanRotation() const { return fanAngle_; }
    void GardenSetting(int value) { gardenSetting_=std::clamp(value,0,2); }
    int GardenSetting() const { return gardenSetting_; }
    double Sun() const { return gardenSun_*grid_.Service(electrical::Circuit::Garden); }
    double GardenHour() const { return gardenHour_; }
    void CompactStairs(bool enabled) { compact_ = enabled; plant_.Stairs(!enabled); }
    const Habitat& Systems() const { return plant_; }
    Habitat& Systems() { return plant_; }
    const Responder& Crew() const { return responder_; }
    bool StationCrew(pxVec3 feet) { return responder_.Stage(plant_,feet); }
    void Advance(double seconds);
    double WaterLevel(pxVec3 point) const;
    double FloatTarget(pxVec3 feet,double desired) const;
    double Depth(pxVec3 point) const { return std::max(0.,WaterLevel(point)-point.y); }
    double StairTransition(pxVec3 before, pxVec3 after) const;
    double Open(std::size_t gate) const { return gates_[gate].opening; }
    Location Locate(pxVec3 eye) const;
    static pixie::ScopeId Scope(Location place);
    static std::string_view Title(Location place);
    bool Visible(pixie::ScopeId scope, pxVec3 camera) const;
    std::string Prompt(pxVec3 feet) const;
    pixie::Lighting3D Lighting(pxVec3 eye);

private:
    enum class Travel { Landed, Closing, Moving };
    struct Gate {
        std::array<pixie::Entity, 2> leaves;
        std::array<pixie::ColliderId3D, 2> colliders{};
        double opening = 0;
        double hold = 0;
    };
    void PlaceGate(std::size_t index, pixie::CollisionWorld3D& world, bool init);
    void PlaceCar(pixie::CollisionWorld3D& world, bool init);
    void Dispatch(double destination, bool passenger);
    bool AtLanding(pxVec3 feet) const;
    bool Aboard(pxVec3 feet) const;

    std::array<Gate, kPortals.size()> gates_;
    Ambience ambience_;
    Habitat plant_;
    electrical::Policy controls_;
    electrical::Meters grid_;
    electrical::PowerRecorder log_;
    bridge::Network displays_;
    Responder responder_;
    pixie::Entity car_,carMarker_;
    std::array<pixie::Entity,2> fans_,indicators_;
    int fanSetting_=1,gardenSetting_=1;
    double rpm_=18., fanAngle_=0.,gardenSun_=.52,gardenHour_=5.887;
    pixie::Mesh3D leaf_ = pixie::MakeBoxMesh3D({.5f,.5f,.051f});
    std::array<pixie::ColliderId3D, 7> carBody_{};
    Travel state_ = Travel::Landed;
    bool passenger_ = false, liftPowered_ = true, compact_ = true, preview_=false;
    bool uniformAvailable_=false, uniform_=false;
    int lens_=-1;
    bool desk_=false;
    double elevation_ = 4, from_ = 4, target_ = 4, timer_ = 0;
    std::array<pixie::Light3D, 10> lights_{};
};

} // namespace titan::crew
