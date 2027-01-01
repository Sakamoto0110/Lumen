#pragma once

#include "ServiceReadings.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace titan::crew {

// The map, the public annunciators and the portable service panel are views
// of the same ship. The only panel-local state is navigation and focus.
class BridgeConsole {
public:
    using Recorder = electrical::PowerRecorder;
    using Event = Recorder::Event;
    enum class Face { Directory, Diagnostics };
    enum class Result { Stay, Power, Habitat, Close };
    enum Action : int {
        None=-1, Directory, Diagnostics, Power, Habitat, Close,
        PulseAC, PulseDC, Acknowledge, ReadAll, Latest, Older, Newer,
        Sleep, Find, WakeAll, Primary, Recall, Level0, Level1, Level2,
        Channel0, Channel1, Channel2, Channel3, Channel4,
        Event0, Event1, Event2, Event3, Event4, Event5,
        Station0, End=Station0+int(bridge::size)
    };

    static constexpr int pageSize=6;
    static constexpr std::array<HitBox,Station0> buttons{{
        {682,22,131,41},{822,22,139,41},{970,22,80,41},{579,22,95,41},{1059,22,73,41},
        {421,255,134,37},{985,255,134,37},{719,574,185,41},{917,574,197,41},
        {48,578,138,36},{547,578,121,36},{419,578,120,36},
        {770,491,158,42},{939,491,169,42},{939,555,169,42},{770,429,338,46},{770,555,158,42},
        {48,100,204,42},{260,100,204,42},{472,100,204,42},
        {770,361,64,45},{838,361,64,45},{906,361,64,45},{974,361,64,45},{1042,361,66,45},
        {47,363,621,32},{47,398,621,32},{47,433,621,32},{47,468,621,32},{47,503,621,32},{47,538,621,32}
    }};

    void Start(Face face, std::size_t origin=bridge::none);
    void Blur();
    void Advance(double seconds);
    Face Current() const { return face_; }
    std::size_t Selected() const { return station_; }
    int Level() const { return bridge::Deck(station_); }
    ElectricalStation::Part Target() const { return target_; }
    bool Confirming() const { return confirm_!=None; }
    static HitBox Marker(std::size_t i);
    int Pick(pxPoint point) const;
    Result Press(int action, District& d);
    Result Read(const pixie::Input& input, const PanelLayout& layout, District& d);
    template<class Surface> void Paint(const Surface& p, const District& d) const;

private:
    void Show(Face face);
    void Select(std::size_t i);
    void MoveStation(int direction);
    void ChangeEvent(int offset, const Recorder::Index& list);
    int Shortcut(pixie::Key key, District& d);
    std::size_t Row(const Recorder::Index& list) const;
    void Notice(std::string_view message) { message_=message; expires_=2.4; }
    template<class Surface> void DrawDirectory(const Surface& p, const District& d) const;
    template<class Surface> void DrawLog(const Surface& p, const District& d) const;
    template<class Surface>
    void Button(const Surface& p, int action, std::string_view text, bool on=false, bool enabled=true) const;

    Face face_=Face::Directory;
    ElectricalStation::Part target_=ElectricalStation::Core;
    std::size_t station_=bridge::main, origin_=bridge::none;
    Recorder::IdType selectedId_=0;
    std::string_view message_{};
    int hover_=None, confirm_=None;
    double expires_=0., confirmSeconds_=0.;
};

} // namespace titan::crew
