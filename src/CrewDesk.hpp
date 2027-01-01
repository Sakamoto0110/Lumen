#pragma once

#include "CrewDeskLayout.hpp"
#include "CrewPanel.hpp"
#include "BridgeRepeater.hpp"
#include "pixie/render/RenderTarget.hpp"
#include "pixie/render/gl/GlVertexArray.hpp"
#include "pixie/render/gl/ShaderProgram.hpp"
#include "pixie/runtime/Fonts.hpp"
#include "pixie/runtime/SpriteImages.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace titan::crew {

struct DeskKey {
    using Act=Switchboard::Action;
    std::string_view label,description;
    Act action;
    int panorama=-1;
    bool Lit(const District& d) const;
};

inline constexpr auto deskKeys=[] {
    using enum Switchboard::Action;
    return std::array<DeskKey,DeskLayout::count>{{
        {"WORK","Work lighting",Bright},{"QUIET","Quiet lighting",Dim},
        {"RED","Emergency lighting",Reserve},{"TEST","Check the lamps",Lamps},
        {"MESS","Select Commons",Lounge},{"HALL","Select promenade",Hall},
        {"A","Select Cabin A",Single},{"B","Select Cabin B",Double},
        {"LOW","Air circulation  /  low",FanSlow},{"NOM","Air circulation  /  normal",FanNormal},
        {"MAX","Air circulation  /  high",FanFast},{"AIR","View air plant",SeeAir},
        {"06","Set dawn on the picture wall",None,0},{"12","Set noon on the picture wall",None,1},
        {"18","Set sunset on the picture wall",None,2},{"00","Set midnight on the picture wall",None,3},

        {"LIFT","Toggle lift power",Power},{"STEP","Change stair length",Stairs},
        {"ACK","Mark alerts as read",Ack},{"GRID","Open power distribution",Grid},
        {"TOP","Toggle ceiling fill",Ceiling},{"FILL","Start or pause filling",Fill},
        {"OPEN","Toggle door hold",Release},{"IRIS","Stage or recall Iris",Crew},
        {"40","Pump capacity  /  40%",PumpLow},{"100","Pump capacity  /  100%",PumpNormal},
        {"150","Pump capacity  /  150%",PumpHigh},{"H2O","View water treatment",SeeWater},
        {"-30","Move time back half an hour",None,10},{"+30","Advance time half an hour",None,11},
        {"AUTO","Run or pause the wall clock",None,4},{"LUX","Link room light to the wall",None,7},

        {"CAM","Open camera selector",Cameras},{"FLOW","Open flow controls",Flow},
        {"SYS","Open plant controls",Plant},{"WALL","Open Panorama",Panorama},
        {"ALL","Select all rooms",AllRooms},{"LINK","Balance rooms",Link},
        {"OUT","Toggle drainage",Drain},{"END","End drill and drain",Recover},
        {"DARK","Greenhouse  /  night",Night},{"SYNC","Greenhouse  /  wall clock",Cycle},
        {"DAY","Greenhouse  /  day",Day},{"LEAF","View greenhouse",SeeGarden},
        {"ART","Change landscape",None,5},{"LIVE","Toggle exterior view",None,13},
        {"NEXT","Next exterior angle",None,14},{"PLAY","Toggle background motion",None,6}
    }};
}();

struct DeskState {
    int hover=-1,pressed=-1;
    double until=0;
    void Clear() { *this=DeskState{}; }
    void Move(int x,int y) {
        if (hover<0) hover=0;
        else hover=((hover/16+y+3)%3)*16+(hover%16+x+16)%16;
    }
    bool Down(int key,double time) const { return pressed==key && time<until; }
};

// One shared canvas for all physical surfaces. The camera, game
// state and input continue to belong to the active district.
class DeskDisplays {
public:
    ~DeskDisplays();
    void NextReport() {
        report_=static_cast<BridgeReports::Page>((static_cast<int>(report_)+1)%BridgeReports::pages);
        lastUpdate_=-1.;
    }
    void Draw(const pixie::View& view,const District& d,const DeskState& controls,bool visible,
              bool showBridge,const pxMat4& transform,const BridgeWatch& watch,
              std::span<const CdcScreenBinding> faces);
private:
    void Initialize();
    void Paint(pixie::ScreenCanvas& screen,const District& d,const DeskState& controls) const;
    GLuint instances_=0;
    pixie::RenderTarget atlas_;
    pixie::GlVertexArray vao_;
    pixie::ShaderProgram program_;
    pixie::ShapeRenderer shapes_;
    pixie::PathRenderer paths_;
    pixie::SpriteRenderer sprites_;
    pixie::TextRenderer text_;
    pixie::Fonts fonts_{text_};
    pixie::SpriteImages images_;
    double lastUpdate_=-1;
    int previousHover_=-2,previousPress_=-2;
    bool focused_=false,bridge_=false,watchPowered_=false;
    bridge::Repeaters::Mask painted_{};
    BridgeWatch::Mask watchPainted_{};
    std::uint64_t watchVersion_=0;
    std::uint64_t displayVersion_=0, logVersion_=0;
    BridgeReports::Page report_=BridgeReports::Page::Overview;
};

} // namespace titan::crew
