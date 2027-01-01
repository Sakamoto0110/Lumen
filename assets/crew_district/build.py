"""Rebuild the playable L3 cutaway without re-exporting the ship or its characters."""
from __future__ import annotations
import argparse
import json
from pathlib import Path
import celestial
import alpine
import upper_decks
import plant_rooms
import bridge_finish
import bridge_console
from geometry import ROOT, OUTPUT, Geometry, publish, read_glb, binary_glb
from architecture import (Wall, room, emergency_stairs, corridor, door_leaf, lift_cabin, lift_shaft)
from furnishing import (bridge_trim, engineering, workshop, commons, cabin, station,
                         COMMONS_ORIGIN, CUSHION_PITCH, lounge)

SCENE = ROOT / "scenes/main.scene"
BRIDGE = "4252494447450001"
ROOM = "b71d6e0000000001"
SCOPES = {
    1: ("Transit", "05 • Concourse"),
    2: ("Engineering", "05 • Engineering control"),
    3: ("Workshop", "05 • Engineers' room"),
    4: ("Core", "A • Lift and emergency stairs"),
    5: ("Residential", "00 • Promenade"),
    6: ("Commons", "00 • Crew commons"),
    7: ("CabinA", "00 • Quarters A"),
    8: ("CabinB", "00 • Quarters B"),
    9: ("Avenue", "09 • Life support avenue"),
    10: ("WaterWorks", "09 • Water treatment"),
    11: ("AirPlant", "09 • Atmosphere plant"),
    12: ("Infirmary", "09 • Infirmary"),
    13: ("Equipment", "09 • CDC equipment"),
    14: ("CabinC", "09 • Quarters C"),
    15: ("Garden", "09 • Greenhouse"),
    16: ("Service", "05 • Service passage"),
    17: ("Mechanical", "05 • Mechanical maintenance"),
    18: ("Electrical", "05 • Electrical maintenance"),
}
SCOPE_BASE = 0x4c334445434b0000
ENTITY_BASE = 0x4c33454e54000000
# Explicit identities survive insertion/reordering. Opening axis is the normal to the door.
PORTALS = {
    1: (1,"Bridge",16.09,4,0,"x",2.0,2.2,False),
    2: (1,"Engineering",30.36,4,0,"x",2.4,2.48,False),
    3: (1,"Service",24,4,-2.86,"z",2.4,2.48,False),
    4: (1,"Lift05",21,4,2.86,"z",2.4,2.48,True),
    5: (5,"Lift00",21,-16,2.86,"z",2.4,2.48,True),
    6: (5,"Commons",15.04,-16,0,"x",2.4,2.48,False),
    7: (5,"CabinA",29.16,-16,0,"x",2.4,2.48,False),
    8: (5,"CabinB",24,-16,-2.86,"z",2.4,2.48,False),
    9: (9,"Lift09",21,20,2.86,"z",2.4,2.48,True),
    10: (9,"WaterWorks",36.76,20,0,"x",2.4,2.48,False),
    11: (9,"AirPlant",31.30,20,-2.86,"z",2.4,2.48,False),
    12: (9,"Infirmary",20.44,20,-2.86,"z",2.4,2.48,False),
    13: (9,"Equipment",9.18,20,-2.86,"z",2.4,2.48,False),
    14: (9,"CabinC",2.84,20,0,"x",2.4,2.48,False),
    15: (9,"Garden",10.74,20,2.86,"z",2.4,2.48,False),
    16: (16,"Workshop",24,4,-15.58,"z",2.4,2.48,False),
    17: (16,"Mechanical",26.66,4,-11.88,"x",2.4,2.48,False),
    18: (16,"Electrical",21.34,4,-9.14,"x",2.4,2.48,False),
}
LIFT=0x20
MOVING={
    0x21:(11,"Fan A","rotor",31.30-2.106,24.633,-12.091),
    0x22:(11,"Fan B","rotor",31.30+2.106,24.633,-12.091),
    0x23:(10,"Reserve level","reserve",48.163,21.473,-1.139),
    0x24:(10,"Loop level","applied",48.163,21.473,1.139),
    0x25:(4,"Lift A • deck marker","car-marker",19.419,5.562,6.823),
}
MODELS = {
    1:(1,"concourse"), 2:(2,"engineering"), 3:(3,"workshop"), 4:(4,"stair-a"),
    5:(5,"promenade"), 6:(6,"commons"), 7:(7,"quarters-a"), 8:(8,"quarters-b"),
    9:(4,"shaft-a"), 10:(0,"bridge-trim"),
    11:(9,"avenue"), 12:(10,"waterworks"), 13:(11,"atmosphere"), 14:(12,"infirmary"),
    15:(13,"equipment"), 16:(14,"quarters-c"), 17:(15,"greenhouse"), 18:(16,"service"),
    19:(17,"mechanical"), 20:(18,"electrical"),
}
def hexid(number):
    return f"{number:016x}"

