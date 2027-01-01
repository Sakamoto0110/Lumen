#pragma once

#include "CrewDesk.hpp"
#include "ElectricalFace.hpp"
#include "BridgeConsoleFace.hpp"

#include <array>
#include <cmath>
#include <format>
#include <string_view>
#include <variant>

namespace titan::crew {

class Terminal {
    using Key=pixie::Key;
    using Action=Switchboard::Action;
    enum class Page { Closed, Panorama, Habitat, Desk, Electrical, Services, Picker };
    static constexpr double width=1160, height=650;
    static constexpr std::array<HitBox,12> panorama{{
        {245,522,111,48},{362,522,111,48},{479,522,111,48},{596,522,111,48},
        {245,579,228,43},{479,579,228,43},{722,522,224,48},{722,579,224,43},
        {962,522,169,48},{962,579,169,43},{28,583,49,39},{158,583,49,39}
    }};
    static constexpr std::array<Key,15> keys{
        Key::Num1,Key::Num2,Key::Num3,Key::Num4,Key::Num5,Key::Num6,Key::M,Key::L,
        Key::F2,Key::Escape,Key::Left,Key::Right,Key::Tab,Key::Num7,Key::Num8};
    static constexpr std::array<HitBox,3> header{{
        {604,466,166,29},{782,466,165,29},{962,466,169,29}
    }};
    static constexpr std::array<int,4> hours{6,12,18,0};

public:
    bool Open() const { return page_!=Page::Closed; }
    const DeskState& Keys() const { return desk_; }
    const BridgeWatch& Watch() const { return watch_; }
    bool Modular(const CdcView& view) const {
        return watch_.Active() && view.District().Enabled() && view.District().Grid().installed &&
               !view.Screens().empty();
    }
    std::string_view Name() const {
        if (page_==Page::Picker) return "Pages";
        if (page_==Page::Services)
            return services_.Current()==BridgeConsole::Face::Diagnostics ? "Diagnostics" : "Bridge";
        if (page_==Page::Desk) return "Desk";
        if (page_==Page::Electrical) return "Electrical";
        if (page_==Page::Panorama) return "Panorama";
        if (page_==Page::Habitat) return board_.Name();
        return "Closed";
    }

