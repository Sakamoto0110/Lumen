#include "CdcModelBindings.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void WriteU32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (int shift = 0; shift < 32; shift += 8) bytes.push_back(static_cast<std::uint8_t>(value >> shift));
}

std::vector<std::uint8_t> FixtureGlb() {
    std::string json = R"({
        "asset":{"version":"2.0"}, "scene":0, "scenes":[{"nodes":[0]}],
        "buffers":[{"byteLength":80}],
        "bufferViews":[
            {"buffer":0,"byteOffset":0,"byteLength":36},
            {"buffer":0,"byteOffset":36,"byteLength":36},
            {"buffer":0,"byteOffset":72,"byteLength":6}],
        "accessors":[
            {"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},
            {"bufferView":1,"componentType":5126,"count":3,"type":"VEC3"},
            {"bufferView":2,"componentType":5123,"count":3,"type":"SCALAR"}],
        "meshes":[{"primitives":[{"attributes":{"POSITION":0,"NORMAL":1},"indices":2}]}],
        "nodes":[
            {"name":"Bench","translation":[10,0,0],"children":[1,2,3,4,6]},
            {"name":"RadarFace","mesh":0,"translation":[1,2,3],"extras":{
                "pixie_role":"screen","pixie_id":"radar","width_m":0.8,"height_m":0.5,"aspect":1.6,
                "uv_top_left":[0,1],"uv_bottom_right":[1,0],"right":[1,0,0],"up":[0,1,0]}},
            {"name":"TurretStick","extras":{"pixie_role":"control","pixie_id":"turret_stick",
                "rest":[0,0,0,1],"pivot":[0,0.03,0],"axis":[0,0,1],"range":[-20,25]}},
            {"name":"DriveLamp","mesh":0,"extras":{"pixie_role":"lamp","pixie_id":"drive_lamp"}},
            {"name":"RearCameraMount","translation":[-2,0,0],"children":[5]},
            {"name":"RearCameraLeft","translation":[0,1,0],"extras":{"pixie_role":"camera",
                "pixie_id":"rear_gun_camera_left","station":"rear_gun","fov_deg":25,"visible_when":"extended"}},
            {"name":"LegacySocket","extras":{"pixie_role":"socket","pixie_id":"legacy_socket","button_shape":"rect"}}
        ]})";
    while (json.size() % 4 != 0) json.push_back(' ');
    constexpr std::uint32_t binaryLength = 80;
    std::vector<std::uint8_t> bytes;
    WriteU32(bytes, 0x46546c67); // glTF
    WriteU32(bytes, 2);
    WriteU32(bytes, static_cast<std::uint32_t>(28 + json.size() + binaryLength));
    WriteU32(bytes, static_cast<std::uint32_t>(json.size()));
    WriteU32(bytes, 0x4e4f534a); // JSON
    bytes.insert(bytes.end(), json.begin(), json.end());
    WriteU32(bytes, binaryLength);
    WriteU32(bytes, 0x004e4942); // BIN
    for (const float component : {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                                  0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f}) {
        WriteU32(bytes, std::bit_cast<std::uint32_t>(component));
    }
    bytes.insert(bytes.end(), {0, 0, 1, 0, 2, 0, 0, 0});
    return bytes;
}

void CheckBindings() {
    std::string error;
    const auto bytes = FixtureGlb();
    auto asset = pixie::DecodeModelGlb(bytes, error);
    if (!asset) throw std::runtime_error(error);
    Check(asset->sockets.size() == 1 && asset->sockets.front().id == "legacy_socket", "Legacy button socket did not decode");

    const auto bindings = titan::ReadCdcModelBindings(*asset, error);
    if (!bindings) throw std::runtime_error(error);
    Check(bindings->screens.size() == 1 && bindings->controls.size() == 1 && bindings->lamps.size() == 1 &&
          bindings->cameras.size() == 1, "One or more CDC binding roles were lost");
    const auto& screen = bindings->screens.front();
    Check(screen.node.id == "radar" && screen.node.name == "RadarFace" && screen.node.parent == 0, "Wrong radar identity");
    Check(screen.widthMeters == 0.8 && screen.heightMeters == 0.5 && screen.aspect == 1.6, "Wrong radar dimensions");
    Check(screen.uvTopLeft == std::array{0.0, 1.0} && screen.uvBottomRight == std::array{1.0, 0.0}, "Radar UV flip was lost");
    Check(screen.node.localTransform[3][0] == 1.0 && screen.node.modelTransform[3][0] == 11.0, "Radar parent pose was lost");
    const auto& control = bindings->controls.front();
    Check(control.axes.size() == 1 && control.axes.front().range == std::array{-20.0, 25.0} &&
          control.axes.front().travel == titan::CdcControlTravel::RotationDegrees &&
          control.pivotMeters[1] == 0.03 && control.restRotation[3] == 1.0 && control.axes.front().axis[2] == 1.0,
          "Wrong control motion metadata");
    Check(bindings->lamps.front().node.id == "drive_lamp", "Wrong lamp ID");
    const auto& camera = bindings->cameras.front();
    Check(camera.node.id == "rear_gun_camera_left" && camera.station == "rear_gun" && camera.node.parent &&
          asset->nodes[*camera.node.parent].name == "RearCameraMount" && camera.verticalFovDegrees == 25.0 &&
          camera.availability == titan::CdcCameraAvailability::Extended,
          "Wrong camera feed metadata");
    Check(camera.node.modelTransform[3][0] == 8.0 && camera.node.modelTransform[3][1] == 1.0, "Camera parent chain was lost");

    asset->nodes[3].extras = R"({"pixie_role":"lamp","pixie_id":"radar"})";
    Check(!titan::ReadCdcModelBindings(*asset, error) && error.find("Duplicate CDC binding ID") != std::string::npos,
          "Duplicate bindings were accepted");
    asset->nodes[3].extras.clear();
    asset->nodes[2].extras = R"({"pixie_role":"control","pixie_id":"stick","rest":[0,0,0,1],
                                 "pivot":[0,0,0],"axis":[0,0,0],"range":[-10,10]})";
    Check(!titan::ReadCdcModelBindings(*asset, error) && error.find("axis") != std::string::npos,
          "Invalid control axis was accepted");

    pixie::ModelAsset3D legacy;
    legacy.nodes.push_back({.extras = R"({"pixie_role":"socket","pixie_id":"old"})"});
    const auto oldBindings = titan::ReadCdcModelBindings(legacy, error);
    Check(oldBindings && oldBindings->screens.empty() && error.empty(), "An unrelated legacy socket was rejected");
}