def entity(key,scope,title,model,x=0,y=0,z=0,yaw=0,sx=1,sy=1):
    static = dict(v=1,model=f"models/crew/{model}.glb",visible=True,x=x,y=y,z=z,
                  rotationX=0.,rotationY=yaw,rotationZ=0.,scaleX=sx,scaleY=sy,scaleZ=1.,
                  buttonRound="",buttonSquare="",buttonRect="",slotOverrides="")
    return dict(id=hexid(ENTITY_BASE+key),name=title,sceneScope=hexid(SCOPE_BASE+scope) if scope else BRIDGE,
                components={"StaticModel3D":static})

def authored():
    for key,(scope,model) in MODELS.items():
        yield entity(key,scope,model.replace("-"," ").title(),model)
    yield entity(LIFT,4,"Lift A • cabin","car-a",21,4,5.09)
    for key,(scope,title,model,x,y,z) in MOVING.items():
        yield entity(key,scope,title,model,x,y,z,sy=4.2 if model=="reserve" else .0001 if model=="applied" else 1.)
    for i,(zone,label,x,y,z,axis,w,h,lift) in PORTALS.items():
        for j,hand in enumerate(("port","starboard")):
            lateral = (2*j-1)*w*.25
            yield entity(0x100+i*2+j,zone,f"{label} • {hand}","door-"+hand,
                         x+(lateral if axis=="z" else 0),y+h*.5,z-(lateral if axis=="x" else 0),
                         90 if axis=="x" else 0,w/2,h)

def merge(scene):
    if (scene.get("format"),scene.get("version"),scene.get("worldDimension")) != ("pixie-scene",2,"3d"):
        raise ValueError("Expected the Lumen v2 3D scene")
    def update(items, new):
        original={item["id"].lower():item for item in items}
        if len(original)!=len(items):
            raise ValueError("Duplicate scene identities")
        for item in new:
            key=item["id"]
            if key in original:
                old=original[key]
                if "components" in item:
                    old_asset=old["components"].get("StaticModel3D",{}).get("model","")
                    if not old_asset.startswith("models/crew/"):
                        raise ValueError(f"Not a crew placement: {key}")
                    item["components"]={**old["components"],**item["components"]}
                else:
                    item["name"]=old["name"]
                original[key]={**old,**item}
            else:
                original[key]=item
        return list(original.values())
    scene["sceneScopes"]=update(scene["sceneScopes"],[dict(id=hexid(SCOPE_BASE+k),name=label)
                                                     for k,(_,label) in SCOPES.items()])
    scene["entities"]=update(scene["entities"],authored())
    root,=[e for e in scene["entities"] if e["id"].lower()==ROOM and e.get("sceneScope")==BRIDGE]
    ref=root["components"]["StaticModel3D"]
    if ref["model"] not in ("models/crew/bridge.glb","models/cdc-room.glb"):
        raise ValueError("Unexpected bridge source")
    ref["model"]="models/crew/bridge.glb"
    return scene

def layout_header():
    rows=["// Generated by assets/crew_district/build.py. Values are in metres.",
          "#pragma once",'#include "pixie/runtime/Scene.hpp"',"#include <array>","#include <cstdint>",
          "namespace titan::crew {",
          "struct Portal { pixie::ScopeId scope; std::uint64_t first; double x, y, z, width, height; bool alongX, lift; };"]
    for key,(name,_) in SCOPES.items():
        rows.append(f"inline constexpr pixie::ScopeId k{name}{{0x{SCOPE_BASE+key:x}ULL}};")
    rows+=[f"inline constexpr std::uint64_t kLiftCar = 0x{ENTITY_BASE+LIFT:x}ULL;",
           f"inline constexpr std::uint64_t kCarMarker = 0x{ENTITY_BASE+0x25:x}ULL;",
           f"inline constexpr std::uint64_t kFan = 0x{ENTITY_BASE+0x21:x}ULL;",
           f"inline constexpr std::uint64_t kIndicator = 0x{ENTITY_BASE+0x23:x}ULL;",
           f"inline constexpr std::uint64_t kConcourse = 0x{ENTITY_BASE+1:x}ULL;",
           f"inline constexpr std::array<Portal, {len(PORTALS)}> kPortals{{{{"]
    for i,(zone,label,x,y,z,axis,w,h,lift) in PORTALS.items():
        flags=f"{str(axis=='x').lower()}, {str(lift).lower()}"
        rows.append(f"    {{k{SCOPES[zone][0]}, 0x{ENTITY_BASE+0x100+i*2:x}ULL, {x}, {y}, {z}, {w}, {h}, {flags}}}, // {label}")
    seats=list(lounge())
    rows+=["}};","struct Settee { double x, y, z, yaw; };",
           f"inline constexpr double kCushionPitch = {CUSHION_PITCH};",
           f"inline constexpr std::array<Settee,{len(seats)}> kSettees{{{{"]
    for x,z,yaw,_ in seats:
        rows.append(f"    {{{x+COMMONS_ORIGIN[0]:.4f}, {COMMONS_ORIGIN[1]}, {z+COMMONS_ORIGIN[2]:.4f}, {-yaw}}},")
    return "\n".join(rows+["}};","} // namespace titan::crew",""])

