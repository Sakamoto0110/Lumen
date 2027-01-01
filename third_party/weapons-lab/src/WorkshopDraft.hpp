#pragma once

#include "components/Cannon.hpp"
#include "Coolant.hpp"
#include "Spawning.hpp"
#include "TurretLayout.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace weapons_lab {

struct SpawnSetup {
    bool enabled = true;
    double speed = 80, radius = 18, health = 3, destination = .3;
    int cap = 40;
    std::vector<SpawnBand> bands;
};
struct WorkshopField {
    int id;
    std::string label;
    double value, minimum, maximum, step;
    bool integral = false, toggle = false;
};

// A value-only transaction. None of these edits touch a World until Apply succeeds.
struct WorkshopDraft {
    static constexpr int kSchemaVersion = 1; // In-memory draft contract; no persistence format is promised.
    enum Field {
        Length=1000, HalfWidth, Density, HeatCapacity, Reload, ReturnSpeed, RearFlow, Spacing, Forward, RearCapacity, BodyCapacity,
        Capacity=1020, InputPower, StartingCharge,
        Inventory=1040, FluidCapacity, PumpFlow, PumpPower, Radiator, AbsorberFlow, TableFlow, AnchorFlow,
        SpawnEnabled=1060, TargetSpeed, TargetRadius, TargetHealth, Destination, GlobalCap,
        BandEnabled=1080, Inner, Outer, Interval, Threshold
    };
    std::vector<CannonSettings> barrels;
    double spacing=.44, forward=.2, capacity=3e6, inputPower=30000, startingCharge=100;
    bool centreGap=false;                       // four barrels as AB CD
    double yokeMargin=.05, tableSize=kTurntableSize; // the fit rule's inputs, captured from the Turntable

    // The six layouts (TurretLayout.hpp). Changing the layout adds barrels on the right (each a copy of
    // its left neighbour) or removes them from the right.
    BarrelLayout Layout() const { return LayoutOf(static_cast<int>(barrels.size()), centreGap); }
    void SetLayout(BarrelLayout layout) {
        const auto count = static_cast<std::size_t>(BarrelCount(layout));
        if (barrels.empty()) barrels.resize(1);
        while (barrels.size() < count) barrels.push_back(barrels.back());
        barrels.resize(count);
        centreGap = HasCentreGap(layout);
    }
    std::vector<double> HalfWidths() const {
        std::vector<double> result;
        for (const auto& b : barrels) result.push_back(b.thickness);
        return result;
    }
    std::string FitError() const { return LayoutFitError(forward, spacing, centreGap, HalfWidths(), yokeMargin, tableSize); }
    // The auto-spacing helper: the largest pitch, and the largest half-width when the current one cannot fit.
    bool AutoSpace() {
        double widest = 0.0;
        for (const auto& b : barrels) widest = std::max(widest, b.thickness);
        AutoSpacing result;
        if (!weapons_lab::AutoSpace(forward, static_cast<int>(barrels.size()), centreGap, widest, yokeMargin, result, tableSize)) return false;
        if (barrels.size() > 1) spacing = std::clamp(result.spacing, .05, 4.0);
        if (result.changedHalfWidth) for (auto& b : barrels) b.thickness = std::max(.02, result.halfWidth);
        return true;
    }
    CoolantConfig cooling;
    std::vector<SpawnSetup> spawners;

