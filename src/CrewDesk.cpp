#include "CrewTerminal.hpp"

#include "CdcModelBindings.hpp"
#include "GraphicsState.hpp"

#include <cmath>
#include <format>
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>

namespace titan::crew {
namespace {
using Color=pxColorRgba;
using A=Switchboard::Action;
constexpr std::array<Color,4> bankInk{{Panel::amber,Panel::cyan,Panel::mint,{231,173,242}}};
constexpr std::array<std::string_view,4> bankTitle{"Deck","Flood drill","Life support","Panorama"};
constexpr int textureW=bridge::Repeaters::atlasWidth,textureH=bridge::Repeaters::atlasHeight;
constexpr double base=DeskLayout::floor;
constexpr Color enamel{12,24,39},slate{32,55,75},dim{136,162,182},white{237,247,255};
}

bool DeskKey::Lit(const District& d) const {
    const auto& h=d.Systems();
    if (h.LampTest()) return true;
    const auto& sky=d.Outlook();
    if (panorama>=0) {
        switch (panorama) {
        case 0: case 1: case 2: case 3:
            return !sky.Cycling() && std::abs(std::remainder(sky.Target()-6.*(1+panorama),24.))<.01;
        case 4:return sky.Cycling();
        case 5:return !sky.Live();
        case 6:return sky.Moving();
        case 7:return sky.Linked();
        case 13:return sky.Live();
        default:return false;
        }
    }
    using enum Switchboard::Action;
    if (action>=Lounge && action<=AllRooms) return int(h.Inlet())==action-Lounge;
    if (action>=FanSlow && action<=FanFast) return d.FanSetting()==action-FanSlow;
    if (action>=PumpLow && action<=PumpHigh) return h.PumpSetting()==action-PumpLow;
    if (action>=Night && action<=Day) return d.GardenSetting()==action-Night;
    switch(action) {
    case Bright:return h.Lighting()==LightingMode::Normal;
    case Dim:return h.Lighting()==LightingMode::Quiet;
    case Reserve:return h.Lighting()==LightingMode::Emergency;
    case Power:return d.LiftPowered();
    case Grid:return ElectricalStation::Warning(d.Grid());
    case Stairs:return h.FullStairs();
    case Ack:return h.Unread(d.SupplyOn());
    case Ceiling:return h.ToCeiling();
    case Fill:return h.Filling() || (h.Armed()>0 && std::fmod(h.Armed(),.62)<.38);
    case Release:return h.Held(h.Inlet());
    case Crew:return d.Crew().Active();
    case Link:return h.Linked();
    case Drain:return h.Pumping();
    case Recover:return h.Recovery();
    default:return false;
    }
}

void Terminal::Operate(const pixie::Input& input,pixie::FramebufferSize size,District& d,pxVec3 feet) {
    for (const auto& event:input.Events()) {
        bool press=false;
        if (const auto* move=std::get_if<pixie::MouseMoveEvent>(&event)) {
            desk_.hover=DeskLayout::Pick(size,move->position);
        } else if (const auto* button=std::get_if<pixie::MouseButtonEvent>(&event);
                   button && button->button==pixie::MouseButton::Left && button->Pressed()) {
            desk_.hover=DeskLayout::Pick(size,button->position);
            press=true;
        } else if (const auto* key=std::get_if<pixie::KeyEvent>(&event);key && key->Pressed()) {
            switch(key->key) {
            case Key::F2:hidden_=!hidden_;break;
            case Key::Left:desk_.Move(-1,0);break;
            case Key::Right:desk_.Move(1,0);break;
            case Key::Up:desk_.Move(0,-1);break;
            case Key::Down:desk_.Move(0,1);break;
            case Key::Enter:case Key::KeypadEnter:press=true;break;
            default:break;
            }
        }
        if (!press || desk_.hover<0) continue;
        const auto& key=deskKeys[desk_.hover];
        desk_.pressed=desk_.hover;
        desk_.until=d.Systems().Time()+.148;
        if (key.panorama>=0) {
            Press(key.panorama,d);
            continue;
        }
        const auto id=key.action;
        if (id==A::Grid) { Change(Page::Electrical,d); return; }
        if (id==A::Panorama) { Change(Page::Panorama,d); return; }
        if (id<=A::Plant || id>=A::SeeAir) {
            Change(Page::Habitat,d);
            if (id>=A::SeeAir) board_.Use(A::Plant,d,feet);
            board_.Use(id,d,feet);
            return;
        }
        board_.Direct(id,d,feet);
    }
}

bool Terminal::WatchControls(const pixie::Input& input,CdcView& view,pixie::FramebufferSize size) {
    using W=BridgeWatch;
    using Button=pixie::MouseButton;
    auto& d=view.District();
    if (view.RailMoving() || !d.Displays().Online(bridge::main,d.Grid()) ||
        (!view.Exploring() && input.IsDown(Button::Right))) {
        watch_.Blur();
        return false;
    }
    watch_.AtBay(view.RailStop());
    const auto mount=view.ConsoleTransform();
    const auto planes=W::Geometry(mount,view.Screens());
    const auto pick=[&](pxPoint p) {
        const auto ray=view.Ray(view.Exploring()?pxPoint{size.width*.5,size.height*.5}:p);
        return ray?watch_.Pick(planes,mount,*ray):W::Hit{};
    };
    const auto apply=[&](W::Hit target) {
        const auto result=watch_.Press(target);
        if (target.action==W::Setting) W::keys.at(target.key).Use(d,board_,view.CharacterFeet());
        switch (result.where) {
        case W::Destination::Electrical: OpenPower(d,result.part); break;
        case W::Destination::Diagnostics: OpenServices(d,bridge::main,BridgeConsole::Face::Diagnostics); break;
        case W::Destination::Directory: OpenServices(d,bridge::main); break;
        case W::Destination::Habitat:
            Change(Page::Habitat,d);
            board_.Use(result.page,d,view.CharacterFeet());
            break;
        case W::Destination::Picker: Change(Page::Picker,d); break;
        default: break;
        }
        return true;
    };
    const auto over=pick(input.Cursor());
    watch_.HoverAt(over);
    const auto selected=over.slot<W::Slots?over.slot:watch_.Focus();
    if (input.WasPressed(Key::Escape) && watch_.Enlarged()!=W::Slots)
        return apply({W::Home,watch_.Enlarged()});
    if (input.WasPressed(Key::Z)) return apply({W::Index,selected});
    if (input.WasPressed(Key::Q)) {
        const bool back=input.IsDown(Key::LeftShift) || input.IsDown(Key::RightShift);
        return apply({back?W::Previous:W::Next,selected});
    }
    const bool ctrl=input.IsDown(Key::LeftControl) || input.IsDown(Key::RightControl);
    bool consumed=false;
    for (const auto& event:input.Events()) {
        if (const auto* wheel=std::get_if<pixie::MouseScrollEvent>(&event)) {
            if (!ctrl && !pixie::HasModifier(wheel->modifiers,pixie::InputModifiers::Control)) {
                // Crossing a bezel mid-gesture must not suddenly zoom the camera.
                watch_.Scroll(pick(wheel->position),wheel->offset.y);
                consumed=true;
            }
        } else if (const auto* button=std::get_if<pixie::MouseButtonEvent>(&event); button && button->Pressed()) {
            const auto hit=pick(button->position);
            if (button->button==Button::Left && hit.slot<W::Slots &&
                (pixie::HasModifier(button->modifiers,pixie::InputModifiers::Shift) ||
                 input.IsDown(Key::LeftShift) || input.IsDown(Key::RightShift))) {
                OpenPower(d,W::Source(watch_.On(hit.slot)).part);
                return true;
            }
            if (button->button==Button::Middle && hit.slot<W::Slots) return apply({W::Index,hit.slot});
            if (button->button==Button::Middle && hit.action==W::Setting) {
                OpenPower(d,W::keys.at(hit.key).part);
                return true;
            }
            if (button->button==Button::Left && hit.action!=W::None) return apply(hit);
        }
    }
    return consumed;
}

void Terminal::ChooseWatchPage(const pixie::Input& input,pixie::FramebufferSize size,District& d) {
    using W=BridgeWatch;
    const PanelLayout layout({double(size.width),double(size.height)},width,height);
    for (const auto& event:input.Events()) {
        int pick=-1;
        if (const auto* move=std::get_if<pixie::MouseMoveEvent>(&event)) {
            watch_.Highlight(W::OptionAt(layout.Local(move->position)));
        } else if (const auto* click=std::get_if<pixie::MouseButtonEvent>(&event);
                   click && click->button==pixie::MouseButton::Left && click->Pressed()) {
            pick=W::OptionAt(layout.Local(click->position));
        } else if (const auto* key=std::get_if<pixie::KeyEvent>(&event); key && key->Pressed()) {
            int pos=watch_.Highlight();
            if (pos<0 || pos>=W::firstSlot) pos=watch_.On(watch_.Focus());
            switch (key->key) {
            case Key::Escape: case Key::E: case Key::Z: pick=W::exit; break;
            case Key::Tab: {
                const bool back=input.IsDown(Key::LeftShift) || input.IsDown(Key::RightShift) ||
                                pixie::HasModifier(key->modifiers,pixie::InputModifiers::Shift);
                pick=W::firstSlot+(watch_.Focus()+W::Slots+(back?-1:1))%W::Slots;
                break;
            }
            case Key::Enter: case Key::KeypadEnter: pick=pos; break;
            case Key::Left:  watch_.Highlight((pos+W::exit)%(W::exit+1)); break;
            case Key::Right: watch_.Highlight((pos+1)%(W::exit+1)); break;
            case Key::Up: watch_.Highlight(pos<4?W::exit:pos>=W::Pages?8+(pos-W::Pages)%4:pos-4); break;
            case Key::Down: watch_.Highlight(pos==W::exit?0:pos>=W::Pages?W::exit:pos+4); break;
            default: break;
            }
        }
        if (watch_.Choose(pick)) { Close(d); break; }
    }
}

void Terminal::DeskHelp(const Panel& p,const District& d) const {
    std::string message="Choose a key with the mouse or arrows";
    Color color=Panel::mint;
    if (desk_.hover>=0) {
        const int bank=desk_.hover%16/4;
        const auto& key=deskKeys[desk_.hover];
        const auto& h=d.Systems();
        auto description=key.description;
        if (key.action==A::Fill && h.Filling()) description="Pause filling";
        if (key.action==A::Release && h.Held(h.Inlet())) description="Release door hold";
        if (key.action==A::Release && !h.Held(h.Inlet())) description="Hold door open";
        const bool named=key.action==A::Release || key.action==A::Fill;
        message=std::format("{}   /   {}{}",bankTitle[bank],description,
                            named?std::format("   /   {}",Habitat::names[h.Inlet()]):"");
        color=bankInk[bank];
    }
    if (const auto note=board_.Notice(d);!note.empty()) {
        message=note;
        color=Panel::amber;
    } else if (d.Systems().Armed()>0) {
        const auto& h=d.Systems();
        message=std::format("Confirm FILL   /   {}   /   {:.2f} m      {:.1f} s",
                            Habitat::names[h.Inlet()],h.Target(h.Inlet()),h.Armed());
        color=Panel::amber;
    }
    const double y=(p.canvas.Size().y-p.origin.y)/p.scale-50.;
    p.Box(66,y,1028,38,{8,17,27,242});
    p.Box(66,y,3,38,color);
    p.Text(message,84,y+18,16,color);
    p.Text("Enter   Select      F2   Hints      Tab   Panel      Q   Leave",1076,y+18,15,Panel::paper,1.);
}

namespace {
struct Surface {
    glm::vec3 center,right,up;
    glm::vec4 rect;
};

constexpr auto vertex=R"glsl(
#version 450 core
layout(location=0) uniform mat4 vp;
layout(location=0) in vec3 center;
layout(location=1) in vec3 right;
layout(location=2) in vec3 up;
layout(location=3) in vec4 rect;
out vec2 uv;
void main() {
    vec2 q=vec2(gl_VertexID>>1,gl_VertexID&1);
    vec3 world=center+(2.*q.x-1.)*right+(1.-2.*q.y)*up;
    gl_Position=vp*vec4(world,1.);
    uv=vec2(14.)+rect.xy+q*rect.zw;
}
)glsl";

constexpr auto fragment=R"glsl(
#version 450 core
layout(binding=0) uniform sampler2D sheet;
layout(location=4) uniform float brightness;
in vec2 uv;
out vec4 pixel;
void main() {
    vec2 st=uv/vec2(textureSize(sheet,0));
    pixel=vec4(texture(sheet,vec2(st.x,1.-st.y)).rgb*brightness,1.);
}
)glsl";