def bridge(trim):
    # Retain original authoring files and strip just the static leaves. The game
    # substitutes a matched moving pair and a collision skin without the old slab.
    for source,target,remove in [
        ("cdc-room","bridge",{"CDC_Door_"+item+"_"+s for s in ("Left","Right") for item in ("Leaf","Handle")}),
        ("cdc-room-collision","bridge-collision",{"CDC_Door_Collision"})]:
        asset,data=read_glb(ROOT/f"models/{source}.glb")
        for node in asset["nodes"]:
            if node["name"] in remove:
                del node["mesh"]
                remove.remove(node["name"])
        if remove:
            raise ValueError(f"Missing authored door nodes: {remove}")
        for mat in asset.get("materials",[]):
            key=mat.get("name")
            if key in ("Room_Wall_Plate","Room_Ceiling_Plate"):
                mat["pbrMetallicRoughness"]=dict(baseColorFactor=[.68,.71,.74,1],metallicFactor=.14,roughnessFactor=.63)
            if key=="Room_Lamp_Glass":
                mat["emissiveFactor"]=[.68,.71,.77]
        result=bridge_finish.compile_room(asset,data,trim) if target=="bridge" else binary_glb(asset,data)
        publish(OUTPUT/f"{target}.glb",result)

def generate():
    physics=Geometry("district-collision")
    def zone(index,origin=(0,0,0)):
        return Geometry(MODELS[index][1],origin,physics)
    a=zone(1,(0,4,0))
    corridor(a,False)
    a.save()
    a=zone(2,(38.52,4,0))
    room(a,16,16,7.81,{"+x":("05","CONCOURSE")},"service")
    engineering(a)
    a.save()
    a=zone(3,(24,4,-21.24))
    room(a,11.7,11,3.81,{"-z":("05","SERVICE")},"service")
    workshop(a)
    a.save()
    a=zone(4)
    emergency_stairs(a)
    a.save()
    a=zone(5,(0,-16,0))
    corridor(a,True)
    a.save()
    a=zone(6,COMMONS_ORIGIN)
    room(a,24,21,11.81,{"-x":("00","PROMENADE")},"living")
    commons(a)
    a.save()
    a=zone(7,(33.32,-16,0))
    room(a,8,8,3.81,{"+x":("00","PROMENADE")},"living")
    cabin(a,False)
    a.save()
    a=zone(8,(24,-16,-7.02))
    room(a,8,8,3.81,{"-z":("00","PROMENADE")},"living")
    cabin(a,True)
    a.save()
    a=zone(9)
    lift_shaft(a)
    a.save()
    a=zone(10)
    bridge_trim(a)
    bridge(a)
    a.save()
    upper_decks.build(zone)
    for name,hand in [("port",-1),("starboard",1)]:
        a=Geometry("door-"+name)
        door_leaf(a,hand)
        a.save()
    a=Geometry("rotor")
    plant_rooms.rotor(a)
    a.save()
    for name in ("reserve","applied"):
        a=Geometry(name)
        plant_rooms.level_indicator(a,name=="reserve")
        a.save()
    a=Geometry("car-a")
    lift_cabin(a)
    a.save()
    a=Geometry("car-marker")
    a.cyl((0,0,0),.107,.031,"graphite","z",20)
    a.cyl((0,0,-.022),.089,.029,"green","z",20)
    a.cyl((0,0,-.041),.043,.019,"lamp","z",16)
    a.save()
    physics.save()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--preview",action="store_true",help="Skip the offline AO bake while iterating.")
    p.add_argument("--baker",type=Path,default=ROOT/"build/lumen/LumenCrewBake.exe")
    p.add_argument("--rays",type=int,default=48,choices=(8,16,32,48,64,128))
    p.add_argument("--scene",action="store_true",help="Merge the stable crew entities into main.scene.")
    args=p.parse_args()
    if not args.baker.is_file():
        p.error("Build the LumenCrewBake target before regenerating the sky and decks.")
    celestial.compiler=args.baker.resolve()
    celestial.render("panorama")
    celestial.render("weather")
    alpine.generate()
    if not args.preview:
        Geometry.baker=args.baker.resolve()
        Geometry.rays=args.rays
    result=merge(json.loads(SCENE.read_text(encoding="utf-8")))
    generate()
    bridge_console.rebuild()
    publish(ROOT/"src/CrewLayout.generated.hpp",layout_header().encode())
    if args.scene:
        publish(SCENE,(json.dumps(result,indent=2,ensure_ascii=False)+"\n").encode())
    elif result != json.loads(SCENE.read_text(encoding="utf-8")):
        raise RuntimeError("Crew scene placements need an update. Run again with --scene.")

if __name__=="__main__":
    main()