    std::vector<WorkshopField> Fields(int section, int barrel=0, int spawner=0, int band=0) const {
        if (section==0 && barrel>=0 && barrel<static_cast<int>(barrels.size())) {
            const auto& b=barrels[static_cast<std::size_t>(barrel)];
            return {{Length,"Length (m)",b.length,.1,8,.05}, {HalfWidth,"Half-width (m)",b.thickness,.02,1,.01},
                {Density,"Mass coefficient",b.density,100,20000,100}, {HeatCapacity,"Thermal multiplier",b.thermalMaterial.capacityScale,.1,5,.05},
                {Reload,"Nominal reload (s)",b.reloadTime,.05,10,.05}, {ReturnSpeed,"Nominal return (m/s)",b.recoilRecovery,.05,10,.05},
                {RearFlow,"Rear flow rating (u/s)",b.coolantFlow,0,100,1},
                {RearCapacity,"Rear reference capacity",b.baseHeatCapacity,10,1e6,100}, {BodyCapacity,"Body reference capacity",b.bodyHeatCapacity,10,1e6,100},
                {Spacing,"Mount spacing (m)",spacing,.05,4,.01}, {Forward,"Mount forward (m)",forward,0,4,.05}};
        }
        if (section==1) return {{Capacity,"Reserve capacity (J)",capacity,1000,1e8,10000},
            {InputPower,"Energy input (W)",inputPower,1,1e7,1000},{StartingCharge,"Starting charge (%)",startingCharge,0,100,1}};
        if (section==2) return {{Inventory,"Coolant inventory (u)",cooling.inventory,0,1000,1},
            {FluidCapacity,"Fluid heat coefficient",cooling.specificCapacity,1,10000,10},
            {PumpFlow,"Pump flow limit (u/s)",cooling.maxFlow,0,300,1}, {PumpPower,"Pump power (W)",cooling.pumpPower,0,10000,25},
            {Radiator,"Radiator coefficient",cooling.rejectionConductance,0,20000,100},
            {AbsorberFlow,"Absorber flow (u/s)",cooling.absorberFlow,0,100,1},
            {TableFlow,"Turntable flow (u/s)",cooling.tableFlow,0,100,1}, {AnchorFlow,"Anchor flow (u/s)",cooling.anchorFlow,0,100,1}};
        if (section==3 && spawner>=0 && spawner<static_cast<int>(spawners.size())) {
            const auto& s=spawners[static_cast<std::size_t>(spawner)];
            std::vector<WorkshopField> result{{SpawnEnabled,"Spawner",s.enabled?1.0:0.0,0,1,1,true,true},
                {TargetSpeed,"Target speed (wu/s)",s.speed,1,2000,5},{TargetRadius,"Target radius (wu)",s.radius,2,200,1},
                {TargetHealth,"Target HP",s.health,.1,1000,.5},{Destination,"Destination width",s.destination,0,1,.01},
                {GlobalCap,"Global population cap",static_cast<double>(s.cap),0,10000,1,true}};
            if (band>=0 && band<static_cast<int>(s.bands.size())) {
                const auto& b=s.bands[static_cast<std::size_t>(band)];
                result.insert(result.end(), {{BandEnabled,"Band",b.enabled?1.0:0.0,0,1,1,true,true},
                    {Inner,"Inner radius (R0)",b.inner,0,9000,.1},{Outer,"Outer radius (R0)",b.outer,0,9000,.1},
                    {Interval,"Birth interval (s)",b.interval,.05,86400,.05},
                    {Threshold,"Birth threshold",static_cast<double>(b.birthThreshold),0,1000,1,true}});
            }
            return result;
        }
        return {};
    }
    bool Set(int id, double value, int section, int barrel, int spawner, int band) {
        bool found=false;
        for (const auto& f:Fields(section,barrel,spawner,band)) if(f.id==id) {
            found=std::isfinite(value)&&value>=f.minimum&&value<=f.maximum&&(!f.integral||value==std::floor(value)); break;
        }
        if(!found)return false;
        if((id>=Length&&id<=RearFlow)||id==RearCapacity||id==BodyCapacity) {
            auto& b=barrels[static_cast<std::size_t>(barrel)];
            switch(id) { case Length:b.length=value;break;case HalfWidth:b.thickness=value;break;
            case Density:b.density=value;break;case HeatCapacity:b.thermalMaterial.capacityScale=value;break;
            case Reload:b.reloadTime=value;break;case ReturnSpeed:b.recoilRecovery=value;break;case RearFlow:b.coolantFlow=value;break;case RearCapacity:b.baseHeatCapacity=value;break;case BodyCapacity:b.bodyHeatCapacity=value;break; }
        } else if(id>=SpawnEnabled&&id<=GlobalCap) {
            auto& s=spawners[static_cast<std::size_t>(spawner)];
            switch(id) {case SpawnEnabled:s.enabled=value!=0;break;case TargetSpeed:s.speed=value;break;
            case TargetRadius:s.radius=value;break;case TargetHealth:s.health=value;break;case Destination:s.destination=value;break;
            case GlobalCap:s.cap=static_cast<int>(value);break;}
        } else if(id>=BandEnabled&&id<=Threshold) {
            auto& b=spawners[static_cast<std::size_t>(spawner)].bands[static_cast<std::size_t>(band)];
            switch(id) {case BandEnabled:b.enabled=value!=0;break;case Inner:b.inner=value;break;case Outer:b.outer=value;break;
            case Interval:b.interval=value;break;case Threshold:b.birthThreshold=static_cast<int>(value);break;}
        } else switch(id) {
            case Spacing:spacing=value;break;case Forward:forward=value;break;
            case Capacity:capacity=value;break;case InputPower:inputPower=value;break;case StartingCharge:startingCharge=value;break;
            case Inventory:cooling.inventory=value;break;case FluidCapacity:cooling.specificCapacity=value;break;
            case PumpFlow:cooling.maxFlow=value;break;case PumpPower:cooling.pumpPower=value;break;
            case Radiator:cooling.rejectionConductance=value;break;case AbsorberFlow:cooling.absorberFlow=value;break;
            case TableFlow:cooling.tableFlow=value;break;case AnchorFlow:cooling.anchorFlow=value;break;
            default:return false;
        }
        return true;
    }
    // Fictional gameplay profiles. Custom coefficients remain editable after choosing a profile.
    void Material(int barrel,int profile) {
        if(barrel<0||barrel>=static_cast<int>(barrels.size()))return;
        auto& b=barrels[static_cast<std::size_t>(barrel)];
        if(profile==0){b.density=7800;b.thermalMaterial.capacityScale=1;}
        if(profile==1){b.density=5070;b.thermalMaterial.capacityScale=.65;}
        if(profile==2){b.density=9750;b.thermalMaterial.capacityScale=1.6;}
    }
    int MaterialProfile(int barrel) const {
        if(barrel<0||barrel>=static_cast<int>(barrels.size()))return 3;
        const auto& b=barrels[static_cast<std::size_t>(barrel)];
        if(b.density==7800&&b.thermalMaterial.capacityScale==1)return 0;
        if(b.density==5070&&b.thermalMaterial.capacityScale==.65)return 1;
        if(b.density==9750&&b.thermalMaterial.capacityScale==1.6)return 2;
        return 3;
    }
    std::vector<std::string> Errors() const {
        std::vector<std::string> errors;
        const auto check=[&](const std::vector<WorkshopField>& fields,const std::string& prefix) {
            for(const auto& f:fields) if(!std::isfinite(f.value)||f.value<f.minimum||f.value>f.maximum||(f.integral&&f.value!=std::floor(f.value)))
                errors.push_back(prefix+f.label+": outside the supported range.");
        };
        if(barrels.empty())errors.push_back("No mounted barrels.");
        for(int i=0;i<static_cast<int>(barrels.size());++i) check(Fields(0,i),"Barrel "+std::to_string(i+1)+": ");
        if(!barrels.empty())if(const auto fit=FitError();!fit.empty())errors.push_back(fit);
        check(Fields(1),"Power: ");check(Fields(2),"Cooling: ");
        for(int s=0;s<static_cast<int>(spawners.size());++s) {
            check(Fields(3,0,s,-1),"Spawner "+std::to_string(s+1)+": ");
            const auto& bands=spawners[static_cast<std::size_t>(s)].bands;
            for(int b=0;b<static_cast<int>(bands.size());++b) {
                check(Fields(3,0,s,b),"Band "+std::to_string(b+1)+": ");
                const auto& item=bands[static_cast<std::size_t>(b)];
                if(!(item.outer>item.inner))errors.push_back("Band "+std::to_string(b+1)+": outer radius must exceed inner radius.");
                if(b&&item.inner<bands[static_cast<std::size_t>(b-1)].outer)errors.push_back("Bands must be ordered near to far and must not overlap, including disabled bands.");
            }
        }
        return errors;
    }
    struct Change {std::string label;double before,after;};
    std::vector<Change> Changes(const WorkshopDraft& original) const {
        std::vector<Change> changes;
        const auto compare=[&](int section,int barrel,int spawner,int band,const std::string& prefix,int first,int last) {
            const auto before=original.Fields(section,barrel,spawner,band);
            for(const auto& f:Fields(section,barrel,spawner,band)) if(f.id>=first&&f.id<=last)
                for(const auto& old:before) if(old.id==f.id&&old.value!=f.value)changes.push_back({prefix+f.label,old.value,f.value});
        };
        for(int b=0;b<static_cast<int>(barrels.size());++b) {
            compare(0,b,0,0,"Barrel "+std::to_string(b+1)+" / ",Length,RearFlow);
            compare(0,b,0,0,"Barrel "+std::to_string(b+1)+" / ",RearCapacity,BodyCapacity);
        }
        if(Layout()!=original.Layout())
            changes.push_back({std::string("Layout / ")+BarrelLayoutName(original.Layout())+" -> "+BarrelLayoutName(Layout())+" (barrels)",
                               static_cast<double>(original.barrels.size()),static_cast<double>(barrels.size())});
        compare(0,0,0,0,"Layout / ",Spacing,Forward);compare(1,0,0,0,"Power / ",Capacity,StartingCharge);
        compare(2,0,0,0,"Cooling / ",Inventory,AnchorFlow);
        for(int s=0;s<static_cast<int>(spawners.size());++s) {
            const auto prefix="Spawner "+std::to_string(s+1)+" / ";
            compare(3,0,s,-1,prefix,SpawnEnabled,GlobalCap);
            for(int b=0;b<static_cast<int>(spawners[static_cast<std::size_t>(s)].bands.size());++b)
                compare(3,0,s,b,prefix+"band "+std::to_string(b+1)+" / ",BandEnabled,Threshold);
        }
        return changes;
    }
};

} // namespace weapons_lab
