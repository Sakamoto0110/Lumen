#pragma once

#include "CrewPanel.hpp"

#include <array>
#include <string_view>

namespace titan::crew {

// The console sends decisions to the ship. It never advances a second plant.
class ElectricalStation {
public:
    enum Part : int { Core, StorageA, StorageB, Drives, Inverter, Direct, Vent, Drain, Car, Cabin, Grow, Display, PartCount };
    enum Action : int { Empty = -1, First = PartCount, Second, Third, Fourth, Reset, HabitatPage, Exit, Record };
    enum class Result { Stay, Habitat, Close, History };
    static_assert(PartCount - Vent == electrical::count);
    struct Cap {
        std::string_view legend;
        bool selected = false, blocked = false;
    };
    struct Caps {
        std::array<Cap, 4> keys{};
        int count = 0;
    };
    static constexpr std::array<HitBox, PartCount> parts{{
        {46,141,174,122}, {46,285,174,82}, {46,387,174,82},
        {319,141,422,79}, {319,234,150,108}, {319,363,150,106},
        {513,233,228,33}, {513,272,228,33}, {513,311,228,33},
        {513,358,228,33}, {513,397,228,33}, {513,436,228,33}
    }};
    static constexpr HitBox reset{961,575,165,44}, habitat{856,22,136,41}, exit{1001,22,125,41};
    static constexpr HitBox history{631,575,166,44};
    static constexpr std::array<std::string_view, PartCount> names{
        "Fusion reactor", "Storage A", "Storage B", "Drive group", "AC inverter", "DC distribution",
        "Air circulation", "Drainage", "Lift A", "Cabin lights", "Grow lights", "Bridge displays"
    };
    static HitBox Key(int i, int count);
    static std::string_view Status(const electrical::Meters& grid, const electrical::Policy& order);
    static bool Warning(const electrical::Meters& grid);
    void Start();
    void Blur();
    void Advance(double seconds);
    Caps Controls(const electrical::Meters& grid, const electrical::Policy& order) const;
    int Pick(pxPoint point, const Caps& caps) const;
    Result Read(const pixie::Input& input, const PanelLayout& layout, District& district);
    Result Press(int action, const electrical::Meters& grid, electrical::Policy& order);
    Part Selected() const { return selected_; }
    bool Pending() const { return confirm_ != Empty; }

    template<class Surface>
    void Paint(const Surface& p, const electrical::Meters& grid, const electrical::Policy& order) const;
private:
    Part selected_ = Core;
    int hover_ = Empty, cursor_ = 0, pressed_ = Empty, confirm_ = Empty;
    bool keyboard_ = false;
    double hold_ = 0., fade_ = 0.;
};

} // namespace titan::crew