    // Consume both edges of modal changes. Closing a terminal must not also
    // use the desk, point the character or open the graphics menu.
    bool Update(const pixie::Input& input,CdcView& view,pixie::FramebufferSize size,
                bool enabled,bool focus,double dt) {
        auto& district=view.District();
        view.FrameServiceDesk(Modular(view));
        watch_.Sample(district);
        watch_.Advance(dt);
        if (!enabled || !focus || !view.Seated() || view.AtSecondSeat() || view.FreeCameraActive())
            watch_.Blur();
        pressed_=std::max(0.,pressed_-dt);
        if (!enabled || !district.Enabled() || view.AtSecondSeat()) {
            const bool was=Open();
            Close(district);
            return was;
        }
        if (!focus) {
            hover_=-1;
            board_.Hover(Action::None);
            electrical_.Blur();
            services_.Blur();
            desk_.Clear();
            district.Systems().CancelArm();
            return Open();
        }
        const auto feet=view.CharacterFeet();
        const auto post=view.Seated()?bridge::main:district.BridgePost(feet);
        if (page_==Page::Picker) {
            if (!view.Seated() || !district.Displays().Online(bridge::main,district.Grid())) Close(district);
            else ChooseWatchPage(input,size,district);
            return true;
        }
        if (!Open()) {
            const bool bridgeArea=view.Seated() || district.Locate(feet)==Location::Bridge;
            if (bridgeArea && (input.WasPressed(Key::Enter) || input.WasPressed(Key::KeypadEnter))) {
                OpenServices(district,post);
                return true;
            }
            if (view.Seated()) {
                if (input.WasPressed(Key::X) && district.Grid().installed && !view.Screens().empty()) {
                    watch_.Toggle();
                    view.FrameServiceDesk(Modular(view));
                    return true;
                }
                if (input.WasPressed(Key::F5)) { Change(Page::Electrical,district); return true; }
                if (Modular(view)) return WatchControls(input,view,size);
                return Touch(input,view,size);
            }
        }
        if (input.WasPressed(Key::F5)) {
            Change(page_==Page::Electrical?Page::Closed:Page::Electrical,district);
            return true;
        }
        if (!view.Seated() && input.WasPressed(Key::Q) && district.Console(feet)==District::Station::HabitatDesk) {
            Change(page_==Page::Desk?Page::Closed:Page::Desk,district);
            return true;
        }
        if (!Open()) {
            const bool remote=input.WasPressed(Key::F7);
            const bool use=input.WasPressed(Key::E);
            const auto console=district.Console(feet);
            if (use && (console==District::Station::Engineer || console==District::Station::Power)) {
                Change(Page::Electrical,district);
                return true;
            }
            if (use && !view.CanSit() && post!=bridge::none) {
                if (!district.Grid().DisplaysOn()) Change(Page::Electrical,district);
                else {
                    if (!district.Displays().Awake(post)) district.Displays().Toggle(post);
                    OpenServices(district,post);
                }
                return true;
            }
            if ((remote && district.Locate(feet)==Location::Commons) || (use && console==District::Station::Outlook)) {
                Change(Page::Panorama,district);
                return true;
            }
            if (remote || (use && console!=District::Station::None)) {
                Change(Page::Habitat,district);
                if (use) board_.Visit(district,console);
                return true;
            }
            return false;
        }
        if (input.WasPressed(Key::Escape) || input.WasPressed(Key::F7) || input.WasPressed(Key::E)) {
            Close(district);
            return true;
        }
        if (input.WasPressed(Key::Tab)) {
            Change(page_==Page::Habitat?Page::Panorama:Page::Habitat,district);
            return true;
        }
        if (page_==Page::Desk) {
            Operate(input,size,district,feet);
            return true;
        }
        const PanelLayout layout({double(size.width),double(size.height)},width,height);
        if (page_==Page::Services) {
            services_.Advance(dt);
            const auto result=services_.Read(input,layout,district);
            if (result==BridgeConsole::Result::Close) Close(district);
            if (result==BridgeConsole::Result::Habitat) Change(Page::Habitat,district);
            if (result==BridgeConsole::Result::Power) OpenPower(district,services_.Target());
            return true;
        }
        if (page_==Page::Electrical) {
            if (input.WasPressed(Key::B)) { OpenServices(district,post); return true; }
            electrical_.Advance(dt);
            const auto next=electrical_.Read(input,layout,district);
            if (next==ElectricalStation::Result::Habitat) Change(Page::Habitat,district);
            if (next==ElectricalStation::Result::History) OpenServices(district,post,BridgeConsole::Face::Diagnostics);
            if (next==ElectricalStation::Result::Close) Close(district);
            return true;
        }
        for (const auto& event:input.Events()) {
            if (page_==Page::Habitat) {
                Action id=Action::None;
                if (const auto* move=std::get_if<pixie::MouseMoveEvent>(&event)) {
                    board_.Hover(board_.Pick(layout.Local(move->position)));
                } else if (const auto* button=std::get_if<pixie::MouseButtonEvent>(&event);
                         button && button->button==pixie::MouseButton::Left && button->Pressed()) {
                    if (hidden_) hidden_=false;
                    else id=board_.Pick(layout.Local(button->position));
                } else if (const auto* key=std::get_if<pixie::KeyEvent>(&event); key && key->Pressed())
                    id=board_.Shortcut(key->key);
                if (id==Action::Grid) { Change(Page::Electrical,district); break; }
                if (id==Action::Exit) { Close(district); break; }
                if (id==Action::Panorama) { Change(Page::Panorama,district); break; }
                if (id==Action::Hide) hidden_=!hidden_;
                else if (id!=Action::None) {
                    board_.Use(id,district,feet);
                    if (!board_.Watching()) hidden_=false;
                }
                continue;
            }
            if (const auto* move=std::get_if<pixie::MouseMoveEvent>(&event)) {
                hover_=Pick(layout.Local(move->position));
            } else if (const auto* button=std::get_if<pixie::MouseButtonEvent>(&event);
                       button && button->button==pixie::MouseButton::Left && button->Pressed()) {
                hover_=Pick(layout.Local(button->position));
                if (hidden_) hidden_=false;
                else if (hover_>=0) Press(hover_,district);
            } else if (const auto* key=std::get_if<pixie::KeyEvent>(&event); key && key->Pressed()) {
                for (std::size_t i=0;i<keys.size();++i) {
                    if (key->key==keys[i]) { Press(static_cast<int>(i),district); break; }
                }
            }
            if (page_!=Page::Panorama) break;
        }
        return true;
    }

