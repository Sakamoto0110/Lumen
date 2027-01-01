#pragma once

#include "ElectricalFace.hpp"

#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>
#include <stdexcept>

// The CPU proof follows the shape / path / type pass order of ScreenCanvas.
// Its coordinates come from the actual game instrument painters.
namespace titan::tests {

struct Proof {
    mutable std::ostringstream shapes, paths, labels;
    static std::string Hex(pxColorRgba c) { return std::format("#{:02x}{:02x}{:02x}",c.r,c.g,c.b); }
    void Box(double x,double y,double w,double h,pxColorRgba c) const {
        if (!(w>0. && h>0.)) throw std::runtime_error("Invalid instrument rectangle");
        shapes<<std::format("<rect x='{}' y='{}' width='{}' height='{}' fill='{}'/>\n",x,y,w,h,Hex(c));
    }
    void Line(double x,double y,double u,double v,double size,pxColorRgba c) const {
        paths<<std::format("<line x1='{}' y1='{}' x2='{}' y2='{}' stroke='{}' stroke-width='{}'/>\n",
                          x,y,u,v,Hex(c),size);
    }
    void Dot(double x,double y,double r,pxColorRgba c) const {
        shapes<<std::format("<circle cx='{}' cy='{}' r='{}' fill='{}'/>\n",x,y,r,Hex(c));
    }
    void Text(std::string_view value,double x,double y,double size,pxColorRgba c,double align=0.) const {
        std::string escaped;
        for (char ch:value) {
            if (ch=='&') escaped+="&amp;";
            else if (ch=='<') escaped+="&lt;";
            else if (ch=='>') escaped+="&gt;";
            else escaped+=ch;
        }
        labels<<std::format("<text x='{}' y='{}' font-size='{}' text-anchor='{}' fill='{}'>{}</text>\n",
                           x,y,size,align==0.?"start":align==1.?"end":"middle",Hex(c),escaped);
    }
    void Save(const std::filesystem::path& path,int width=1160,int height=650) const {
        std::ofstream file(path,std::ios::binary);
        file<<std::format("<svg xmlns='http://www.w3.org/2000/svg' width='{}' height='{}' viewBox='0 0 {} {}' "
                          "font-family='Inter, sans-serif' dominant-baseline='central' xml:space='preserve'>\n",
                          width,height,width,height);
        file<<shapes.str()<<paths.str()<<labels.str()<<"</svg>\n";
        if (!file) throw std::runtime_error("Could not save panel proof");
    }
};

} // namespace titan::tests
