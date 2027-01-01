#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <string_view>
#include <vector>

namespace pixie { struct Mesh3D; }

namespace titan::crew {

enum class LightingMode { Normal, Quiet, Emergency };

// Local, closed-loop water exercise. Each wet column has a free surface. Use
// metres, m², m³ and seconds throughout. The inlet and drain exchange water
// with a finite virtual tank, never with the ship's unrelated resource ledger.
class Habitat {
public:
    enum Cell : std::size_t { Commons, Passage, Single, Double, All };
    static constexpr std::array<std::string_view,5> names{
        "Commons", "Promenade", "Cabin A", "Cabin B", "All rooms"};
    static constexpr std::array<double,4> areas{24*21.,13.8*5.4,64.,64.};
    static constexpr double base=-16., maxLevel=2.87, ceiling=3.81, capacity=2130.;
    static constexpr double confirmation=5.;
    enum Flag : unsigned { Manual=1, Supply=2, Wet=4, Deep=8, Isolated=16, Reserve=32 };

    void PumpSetting(int setting) { pumpSetting_=std::clamp(setting,0,2); }
    int PumpSetting() const { return pumpSetting_; }
    void PumpSupply(double fraction) { pumpSupply_ = std::clamp(fraction, 0., 1.); }
    double PumpSupply() const { return pumpSupply_; }
    double PumpCapacity() const { return std::array{.4,1.,1.5}[pumpSetting_]; }
    void SetLight(LightingMode mode) { lighting_=mode; }
    LightingMode Lighting() const { return lighting_; }
    double Time() const { return elapsed_; }
    double Armed() const { return armed_; }
    bool Active() const { return active_; }
    bool Filling() const { return filling_; }
    bool Pumping() const { return pumping_; }
    bool Recovery() const { return recovery_; }
    bool Linked() const { return link_; }
    bool ShaftDry() const { return !isolated_; }
    bool LampTest() const { return test_>0; }
    bool FullStairs() const { return full_; }
    double TestLeft() const { return test_; }
    void Lamps() { test_=3.2; }
    Cell Inlet() const { return selected_; }
    bool CabinSelected() const { return selected_==Single || selected_==Double; }
    bool ToCeiling() const { return ceilingFill_ && CabinSelected(); }
    bool DoorSelected() const { return CabinSelected() || selected_==Commons; }
    bool Confirmed() const { return confirmed_; }
    bool TargetReached() const {
        if (!active_ || recovery_ || filling_ || pumping_) return false;
        if (selected_!=All) return Level(selected_)>=Target(selected_)-.002;
        return std::ranges::all_of(levels_,[](double level){ return level>=maxLevel-.002; });
    }
    bool SetCeiling(bool complete) {
        if (filling_ || recovery_ || !CabinSelected()) return false;
        if (complete!=ceilingFill_) { CancelArm(); confirmed_=false; }
        ceilingFill_=complete;
        return true;
    }
    // A release holds a lower-deck door while its physical travel and
    // obstruction logic still run. Clearing the hold is not a forced close.
    bool Held(Cell c) const { return c<All && gatesHeld_[c]; }
    bool HoldDoor(Cell c,bool held) {
        if (c==All || c==Passage || recovery_) return false;
        gatesHeld_[c]=held;
        CancelArm();
        return true;
    }
    bool Choose(Cell inlet) {
        if (inlet>All || recovery_ || filling_) return false;
        if (inlet!=selected_) confirmed_=false;
        selected_=inlet;
        if (!CabinSelected()) ceilingFill_=false;
        armed_=0;
        return true;
    }
    void NextInlet() { Choose(static_cast<Cell>((selected_+1)%5)); }
    void CancelArm() { armed_=0; }
    void Connect() { if (!recovery_) link_=!link_; }
    void Stairs(bool complete) { full_=complete; }
    void Fill() {
        if (recovery_) return;
        if (!confirmed_ && armed_<=0) { armed_=confirmation; return; }
        confirmed_=true;
        active_=true;
        filling_=!filling_;
        if (filling_) pumping_=false;
        armed_=0;
    }
    void Pump() {
        armed_=0;
        if (recovery_) return;
        pumping_=!pumping_;
        if (pumping_) filling_=false;
    }
    void Restore() {
        armed_=0;
        confirmed_=false;
        filling_=false;
        link_=false;
        ceilingFill_=false;
        gatesHeld_.fill(false);
        recovery_=pumping_=Volume()>0.;
        if (!recovery_) active_=false;
    }
    double Level(Cell id) const {
        return id>=All ? 0 : levels_[id];
    }
    double Volume() const { return std::accumulate(water_.begin(),water_.end(),0.); }
    double ReserveVolume() const { return capacity-Volume(); }
    double LevelAt(double x,double z) const;
    double Peak() const {
        return std::max({Level(Commons),Level(Passage),Level(Single),Level(Double)});
    }
    double Rate() const { return rate_; }
    double Transfer(Cell c) const { return c>=All ? 0. : flux_[c]; }
    static Cell Region(double x,double z) {
        if (z>=2.86 && x>=23.91 && x<=28.96 && z<11.22) return Passage;
        if (x<=15.04 && x>=-9.12 && std::abs(z)<10.5) return Commons;
        if (x>=29.16 && x<37.32 && std::abs(z)<4) return Single;
        if (z<=-2.86 && z>-11.02 && x>=20 && x<28) return Double;
        if (x>15.04 && x<29.16 && std::abs(z)<2.86) return Passage;
        return All;
    }