void CheckConsoleGreybox(const std::filesystem::path& path) {
    std::string error;
    const auto asset = pixie::LoadModelGlb(path, error);
    if (!asset) throw std::runtime_error(error);
    const auto bindings = titan::ReadCdcModelBindings(*asset, error);
    if (!bindings) throw std::runtime_error(error);

    Check(bindings->screens.size() == 7, "Wrong number of console screens");
    for (const std::string_view role : {"camera_main", "camera_aux_left", "camera_aux_right", "radar", "systems", "status", "thermal_metrics"}) {
        const auto screen = std::ranges::find_if(bindings->screens, [role](const auto& binding) {
            return binding.node.id == role;
        });
        Check(screen != bindings->screens.end(), "A console screen role is missing");
        const std::string_view expectedParent = role == "systems" ? "Panel_Systems" :
                                                role == "thermal_metrics" ? "Instrument_Pod" : "Screen_Array";
        Check(screen->node.parent && asset->nodes[*screen->node.parent].name == expectedParent,
              "Wrong parent of a console screen");
        Check(screen->uvTopLeft == std::array{0.0, 0.0} && screen->uvBottomRight == std::array{1.0, 1.0},
              "Wrong UV orientation on a console screen");
    }

    const auto control = [&bindings](std::string_view id) -> const titan::CdcControlBinding& {
        const auto found = std::ranges::find_if(bindings->controls, [id](const auto& binding) {
            return binding.node.id == id;
        });
        if (found == bindings->controls.end()) throw std::runtime_error("Missing console control " + std::string(id));
        return *found;
    };
    const auto& mainStick = control("stick_main");
    Check(mainStick.axes.size() == 2 && mainStick.axes[0].name == "elevation" && mainStick.axes[1].name == "traverse" &&
          mainStick.axes[0].axis == std::array{1.0, 0.0, 0.0} && mainStick.axes[1].axis == std::array{0.0, 0.0, 1.0} &&
          mainStick.axes[0].range == std::array{-20.0, 20.0} && mainStick.axes[1].range == std::array{-20.0, 20.0},
          "Wrong two-axis main stick binding");
    const auto& thumb = control("stick_main_thumb");
    const auto& rear = control("stick_main_rear");
    Check(thumb.axes.size() == 1 && thumb.axes.front().travel == titan::CdcControlTravel::TranslationMeters &&
          thumb.axes.front().range == std::array{0.0, 0.004} && rear.axes.size() == 1 &&
          rear.axes.front().travel == titan::CdcControlTravel::TranslationMeters &&
          rear.axes.front().range == std::array{0.0, 0.006}, "Wrong linear trigger travel");
    Check(control("stick_second").reserved, "The second stick must be reserved");
    const auto& lock = control("knob_lock_mode");
    Check(lock.detents == std::vector{-45.0, 0.0, 45.0} &&
          lock.positions == std::vector<std::string>{"release", "target", "solution"}, "Wrong lock knob positions");
    Check(!bindings->lamps.empty() && !asset->sockets.empty(), "Console lamps or legacy sockets were lost");
    Check(bindings->sockets.size() == 21, "Console available and reserved sockets were not distinguished");
    Check(std::ranges::any_of(bindings->sockets, [](const auto& socket) { return socket.action == "weapon_stow"; }) &&
          std::ranges::none_of(bindings->sockets, [](const auto& socket) { return socket.action == "master_fire"; }),
          "The runtime exposed a reserved console action or lost a live one");

    std::cout << "Console greybox decoded " << bindings->screens.size() << " screens, " << bindings->controls.size()
              << " controls, " << bindings->lamps.size() << " lamps and " << asset->sockets.size() << " button sockets.\n";
}