constexpr int maxSurfaces=3+14+4+5*DeskLayout::count;
static_assert(maxSurfaces>=bridge::glass.size()+BridgeReports::Count+BridgeWatch::Faces+
                         4*(BridgeWatch::Faces-BridgeWatch::KeyPrev)+5);

bool InSight(const pixie::View& view) {
    const auto eye=pxVec3(glm::inverse(view.ViewMatrix())[3]);
    if (eye.x>DeskLayout::origin+.22 || glm::distance(eye,pxVec3(35.24,5.55,0))>14.) return false;
    const auto p=view.ViewProjection()*pxVec4(35.24,5.55,0,1);
    const auto clip=view.ViewProjection();
    for (int axis=0;axis<3;++axis) for (const double sign:{-1.,1.}) {
        // A box enclosing the keys and all three displays.
        const auto extent=[&](int j){return std::abs(sign*clip[j][axis]-clip[j].w);};
        if (sign*p[axis]-p.w>.685*extent(0)+.68*extent(1)+1.64*extent(2)) return false;
    }
    return true;
}
}

DeskDisplays::~DeskDisplays() {
    if (instances_) glDeleteBuffers(1,&instances_);
    atlas_.Destroy();
    vao_.Destroy();
    program_.Destroy();
    fonts_.ReleaseAll();
    images_.ReleaseAll();
    text_.Destroy();
    paths_.Destroy();
    sprites_.Destroy();
    shapes_.Destroy();
}

