#pragma once

#include "BridgeWatchFace.hpp"

#include <bitset>

namespace titan::crew::bridge {

// One batched draw with the high-resolution main and engineering panels.
// Cache only visible pixels. New glass is repainted on the first visible frame.
struct Repeaters {
    static constexpr int atlasWidth=2048, atlasHeight=2912;
    static constexpr std::size_t detailed=BridgeReports::Count;
    using Mask=std::bitset<detailed+glass.size()>;

    static Mask Visible(const District& d,const pxVec3& eye,const pxMat4& clip,const pxMat4& desk) {
        Mask visible;
        if (!d.Grid().installed || !d.Grid().DisplaysOn()) return visible;
        const auto& network=d.Displays();
        for (const auto& pane : BridgeReports::Glasses(desk)) {
            const bool wall=pane.slot==BridgeReports::Main || pane.slot==BridgeReports::Services;
            if (network.Awake(wall?engineering:main) && BridgeReports::Visible(pane,eye,clip)) visible.set(pane.slot);
        }
        for (std::size_t i=0;i<glass.size();++i) {
            const auto& g=glass[i];
            if (!network.Awake(g.owner)) continue;
            if (BridgeReports::Visible({g.center,g.right,g.up,BridgeReports::Count},eye,clip)) visible.set(detailed+i);
        }
        return visible;
    }

    static double Brightness(const District& d) {
        const auto& g=d.Grid();
        if (!g.DisplaysOn()) return 0.;
        const auto& q=g.rails[electrical::Id(electrical::Rail::DC)];
        return std::clamp(g.LampGain()*g.Service(electrical::Circuit::Bridge) *
                          (q.rated>0.?q.voltage:1.),.18,1.05);
    }

    template<class Surface>
    static void Paint(const Surface& p,const District& d,BridgeReports::Page page,const Mask& panels,
                      const BridgeWatch* watch=nullptr) {
        using B=BridgeReports;
        const auto& net=d.Displays();
        bool full=false;
        for (std::size_t i=0;i<detailed;++i) full|=panels[i];
        if (full) {
            B::Paint(p,d,page,watch!=nullptr);
            if (watch && panels[B::Digest]) BridgeWatchFace::Summary(p,d,*watch);
            for (const auto& pane:B::Glasses(pxMat4(1.))) {
                const auto owner=pane.slot==B::Main||pane.slot==B::Services?engineering:main;
                if (!net.Identifying(owner,d.Grid().seconds)) continue;
                const auto r=B::panes[pane.slot];
                p.Box(r.x,r.y,r.w,7,B::warm);
                p.Box(r.x,r.y+r.h-7,r.w,7,B::warm);
            }
        }
        std::array<Readings,int(Channel::Count)> channelsSeen;
        std::array<bool,int(Channel::Count)> ready{};
        constexpr std::array tints{B::clear,B::cold,B::clear,B::cold,B::warm};
        for (std::size_t i=0;i<glass.size();++i) {
            if (!panels[detailed+i]) continue;
            const auto& g=glass[i];
            const auto& station=stations[g.owner];
            // On a large wall, each group of four shows a different service.
            const int channel=(int(net.Feed(g.owner))+int(g.index/4))%int(Channel::Count);
            if (!ready[channel]) {
                channelsSeen[channel]=Read(Channel(channel),d);
                ready[channel]=true;
            }
            const auto& r=channelsSeen[channel][g.index%4];
            const auto color=r.warning?B::alarm:tints[channel];
            const bool locating=net.Identifying(g.owner,d.Grid().seconds);
            const double x=g.x,y=g.y,w=g.w,h=g.h;
            p.Box(x,y,w,h,B::ink);
            p.Box(x,y,4,h,locating?B::warm:color);
            if (locating) {
                p.Box(x+6,y+2,w-8,h-4,B::slate);
                p.Text(station.code,x+w*.5,y+h*.50,std::min(34.,h*.53),B::warm,.5);
                continue;
            }
            if (h<49) {
                p.Text(r.label,x+11,y+h*.42,14,B::dim);
                p.Text(r.value,x+w-7,y+h*.42,r.value.size()>8?13:18,r.warning?color:B::white,1.);
            } else {
                const double label=h>=85?17.:14.;
                p.Text(r.label,x+12,y+h*.22,label,B::dim);
                p.Text(station.code,x+w-8,y+h*.22,label-1.,color,1.);
                const double font=std::min({h*.4,33.,245./std::max(1.,double(r.value.size()))});
                p.Text(r.value,x+12,y+h*.58,font,r.warning?color:B::white);
            }
            const double bar=h>=85?7.:4.;
            p.Box(x+12,y+h-bar-4,w-21,bar,B::rim);
            if (r.fraction>.001) p.Box(x+12,y+h-bar-4,std::min(1.,r.fraction)*(w-21),bar,color);
        }
    }
};

} // namespace titan::crew::bridge
