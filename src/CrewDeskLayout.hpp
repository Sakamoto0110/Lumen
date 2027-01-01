#pragma once

#include "pixie/render/3d/Camera3D.hpp"

#include <algorithm>
#include <cmath>

namespace titan::crew {

// Physical key centres in the local station scheme used by furnishing.station.
// Rows run from the monitors towards the operator. Use the same projection for
// picking and for the monitor view at any output or internal render resolution.
struct DeskLayout {
    static constexpr int rows=3, columns=16, count=rows*columns;
    static constexpr double origin=35.24, floor=4., travel=.018;
    static pxVec3 Cap(int key) {
        const int i=key%columns;
        const double depth=.518-(2-key/columns)*.232;
        return {origin-depth,floor+1.037+(.723-depth)*.202+.041,
                (i-7.5)*.19+(i>7?.032:-.032)};
    }
    static pixie::Camera3D Camera(pixie::FramebufferSize size) {
        pixie::Camera3D camera;
        camera.SetViewport(size);
        const double aspect=double(size.width)/std::max(1,size.height);
        const pxVec3 eye{32.84,6.73,0.};
        camera.LookAt(eye,{35.075,5.473,0.});
        // Reserve a lower margin for the focus hint on ultrawide screens.
        const double tangent=std::max(.375,.724/std::max(.4,aspect));
        camera.SetPerspective(glm::degrees(2.*std::atan(tangent)),.035,60.);
        return camera;
    }
    static int Pick(pixie::FramebufferSize size,pxPoint position) {
        if (size.width<1 || size.height<1) return -1;
        const auto ray=Camera(size).ScreenRay(position);
        if (!ray || ray->direction.y>=-.000001) return -1;
        for (int key=0;key<count;++key) {
            const auto center=Cap(key);
            const auto at=ray->origin+ray->direction*((center.y-ray->origin.y)/ray->direction.y);
            if (std::abs(at.x-center.x)<.102 && std::abs(at.z-center.z)<.091) return key;
        }
        return -1;
    }
};

} // namespace titan::crew