    unsigned Warnings(bool enabled) const {
        return (enabled?0u:Manual) | (filling_?Supply:0u) | (Peak()>wetThreshold?Wet:0u) |
               (Peak()>1.28?Deep:0u) | (isolated_?Isolated:0u) |
               (lighting_==LightingMode::Emergency?Reserve:0u);
    }
    bool Unread(bool power) const { return (Warnings(power)&~acknowledged_)!=0; }
    void Acknowledge(bool power) { acknowledged_=Warnings(power); }

    // Cell-centred shallow water, staggered fluxes. The solver runs when wet,
    // independent of viewpoint. The renderer only needs a snapshot when visible.
    static constexpr double spacing=.20, x0=-9.60, z0=-11.60;
    static constexpr int width=238,height=118;
    static constexpr double wetThreshold=.019;
    struct Pixel { float surface, vx, vz, foam; };
    // Sub-grid mist and entrained air follow the fixed fluid steps, regardless
    // of which camera sees the surge. Neither carries reservoir volume.
    struct Drop { float x,y,z,radius,vx,vy,vz,life; };
    static constexpr std::size_t maxDrops=3072, maxBubbles=1536;
    const std::vector<Drop>& Bubbles() const { return air_; }
    const std::vector<Drop>& Spray() const { return drops_; }
    struct Sample { double floor, depth, vx, vz, foam; };
    // A capsule footprint with a vertical span above the deck. Hydrodynamic
    // resistance scales with the fraction of each face below the waterline.
    struct Body {
        double x=0,z=0,axisX=0,axisZ=1,half=0,radius=0,bottom=0,thickness=0;
    };
    void SetBody(std::size_t slot,const Body& body) { bodies_.at(slot)=body; }
    const Body& BodyAt(std::size_t slot) const { return bodies_.at(slot); }
    double Head(Cell c) const { return c<All ? head_[c] : 0.; }
    double Pressure(Cell c) const { return 9.81*std::abs(Head(c)); } // kPa
    double Target(Cell c) const { return (ToCeiling() && selected_==c)?ceiling:maxLevel; }
    void Rasterize(const pixie::Mesh3D& collision);
    void Advance(double seconds,const std::array<double,3>& gates,bool enabled=true);
    // Accumulate fixed-step work independently of the presentation frequency.
    struct Work {
        std::size_t ticks=0, solves=0;
        double milliseconds=0;
    };
    void MeasureWork() { measure_=true; }
    const Work& MeasuredWork() const { return work_; }
    Sample At(double x,double z) const;
    void Wake(double x,double z,double vx,double vz,double vy,double swim,double dt);
    void Read(std::vector<Pixel>& output) const;
    double Landing() const { return landing_; }
    std::size_t Columns() const;
    double WaterBalance() const { return Volume()-delivered_; }

private:
    static constexpr int bins=382;
    static constexpr double square=spacing*spacing;
    using Four=std::array<double,4>;
    struct Column {
        double depth=0,bed=0;
        // East and south edges point along positive X and Z respectively.
        double east=0,south=0;
        double limit=0;
        double mx=0,mz=0, pushX=0,pushZ=0;
        float openEast=1,openSouth=1;
        float foam=0;
        Cell cell=All;
    };
    struct Door {
        int index;
        bool east;
        Cell room;
        double lateral;
        int gate;
    };
    struct Vent { int index; double gain; };
    struct Room {
        std::vector<int> indices;
        std::vector<Vent> vents;
        std::array<double,bins> fillCurve{};
        double target=0;
    };
    static double X(int i) { return x0+(i%width+.5)*spacing; }
    static double Z(int i) { return z0+(i/width+.5)*spacing; }
    static int Index(double x,double z);
    void Shape();
    void Prepare();
    void Solve(double dt,const std::array<double,3>& gates);
    void SupplyWater(double dt);
    void AddWater(Cell c,double amount);
    void DrainWater(Cell c,double amount);
    void Balance(double dt);
    void StepWater(double dt,const std::array<double,3>& gates);
    void Obstruct(const Body& body,double dt);
    void StepSpray(double dt);
    void Aerate(int index,double dx,double dz,double count,double depth);
    void Splash(int index,double dx,double dz,double strength,double count,double heightOffset=0.);
    float Random();
    void ClipRoof(Cell room);
    void UpdateGauges();

    int pumpSetting_=1;
    double pumpSupply_=1.;
    std::vector<Column> cells_;
    std::array<Room,4> rooms_;
    std::vector<Door> doors_;
    std::vector<Drop> drops_,air_;
    std::uint32_t random_=0x622b42faU;
    Four water_{}, flux_{}, levels_{}, head_{};
    std::array<Body,2> bodies_{};
    std::array<bool,4> gatesHeld_{};
    bool ceilingFill_=false, confirmed_=false;
    Work work_;
    bool measure_=false;
    double elapsed_=0, armed_=0, test_=0, rate_=0, delivered_=0, landing_=0;
    unsigned acknowledged_=0;
    Cell selected_=Double;
    LightingMode lighting_=LightingMode::Normal;
    bool link_=false, filling_=false, pumping_=false, active_=false;
    bool recovery_=false, isolated_=false, full_=false, ready_=false;
};

} // namespace titan::crew