void DeskDisplays::Initialize() {
    vao_.Create();
    fonts_.SetFolder(ProjectAsset("fonts/inter-regular.ttf").parent_path().parent_path());
    if (!vao_.Id() || !program_.Create("Crew instruments",vertex,fragment) ||
        !shapes_.Create() || !paths_.Create() || !sprites_.Create() ||
        !atlas_.Create({textureW,textureH})) throw std::runtime_error("Cannot create physical desk instruments");
    glCreateBuffers(1,&instances_);
    glNamedBufferData(instances_,maxSurfaces*sizeof(Surface),nullptr,GL_STREAM_DRAW);
    const auto array=vao_.Id();
    glVertexArrayVertexBuffer(array,0,instances_,0,sizeof(Surface));
    constexpr std::array offsets{offsetof(Surface,center),offsetof(Surface,right),offsetof(Surface,up),offsetof(Surface,rect)};
    for (unsigned i=0;i<offsets.size();++i) {
        glEnableVertexArrayAttrib(array,i);
        glVertexArrayAttribFormat(array,i,i==3?4:3,GL_FLOAT,GL_FALSE,static_cast<GLuint>(offsets[i]));
        glVertexArrayAttribBinding(array,i,0);
    }
    glVertexArrayBindingDivisor(array,0,1);
}