    void Draw(pixie::ScreenCanvas& screen,const District& district) const {
        if (hidden_ || !Open()) return;
        const Panel p(screen,width,height);
        if (page_==Page::Picker) {
            screen.Rect({0,0},screen.Size(),{3,8,12,152});
            BridgeWatchFace::Picker(p,district,watch_);
            return;
        }
        if (page_==Page::Services) {
            screen.Rect({0,0},screen.Size(),{3,8,12,150});
            services_.Paint(p,district);
            return;
        }
        if (page_==Page::Electrical) {
            screen.Rect({0,0},screen.Size(),{3,8,12,145});
            electrical_.Paint(p,district.Grid(),district.GridControls());
            return;
        }
        if (page_==Page::Desk) {
            DeskHelp(p,district);
            return;
        }
        if (page_==Page::Habitat) {
            board_.Draw(p,district);
            return;
        }
        const auto& clock=district.Outlook();
        const int minute=static_cast<int>(std::floor(clock.Hour()*60+.00001))%1440;
        p.Box(0,456,width,194,{7,17,29,239});
        p.Box(0,456,width,3,Panel::mint);
        p.Box(25,502,width-50,1,Panel::line);
        p.Box(224,519,1,103,Panel::line);
        p.Text("00    /    PANORAMA",27,481,16,Panel::mint);
        p.Text(clock.Landscape(),246,481,20);
        const auto status=clock.Cycling() ? "Auto    /    24 min" : "Fixed time";
        p.Text(status,579,481,15,Panel::muted,1);
        const std::array<std::string_view,3> actions{clock.Live()?"7   Landscape":"7   Exterior","8   Angle","Tab   Habitat"};
        for (std::size_t j=0;j<header.size();++j) {
            const auto& r=header[j];
            const int key=j==2?12:13+static_cast<int>(j);
            const bool on=clock.Live() && j==1;
            p.Box(r.x,r.y,r.w,r.h,hover_==key?Panel::line:on?pxColorRgba{31,65,74}:Panel::well);
            p.Text(actions[j],r.x+r.w*.5,481,15,Panel::mint,.5);
        }
        p.Text(std::format("{:02}:{:02}",minute/60,minute%60),117,546,46,Panel::paper,.5);
        p.Text("30 min",117,602,15,Panel::muted,.5);
        const std::array<std::string_view,12> captions{
            "1   Dawn","2   Day","3   Dusk","4   Night",
            clock.Cycling()?"5   Hold time":"5   Auto cycle",
            clock.Live()?"6   Back to scene":clock.Lake()?"6   Show orbit":"6   Show lake",
            clock.Moving()?"M   Motion on":"M   Motion off",
            clock.Linked()?"L   Room synced":"L   Room independent",
            "F2   Hide","Esc   Return","−","+"};
        for (int i=0;i<static_cast<int>(panorama.size());++i) {
            const auto r=panorama[i];
            const bool down=touch_==i && pressed_>0;
            const bool preset=i<4 && !clock.Cycling() && std::abs(clock.Target()-hours[i])<.001;
            const bool on=preset || (i==4 && clock.Cycling()) || (i==6 && clock.Moving()) || (i==7 && clock.Linked());
            const auto ink=i==0 || i==2 ? Panel::amber : i==1 ? Panel::paper : i==3 ? Panel::cyan : Panel::mint;
            p.Box(r.x,r.y,r.w,r.h,hover_==i?Panel::paper:Panel::line);
            p.Box(r.x+1,r.y+1,r.w-2,r.h-2,down?Panel::line:on?pxColorRgba{31,65,74}:Panel::well);
            if (i<4 || on) p.Box(r.x+1,r.y+r.h-4,r.w-2,3,on || i<4 ? ink : Panel::line);
            p.Text(captions[i],r.x+r.w*.5,r.y+r.h*.5+(down?2:0),i>9?23:16,
                   on || i<4 ? ink : Panel::paper,.5);
        }
    }
private:
    void OpenServices(District& d,std::size_t post,BridgeConsole::Face face=BridgeConsole::Face::Directory) {
        Change(Page::Services,d);
        services_.Start(face,post);
    }
    void OpenPower(District& d,ElectricalStation::Part part) {
        Change(Page::Electrical,d);
        electrical_.Press(part,d.Grid(),d.GridControls());
    }
    bool Touch(const pixie::Input& input,CdcView& view,pixie::FramebufferSize size) {
        auto& d=view.District();
        if (!d.Displays().Online(bridge::main,d.Grid())) return false;
        for (const auto& event:input.Events()) {
            const auto* button=std::get_if<pixie::MouseButtonEvent>(&event);
            if (!button || button->button!=pixie::MouseButton::Left || !button->Pressed()) continue;
            const auto cursor=view.Exploring()?pxPoint{size.width*.5,size.height*.5}:button->position;
            const auto ray=view.Ray(cursor);
            if (!ray) continue;
            using B=BridgeReports;
            using S=ElectricalStation;
            switch (B::Pick(view.ConsoleTransform(),*ray)) {
            case B::Digest: OpenServices(d,bridge::main); break;
            case B::Storage: OpenPower(d,S::StorageA); break;
            case B::Heat: case B::Output: OpenPower(d,S::Core); break;
            case B::Port: case B::Starboard: case B::PlantLamps:
                OpenServices(d,bridge::main,BridgeConsole::Face::Diagnostics);
                break;
            case B::CrewLamps: Change(Page::Habitat,d); break;
            default: continue;
            }
            return true;
        }
        return false;
    }
    void Change(Page page,District& district) {
        if (page!=Page::Picker) watch_.Blur();
        if (page_==Page::Habitat || page_==Page::Desk) {
            board_.Stop(district);
            canResume_=page==Page::Panorama;
        }
        if (page==Page::Closed) canResume_=false;
        page_=page;
        district.Preview(page_==Page::Panorama);
        district.Desk(page_==Page::Desk);
        desk_.Clear();
        if (page_==Page::Desk) board_.Start(district,false);
        if (page_==Page::Electrical) electrical_.Start();
        if (page_==Page::Habitat) board_.Start(district,canResume_);
        hover_=touch_=-1;
        hidden_=false;
    }
    void Close(District& district) { if (Open()) Change(Page::Closed,district); }
    int Pick(pxPoint p) const {
        for(std::size_t j=0;j<header.size();++j)
            if(header[j].Contains(p))return j==2?12:13+static_cast<int>(j);
        for (int i=0;i<static_cast<int>(panorama.size());++i)
            if (panorama[i].Contains(p)) return i;
        return -1;
    }
    void Press(int i,District& district) {
        touch_=i;
        pressed_=.14;
        auto& clock=district.Outlook();
        if (i<4) clock.SetHour(hours[i]);
        else if (i==4) clock.ToggleCycle();
        else if (i==5) clock.ToggleScene();
        else if (i==6) clock.ToggleMovement();
        else if (i==7) clock.ToggleLights();
        else if (i==8) hidden_=!hidden_;
        else if (i==9) Close(district);
        else if (i==10 || i==11) clock.Shift(i==10?-1:1);
        else if (i==12) Change(Page::Habitat,district);
        else if (i==13) clock.ToggleExterior();
        else if (i==14) clock.NextAngle();
    }
    void Operate(const pixie::Input& input,pixie::FramebufferSize size,District& d,pxVec3 feet);
    void DeskHelp(const Panel& p,const District& d) const;
    bool WatchControls(const pixie::Input& input,CdcView& view,pixie::FramebufferSize size);
    void ChooseWatchPage(const pixie::Input& input,pixie::FramebufferSize size,District& d);
    BridgeWatch watch_;
    DeskState desk_;
    Switchboard board_;
    ElectricalStation electrical_;
    BridgeConsole services_;
    Page page_=Page::Closed;
    int hover_=-1,touch_=-1;
    bool hidden_=false,canResume_=false;
    double pressed_=0;
};

} // namespace titan::crew
