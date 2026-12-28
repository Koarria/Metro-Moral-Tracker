#include "render_surface.h"
#include <cassert>
#include <iostream>
using namespace render_surface;
int main() {
    const Candidate intro{{1,10,100},1920ull*1080,true};
    const Candidate menu{{2,10,100},2560ull*1440,true};
    const Candidate sameSize{{3,10,100},1920ull*1080,true};
    const Candidate auxiliary{{4,20,100},1920ull*1080,false};
    const Candidate newWindow{{5,30,200},2560ull*1440,true};
    const Candidate reusedAddress{{1,10,200},1920ull*1080,true};
    Selection pick;
    assert(pick.accepts(intro,1,false,false));
    auto first=pick.mark_ready(intro,1);
    // New game back buffer on the same window, larger than the intro.
    assert(pick.accepts(menu,2,true,true));
    auto second=pick.mark_ready(menu,2);
    assert(!pick.accepts(intro,3,true,true)); // no ping-pong back to small video
    assert(!pick.accepts(auxiliary,3,true,true));
    pick.report(first,false); // late failed Present cannot drop the new selection
    assert(pick.ready()&&pick.key()==menu.key);
    pick.report(second,false);
    assert(!pick.ready()&&pick.accepts(sameSize,3,true,true));

    // Same-size chain replaces the intro; at most stale_ms until reacquisition.
    pick.mark_ready(intro,1000);
    assert(!pick.accepts(sameSize,1001,true,true));
    assert(!pick.accepts(sameSize,1000+stale_ms-1,true,true));
    assert(pick.accepts(sameSize,1000+stale_ms,true,true));
    pick.mark_ready(sameSize,1000+stale_ms);
    assert(!pick.accepts(intro,1000+stale_ms+1,true,true));
    // Fresh alternate focused window, hidden/destroyed old window, device change
    // even if the COM address is reused.
    assert(pick.accepts(newWindow,1000+stale_ms+1,true,false));
    assert(pick.accepts(newWindow,1000+stale_ms+1,false,true));
    pick.mark_ready(intro,2000);
    assert(pick.accepts(reusedAddress,2000+stale_ms,true,true));
    // Resize in place never waits for timeout; new buffer size is retained.
    auto resized=intro; resized.pixels=2560ull*1440;
    assert(pick.accepts(resized,2001,true,true));
    pick.mark_ready(resized,2001);
    assert(!pick.accepts(sameSize,2002,true,true));
    // Hidden HUD still marks a viable frame; invalid/test candidates don't.
    Candidate empty{};
    assert(!pick.accepts(empty,9999,false,false));
    auto hidden=pick.mark_ready(resized,2100);
    assert(!pick.accepts(sameSize,2101,true,true));
    pick.report(hidden,true);
    assert(pick.ready());
    // Repeated frames update the idle deadline.
    for(unsigned i=0;i<100;++i){
        auto t=3000ull+i*16;
        pick.mark_ready(menu,t);
        assert(!pick.accepts(auxiliary,t+1,true,true));
    }
    assert(pick.accepts(auxiliary,3000+99*16+stale_ms,true,true));
    Retry retry;
    assert(retry.allowed(menu.key,0));
    retry.failed(menu.key,100);
    assert(!retry.allowed(menu.key,100+retry_ms-1));
    assert(retry.allowed(menu.key,100+retry_ms));
    assert(retry.allowed(newWindow.key,101)); // never poisons other chain
    retry.clear(); assert(retry.allowed(menu.key,101));
    std::cout<<"Renderer surface selection, handover, resize, failure and retry tests passed\n";
}
