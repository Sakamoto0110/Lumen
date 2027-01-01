#include "GraphicsMenu.hpp"

#ifdef _WIN32
#include <bit>
#include <cstdint>
#include <GL/wglew.h>
#endif

namespace titan {
namespace {

// Pixie 0.8 owns the window and sets its initial interval before the first frame.
// A project loaded as an Editor module must leave its host's swap chain alone.
std::optional<bool> PlayerVsync(std::optional<bool> request) {
#ifdef _WIN32
    static const wchar_t anchor = 0;
    HMODULE owner = nullptr;
    if (!wglGetCurrentContext() ||
        !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            &anchor, &owner) || owner != GetModuleHandleW(nullptr)) return std::nullopt;

    // Resolve against this context, including after a window change. Read back
    // the interval used by the player instead of assuming the launch default.
    const auto read = std::bit_cast<PFNWGLGETSWAPINTERVALEXTPROC>(wglGetProcAddress("wglGetSwapIntervalEXT"));
    const auto write = std::bit_cast<PFNWGLSWAPINTERVALEXTPROC>(wglGetProcAddress("wglSwapIntervalEXT"));
    // A few WGL implementations use small sentinels for unsupported functions.
    const auto valid = [](auto proc) {
        const auto address = std::bit_cast<std::uintptr_t>(proc);
        return address > 3 && address != static_cast<std::uintptr_t>(-1);
    };
    if (!valid(read) || !valid(write)) return std::nullopt;
    if (request) write(*request ? 1 : 0);
    return read() != 0;
#else
    (void)request;
    return std::nullopt;
#endif
}

} // namespace

void GraphicsMenu::SyncDisplay() {
    if (displayChecked_ && !open_ && !pendingVsync_) return;
    ReportVsync(PlayerVsync(pendingVsync_));
}

} // namespace titan