void DeskDisplays::Draw(const pixie::View& view,const District& d,const DeskState& controls,bool visible,
                        bool showBridge,const pxMat4& transform,const BridgeWatch& watch,
                        std::span<const CdcScreenBinding> faces) {
    const bool desk=visible && InSight(view);
    std::array<Surface,maxSurfaces> panels;
    int count=0;
    const auto add=[&](glm::vec3 center,glm::vec3 u,glm::vec3 v,glm::vec4 box) {
        panels[count++]={center,u,v,box};
    };
    // The two rooms are farther apart than the viewing range. Switch the
    // contents of the existing sheet instead of allocating more targets.
    bridge::Repeaters::Mask requested;
    BridgeWatch::Mask watchVisible;
    const bool modular=watch.Active() && !faces.empty();
    const bool online=modular && d.Displays().Online(bridge::main,d.Grid());
    if (!desk && showBridge && d.Grid().installed) {
        const auto eye=pxVec3(glm::inverse(view.ViewMatrix())[3]);
        const auto clip=view.ViewProjection();
        requested=bridge::Repeaters::Visible(d,eye,clip,transform);
        if (modular) {
            const auto planes=BridgeWatch::Geometry(transform,faces);
            bool drawPad=false;
            for (int i=0;i<BridgeWatch::Faces;++i) {
                const auto& pane=planes[i];
                if (!online && i<BridgeWatch::KeyPrev) continue;
                if (!BridgeReports::Visible(pane,eye,clip)) continue;
                drawPad|=i>=BridgeWatch::FirstPreset;
                const auto& r=BridgeWatch::glass[i];
                const glm::vec3 u(pane.right),v(pane.up);
                glm::vec3 center(pane.center);
                if (i>=BridgeWatch::KeyPrev) {
                    const bool pressed=i>=BridgeWatch::FirstPreset ? i-BridgeWatch::FirstPreset==watch.HeldPreset() :
                        i>=BridgeWatch::FirstSwitch ? i-BridgeWatch::FirstSwitch==watch.HeldKey() :
                        BridgeWatch::caps[i-BridgeWatch::KeyPrev]==watch.Held();
                    const auto normal=glm::normalize(glm::cross(u,v));
                    if (pressed) center-=.013f*normal;
                    const auto lip=(pressed?.011f:.0175f)*normal;
                    for (const float side:{-1.f,1.f}) {
                        add(center-lip+side*u,lip,v,{1698,2054,5,8});
                        add(center-lip+side*v,u,lip,{1698,2074,5,8});
                    }
                }
                watchVisible.set(i);
                add(center,u,v,{float(r.x),float(r.y),float(r.w),float(r.h)});
            }
            if (drawPad) {
                // Shared backing under the four moving caps. It only exists
                // with this insert, so the classic desk remains unobstructed.
                const auto& a=planes[BridgeWatch::FirstPreset];
                const auto& b=planes[BridgeWatch::Faces-1];
                const glm::vec3 u(glm::normalize(a.right)*.407),v(glm::normalize(a.up)*.071);
                const auto n=glm::normalize(glm::cross(u,v));
                const glm::vec3 center=glm::vec3((a.center+b.center)*.5)-n*.025f;
                constexpr auto r=BridgeWatch::pad;
                add(center,u,v,{float(r.x),float(r.y),float(r.w),float(r.h)});
                for (const float side:{-1.f,1.f}) {
                    add(center-n*.023f+side*u,n*.023f,v,{1698,2054,5,8});
                    add(center-n*.023f+side*v,u,n*.023f,{1698,2074,5,8});
                }
            }
        }
        for (const auto& pane:BridgeReports::Glasses(transform)) {
            if (!requested[pane.slot]) continue;
            const auto r=BridgeReports::panes[pane.slot];
            add(glm::vec3(pane.center),glm::vec3(pane.right),glm::vec3(pane.up),
                glm::vec4(float(r.x),float(r.y),float(r.w),float(r.h)));
        }
        for (std::size_t i=0;i<bridge::glass.size();++i) {
            if (!requested[bridge::Repeaters::detailed+i]) continue;
            const auto& r=bridge::glass[i];
            add(glm::vec3(r.center),glm::vec3(r.right),glm::vec3(r.up),
                glm::vec4(float(r.x),float(r.y),float(r.w),float(r.h)));
        }
    }
    const bool reports=count>0;
    if (!reports && !desk) return;
    RestoreGraphics restore;
    if (!instances_) Initialize();
    const double time=d.Systems().Time();
    const int press=time<controls.until?controls.pressed:-1;
    const bool changed=reports && ((requested & ~painted_).any() || (watchVisible & ~watchPainted_).any() ||
        watchVersion_!=watch.Revision() || watchPowered_!=online ||
        displayVersion_!=d.Displays().Revision() || logVersion_!=d.Log().Revision());
    if (changed || bridge_!=reports || lastUpdate_<0 || time<lastUpdate_ || time-lastUpdate_>=(reports?.24:.099) || previousHover_!=controls.hover ||
        press!=previousPress_ || focused_!=d.AtDesk()) {
        atlas_.Bind();
        glDisable(GL_SCISSOR_TEST);
        glViewport(0,0,textureW,textureH);
        pixie::ClearColor(.035f,.068f,.083f,1.f);
        const auto camera=pixie::ScreenCanvas::PixelCamera({textureW,textureH});
        pixie::ScreenCanvas canvas(camera,shapes_,paths_,sprites_,text_,images_,fonts_);
        painted_=requested;
        watchPainted_=watchVisible;
        watchVersion_=watch.Revision();
        watchPowered_=online;
        displayVersion_=d.Displays().Revision();
        logVersion_=d.Log().Revision();
        if (reports) {
            const Panel panel(canvas,textureW-28,textureH-28);
            bridge::Repeaters::Paint(panel,d,report_,requested,modular?&watch:nullptr);
            if (watchVisible.any()) BridgeWatchFace::Paint(panel,d,watch,watchVisible);
        } else Paint(canvas,d,controls);
        bridge_=reports;
        canvas.FlushLayer();
        restore.RestoreFramebuffer();
        previousHover_=controls.hover;
        previousPress_=press;
        focused_=d.AtDesk();
        lastUpdate_=time;
    }
    if (desk) {
        const glm::vec3 x{1,0,0},y{0,1,0},z{0,0,1};
        const float screenX=float(DeskLayout::origin+.212);
        add({screenX,5.66f,0},.734f*z,.346f*y,{500,0,1020,480});
        for (const int s:{-1,1}) {
            add({screenX,5.663f,1.206f*s},.339f*z,.345f*y,{s<0?0.f:1554.f,0,466,480});
            for (int j=0;j<7;++j) {
                const int lamp=s<0?6-j:7+j;
                add({35.459f,6.043f,s*(.923f+.092f*j)},.031f*z,.017f*y,{lamp*42.f+1403,841,34,14});
            }
        }
        for (int bank=0;bank<4;++bank) {
            const float center=(bank-1.5f)*.76f+(bank<2?-.032f:.032f);
            add({34.586f,5.052f,center},.36f*z,.055f*(x+.202f*y),{bank*498.f+13,865,482,64});
        }
        for (int key=0;key<DeskLayout::count;++key) {
            glm::vec3 top(DeskLayout::Cap(key));
            const bool down=key==press;
            if (down) top.y-=float(DeskLayout::travel);
            const float drop=down?.005f:.014f;
            add(top,.077f*z,.0685f*x,{(key%16)*126.f+4,507.f+(key/16)*112.f,118,104});
            for (float side:{-1.f,1.f}) {
                add(top-drop*y+side*.0685f*x,.077f*z,drop*y,{1230,841,30,14});
                add(top-drop*y+side*.077f*z,.0685f*x,drop*y,{1290,841,30,14});
            }
        }
    }
    glNamedBufferSubData(instances_,0,count*sizeof(Surface),panels.data());
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glUseProgram(program_.Id());
    const glm::mat4 vp(view.ViewProjection());
    glUniformMatrix4fv(0,1,GL_FALSE,glm::value_ptr(vp));
    glUniform1f(4,reports?static_cast<float>(bridge::Repeaters::Brightness(d)):1.f);
    glBindTextureUnit(0,atlas_.ColorTexture());
    glBindSampler(0,0);
    glBindVertexArray(vao_.Id());
    glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,count);
}