void CheckTitanCameras(const std::filesystem::path& path) {
    std::string error;
    const auto asset = pixie::LoadModelGlb(path, error);
    if (!asset) throw std::runtime_error(error);
    const auto bindings = titan::ReadCdcModelBindings(*asset, error);
    if (!bindings) throw std::runtime_error(error);

    struct Station {
        std::string_view id;
        std::string_view parent;
        std::string_view mount;
        std::size_t count;
        double fov;
        pxVec3 outward;
    };
    const std::array stations{
        Station{"top_gun", "Top_Gun_Cradle", "Top_Gun_Mount", 2, 25, {-1, 0, 0}},
        Station{"rear_gun", "Rear_Gun_Cradle", "Rear_Gun_Mount", 2, 25, {1, 0, 0}},
        Station{"main_turret_r", "Main_Turret_R_Cameras", "", 4, 40, {0, 0, -1}},
        Station{"main_turret_l", "Main_Turret_L_Cameras", "", 4, 40, {0, 0, 1}},
        Station{"front_gun_r", "Front_Gun_R_Cameras", "", 2, 25, {-0.571, 0, -0.821}},
        Station{"front_gun_l", "Front_Gun_L_Cameras", "", 2, 25, {-0.571, 0, 0.821}},
    };
    Check(bindings->cameras.size() == 16, "Wrong number of Titan camera feeds");
    for (const auto& station : stations) {
        std::vector<pxVec3> offsets;
        for (const auto& camera : bindings->cameras) {
            if (camera.station != station.id) continue;
            Check(camera.node.id.starts_with(std::string(station.id) + "_camera_"), "Feed ID does not match its station");
            Check(camera.verticalFovDegrees == station.fov, "Wrong vertical feed FOV");
            Check(camera.node.parent.has_value(), "A feed lost its parent");
            const auto& parent = asset->nodes[*camera.node.parent];
            Check(parent.name == station.parent, "A feed was exported under the wrong parent");
            const bool retractable = !station.mount.empty();
            Check(camera.availability == (retractable ? titan::CdcCameraAvailability::Extended
                                                     : titan::CdcCameraAvailability::Always), "Wrong feed availability");
            if (retractable) {
                Check(parent.parent && asset->nodes[*parent.parent].name == station.mount,
                      "A retractable feed lost its extend and traverse parent");
                const double side = camera.node.localTransform[3].z;
                Check((side > 0 && camera.node.id.ends_with("_left")) ||
                      (side < 0 && camera.node.id.ends_with("_right")),
                      "A big gun camera ID does not match its side in the cradle frame");
            }
            const pxVec3 forward = glm::normalize(-pxVec3(camera.node.modelTransform[2]));
            const pxVec3 up = glm::normalize(pxVec3(camera.node.modelTransform[1]));
            pxVec3 expected = station.outward;
            const auto& id = camera.node.id;
            const pxVec3 offset(camera.node.localTransform[3]);
            if (station.count == 4) {
                if (id.ends_with("_front")) {
                    expected = {-0.94, 0.33, 0};
                    Check(offset.x < -170 && offset.y > 100, "Front context camera is not above the turret");
                } else if (id.ends_with("_back")) {
                    expected = {0.94, 0.33, 0};
                    Check(offset.x > 170 && offset.y > 100, "Rear context camera is not above the turret");
                } else if (id.ends_with("_top")) {
                    expected.x = -0.55;
                    expected.z *= 0.83;
                    Check(offset.y > 170, "Turret aim camera is not above the barrels");
                } else if (id.ends_with("_bottom")) {
                    expected.x = -0.46;
                    expected.y = -0.26;
                    expected.z *= 0.85;
                    Check(offset.y < -170, "Turret lower camera is not below the barrels");
                }
            } else if (station.mount.empty() && id.ends_with("_bottom")) {
                expected = {-0.98, -0.15, -0.15 * std::copysign(1.0, station.outward.z)};
            }
            Check(glm::dot(forward, glm::normalize(expected)) > 0.96 && std::abs(glm::dot(forward, up)) < 1e-5,
                  "A feed faces the wrong direction in the exported glTF frame");
            offsets.push_back(offset);
        }
        Check(offsets.size() == station.count, "A Titan station is missing feeds");
        if (station.count == 2 && station.mount.empty()) {
            Check(offsets[0].y * offsets[1].y < 0,
                  "The front gun feeds are not above and below the barrel");
        }
    }
    std::cout << "All 16 Titan camera feeds have the authored hierarchy, spacing, FOV, orientation and availability.\n";
}

} // namespace

int main(int argc, char** argv) {
    try {
        if (argc == 3 && std::string_view(argv[1]) == "--titan-cameras") {
            CheckTitanCameras(argv[2]);
        } else if (argc == 2) {
            CheckConsoleGreybox(argv[1]);
        } else {
            CheckBindings();
            std::cout << "CDC screen, control, lamp, camera and legacy GLB bindings passed.\n";
        }
        return 0;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
