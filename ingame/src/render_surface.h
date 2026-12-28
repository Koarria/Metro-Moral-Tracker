#pragma once
#include <cstdint>

// Non-owning identities only. Keeping a swap chain or back buffer alive can
// prevent the game from replacing it. All observations originate from a live
// Present call, never by dereferencing a remembered pointer.
namespace render_surface {
struct Key {
    std::uintptr_t chain=0, window=0, device=0;
    bool operator==(const Key& r) const {
        return chain==r.chain && window==r.window && device==r.device;
    }
};
struct Candidate {
    Key key;
    std::uint64_t pixels=0;
    bool focused=false;
};
constexpr std::uint64_t stale_ms=300;
constexpr std::uint64_t retry_ms=500;
inline bool elapsed(std::uint64_t now,std::uint64_t then,std::uint64_t interval) {
    return now>=then && now-then>=interval;
}

class Selection {
    Candidate selected_{};
    std::uint64_t lastReady_=0, serial_=0;
    bool ready_=false;
public:
    bool ready() const { return ready_; }
    const Key& key() const { return selected_.key; }
    // A current, usable surface has priority: avoid thrashing when auxiliary
    // windows or two equally sized swap chains present in the same frame.
    bool accepts(const Candidate& c, std::uint64_t now,
                 bool previousUsable, bool previousFocused) const {
        if(!c.key.chain || !c.key.window || !c.key.device || !c.pixels) return false;
        if(!ready_ || c.key==selected_.key) return true;
        if(!previousUsable || elapsed(now,lastReady_,stale_ms)) return true;
        if(c.focused && !previousFocused) return true;
        // A small video surface may still present during the transition to
        // a much larger game surface attached to the very same window.
        if(c.key.window==selected_.key.window &&
           c.pixels>selected_.pixels &&
           c.pixels-selected_.pixels>=selected_.pixels/2) return true;
        return false;
    }
    // Commit only after the candidate really has a renderable back buffer
    // and a working HUD backend (even if the user has hidden the HUD).
    std::uint64_t mark_ready(const Candidate& c,std::uint64_t now) {
        selected_=c; if(now>lastReady_) lastReady_=now; ready_=true;
        return ++serial_;
    }
    void invalidate() { ready_=false; }
    // Present is outside the renderer mutex. A late failure from a previous
    // frame must not invalidate a newer, successful surface selection.
    void report(std::uint64_t ticket,bool presented) {
        if(ticket && ticket==serial_ && !presented) invalidate();
    }
};

class Retry {
    Key failed_{};
    std::uint64_t since_=0;
    bool pending_=false;
public:
    bool allowed(const Key& key,std::uint64_t now) const {
        return !pending_ || !(key==failed_) || elapsed(now,since_,retry_ms);
    }
    void failed(const Key& key,std::uint64_t now) {
        failed_=key; since_=now; pending_=true;
    }
    void clear() { pending_=false; }
};
}