void DeskDisplays::Paint(pixie::ScreenCanvas& screen,const District& d,const DeskState& controls) const {
    const Panel p(screen,textureW-28,textureH-28);
    const auto& h=d.Systems();
    const auto& sky=d.Outlook();
    const bool testing=h.LampTest();
    const bool issue=h.Unread(d.SupplyOn());
    const bool pulse=std::fmod(h.Time(),1.32)<.84;
    const Color status=issue?Panel::amber:Panel::mint;

    // The tank and the four level bars use the very same gauge readings as
    // the Flow panel. Only the left instrument is scaled by a volume.
    const auto header=[&](int x,int width,std::string_view title,Color ink) {
        p.Box(x,0,width,480,enamel);
        p.Box(x,0,width,68,slate);
        p.Box(x,0,8,68,ink);
        p.Text(title,x+26,33,31,white);
        p.Dot(x+width-34,34,10,testing?white:ink);
    };
    header(0,466,"RESERVE",Panel::cyan);
    header(500,1020,"00    /    LEVELS   (m)",status);
    header(1554,466,"SERVICES",Panel::mint);

    const auto left=h.ReserveVolume()/Habitat::capacity;
    for (int i=0;i<36;++i) {
        const double angle=2.39+i*.132;
        const double x=std::cos(angle),y=std::sin(angle);
        p.Line(233+x*124,244+y*124,233+x*148,244+y*148,10.,
               i<left*36.?left<.25?Panel::coral:Panel::cyan:slate);
    }
    p.Text(std::format("{:.0f}",std::max(0.,h.ReserveVolume())),233,234,70,white,.5);
    p.Text("m³",233,297,36,dim,.5);
    const double rate=std::abs(h.Rate())<.05?0.:h.Rate();
    p.Text(rate>0?"TO DECK 00":rate<0?"FROM DECK 00":"NET FLOW",233,375,26,dim,.5);
    p.Text(std::format("{:.1f} m³/s",std::abs(rate)),233,432,45,rate>0?Panel::amber:Panel::mint,.5);

    const auto label=h.Armed()>0?"CONFIRM FILL":h.Recovery()?"RECOVERY":testing?"LAMP TEST":
                     h.Filling()?"FILLING":h.Pumping()?"DRAINING":h.Peak()>Habitat::wetThreshold?"WATER":"READY";
    p.Text(label,1441,33,30,h.Armed()>0?Panel::amber:status,1.);
    constexpr std::array rooms{"COMMONS","HALL","CABIN A","CABIN B"};
    for (int i=0;i<4;++i) {
        const double x=523.+i*246.;
        const auto cell=static_cast<Habitat::Cell>(i);
        const double level=h.Level(cell);
        const bool selected=h.Inlet()==cell || h.Inlet()==Habitat::All;
        const Color mark=selected?Panel::cyan:dim;
        p.Box(x,103,236,218,selected?Color{22,56,76}:Color{22,37,53});
        p.Box(x,103,236,5,selected?mark:slate);
        p.Text(rooms[i],x+118,144,30,mark,.5);
        p.Text(std::format("{:.2f}",level),x+118,216,57,white,.5);
        for (int j=0;j<16;++j)
            p.Box(x+15+j*13,274,10,23,(j+.25)*Habitat::ceiling/16.<level?
                  level>1.28?Panel::amber:Panel::cyan:Color{51,80,98});
    }
    p.Text(std::format("TARGET    {}   /   {:.2f} m",Habitat::names[h.Inlet()],h.Target(h.Inlet())),524,364,32,
           h.Armed()>0?Panel::amber:dim);
    p.Text(std::format("Iris    /    {}",d.Crew().Title()),1495,364,32,d.Crew().Active()?Panel::mint:dim,1.);
    p.Box(524,400,970,2,slate);
    const int minute=static_cast<int>(sky.Hour()*60)%1440;
    p.Text(std::format("Panorama      {:02}:{:02}     /     {}",minute/60,minute%60,sky.Landscape()),524,441,31,bankInk[3]);

    const auto reading=[&](int row,std::string_view title,std::string value,Color ink) {
        const int y=121+row*95;
        p.Text(title,1578,y,29,dim);
        p.Text(value,1994,y,36,ink,1.);
        if (row<3) p.Box(1576,y+47,416,2,slate);
    };
    reading(0,"LIFT",!d.SupplyOn()?"OFF":!h.ShaftDry()?"ISOLATED":d.Busy()?"MOVING":"ON",
            d.LiftPowered()?Panel::mint:Panel::coral);
    reading(1,"AIR",std::format("{:.0f} rpm",d.FanSpeed()),Panel::mint);
    reading(2,"PUMP",std::format("{:.0f}%",100*h.PumpCapacity()*h.PumpSupply()),h.Pumping()?Panel::mint:white);
    reading(3,"GARDEN",std::format("{:.0f}%",100*d.Sun()),white);

    for (int key=0;key<DeskLayout::count;++key) {
        const auto& k=deskKeys[key];
        const Color ink=k.action==A::Reserve || k.action==A::Recover?Panel::coral:bankInk[(key%16)/4];
        const bool hover=controls.hover==key,hit=controls.Down(key,h.Time());
        const bool on=k.Lit(d) || hit;
        const double x=(key%16)*126.+4,y=507.+(key/16)*112.;
        const auto mark=hover?white:hit?ink:on?ink:Color{103,130,151};
        p.Box(x-1,y-1,120,106,mark);
        const bool pending=k.action==A::Fill && h.Armed()>0;
        const auto fill=hit?Color{15,32,43}:hover?white:pending?Color{109,52,29}:on?Color{41,65,80}:Color{33,46,65};
        p.Box(x+4,y+5,110,94,fill);
        auto word=k.label;
        if (k.action==A::Fill && h.Filling()) word="STOP";
        if (k.action==A::Release && h.Held(h.Inlet())) word="FREE";
        p.Text(word,x+59,y+39,word.size()>=5?30:word.size()==4?35:43,hover && !hit?enamel:pending?white:ink,.5);
        p.Box(x+18,y+69,82,20,enamel);
        p.Box(x+22,y+72,74,14,on?BridgeReports::Backlight(ink,d.Grid()):Color{10,23,35});
        if (on) p.Box(x+26,y+74,66,4,BridgeReports::Backlight(white,d.Grid()));
    }
    const std::array lamps{h.Filling(),h.Pumping(),h.Linked(),h.DoorSelected()&&h.Held(h.Inlet()),
        h.Peak()>Habitat::wetThreshold,h.Peak()>1.28,issue&&pulse,d.SupplyOn(),d.LiftPowered(),
        d.Busy(),d.Crew().Active(),sky.Cycling(),sky.Live(),d.Sun()>.2};
    for (int j=0;j<14;++j) {
        const auto ink=j==6?Panel::coral:j>=4 && j<6?Panel::amber:j<7?Panel::cyan:Panel::mint;
        p.Box(j*42+1401,839,38,18,testing || lamps[j]?BridgeReports::Backlight(ink,d.Grid()):slate);
        if (testing || lamps[j]) p.Box(j*42+1406,842,29,4,BridgeReports::Backlight(white,d.Grid()));
    }
    p.Box(1226,839,40,18,Color{62,79,92});
    p.Box(1286,839,40,18,Color{46,57,69});
    constexpr std::array names{"01    DECK","02    FLOOD","03    PLANT","04    PANORAMA"};
    for(int bank=0;bank<4;++bank) {
        const double x=bank*498.+13;
        const Color ink=bankInk[bank];
        p.Box(x-1,864,484,66,Color{25,39,57});
        p.Box(x,866,482,5,ink);
        p.Text(names[bank],x+241,900,36,ink,.5);
    }
}

} // namespace titan::crew
