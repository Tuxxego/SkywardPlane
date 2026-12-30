#include "climb.hpp"
#include <vise.hpp>
#include <vise_game.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <string_view>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <filesystem>
#endif

namespace {
float threshold = skyward::default_threshold;
float previous_z = 0.0f;
double blocked_seconds = 0.0;
vise::NativeHandle previous_plane{};
vise::Host host{nullptr};
vise_handle_t tick_handle{}, hud_handle{};
std::atomic<bool> assisting{false};

void load_settings()
{
#ifdef _WIN32
    HMODULE module{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&threshold), &module)) return;
    wchar_t path[32768]{};
    const DWORD length = GetModuleFileNameW(module, path, 32768);
    if (!length || length >= 32768) return;
    const auto ini = std::filesystem::path(path).parent_path() / L"skyward_plane.ini";
    const UINT value = GetPrivateProfileIntW(L"Flight", L"Threshold", 800, ini.c_str());
    if (value >= 100 && value <= 10000) threshold = static_cast<float>(value);
#endif
}

void VISE_CALL tick(void*, double dt)
{
    try {
        const vise::game::NativeInvoker inv(host);
        if (!inv.ready() || !std::isfinite(dt) || dt <= 0.0) {
            blocked_seconds = 0.0;
            previous_plane = {};
            assisting.store(false);
            return;
        }
        const auto player = vise::game::Player::local(inv);
        const auto ped = player.ped();
        const auto plane = player.current_vehicle(false);
        if (!ped.valid() || !ped.exists() || !plane.valid() || !plane.exists()) {
            blocked_seconds = 0.0;
            previous_plane = {};
            assisting.store(false);
            return;
        }
        const auto vehicle = plane.handle();
        const auto driver = inv.call<vise::NativeHandle>(
            vise::natives::VEHICLE::GET_PED_IN_VEHICLE_SEAT, vehicle, -1);
        if (driver != ped.handle()) {
            blocked_seconds = 0.0;
            previous_plane = {};
            assisting.store(false);
            return;
        }
        const auto model = inv.call<uint64_t>(vise::natives::ENTITY::GET_ENTITY_MODEL, vehicle);
        if (!inv.call<bool>(vise::natives::VEHICLE::IS_THIS_MODEL_A_PLANE, model)) {
            blocked_seconds = 0.0;
            previous_plane = {};
            assisting.store(false);
            return;
        }
        const auto pos = plane.coords();
        if (!vise::game::is_finite(pos) || pos.z < threshold) {
            blocked_seconds = 0.0;
            previous_plane = {};
            assisting.store(false);
            return;
        }
        assisting.store(true);
        const auto forward = inv.call<vise::Vec3>(vise::natives::ENTITY::GET_ENTITY_FORWARD_VECTOR, vehicle);
        auto velocity = plane.get_velocity();
        if (!vise::game::is_finite(forward) || !vise::game::is_finite(velocity) || forward.z <= 0.04f)
            return;
        const float corrected = skyward::climb_velocity(velocity.x, velocity.y, velocity.z, forward.z, dt);
        // If an engine ceiling prevents upward progress, make a small,
        // rate-limited position correction after sustained blocked climb.
        const float horizontal_speed = std::hypot(velocity.x, velocity.y);
        if (previous_plane != vehicle) {
            previous_plane = vehicle;
            previous_z = pos.z;
            blocked_seconds = 0.0;
        }
        if (forward.z > 0.08f && horizontal_speed > 20.0f &&
            std::abs(pos.z - previous_z) < 0.025f) {
            blocked_seconds += std::min(dt, 0.05);
        } else {
            blocked_seconds = 0.0;
        }
        previous_z = pos.z;
        if (blocked_seconds >= 0.75) {
            auto next = pos;
            next.z += std::clamp(horizontal_speed * forward.z * 0.25f, 0.5f, 3.0f);
            (void)plane.set_coords(next);
            previous_z = next.z;
            blocked_seconds = 0.0;
        }
        if (corrected != velocity.z) {
            velocity.z = corrected;
            (void)plane.set_velocity(velocity);
        }
    } catch (...) {
        assisting.store(false);
    }
}

void VISE_CALL hud(void*, const vise_draw_api_v1* draw)
{
    if (!assisting.load() || !draw || !draw->draw_rect || !draw->draw_text)
        return;
    const float x = std::max(12.0f, draw->viewport_width - 290.0f);
    draw->draw_rect(draw->ctx, x, 20.0f, 270.0f, 50.0f, 0.04f, 0.08f, 0.12f, 0.88f, 6.0f);
    draw->draw_text(draw->ctx, x + 12.0f, 26.0f, vise::view(std::string_view("SKYWARD PLANE")),
                    1.0f, 0.3f, 0.9f, 0.8f, 1.0f, VISE_TEXT_ALIGN_LEFT);
    draw->draw_text(draw->ctx, x + 12.0f, 46.0f, vise::view(std::string_view("High-altitude assist active")),
                    0.9f, 1.0f, 1.0f, 1.0f, 1.0f, VISE_TEXT_ALIGN_LEFT);
}
}

VISE_PLUGIN_ENTRY(const vise_host_api_v1* api, vise_plugin_info_v1* info)
{
    const vise::Host candidate(api);
    if (const auto s = candidate.check(); s != VISE_OK) return s;
    if (host) return VISE_ERR_ALREADY_REGISTERED;
    if (!candidate.has_capability("script_tick")) return VISE_ERR_NOT_SUPPORTED;
    if (const auto s = vise::fill_info(info, "skyward-plane", "1.0.0", "Skyward Plane"); s != VISE_OK) return s;
    load_settings();
    host = candidate;
    if (const auto s = host.register_tick(&tick, nullptr, &tick_handle); s != VISE_OK) {
        host = vise::Host{nullptr};
        return s;
    }
    if (host.has_capability("overlay_draw"))
        (void)host.register_hud(&hud, nullptr, &hud_handle);
    host.log(VISE_LOG_INFO, "skyward-plane: initialized");
    return VISE_OK;
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* api)
{
    if (!host || host.get() != api) return;
    if (vise_handle_valid(hud_handle)) (void)host.unregister_hud(hud_handle);
    if (vise_handle_valid(tick_handle)) (void)host.unregister_tick(tick_handle);
    assisting.store(false);
    tick_handle = {};
    hud_handle = {};
    host = vise::Host{nullptr};
}



