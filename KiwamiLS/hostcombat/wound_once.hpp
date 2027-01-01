#pragma once
#include <cstdint>

namespace tkls::host::recoil {
struct Ticket {
    std::uint64_t token=0,sample=0;
    std::uint32_t joint=0;
    int epoch=0;
    constexpr explicit operator bool() const noexcept { return token && sample && epoch>0; }
};
// Own one instance alongside the single-player Blade/Combat, reset on
// actor replacement or weapon reset. Never retain a pointer to a Contact.
struct Once {
    Ticket pending{};
    int lastEpoch=0;
    void reset() noexcept {pending={};lastEpoch=0;}

    // Invoke only at a real consumeFocus result, before any early mv<0 exit.
    // Subsequent contacts and 465..473 finishers cannot arm a second request.
    template<class Contact>
    bool mark(const Contact& c,int clip,int epoch,bool spent) noexcept {
        if(!spent || !c.token || !c.sample || !c.weak || !(c.severed || c.bodyOpening) ||
           clip<460 || clip>462 || epoch<=0 || epoch==lastEpoch) return false;
        lastEpoch=epoch;
        pending={c.token,c.sample,c.joint,epoch};
        return true;
    }
    // Drain synchronously at the end of the physical focus sweeps, before
    // delayed hits. Do not rearm on native rejection or stale generation.
    Ticket take() noexcept {
        const auto t=pending;
        pending={};
        return t;
    }
};
} // namespace tkls::host::recoil
