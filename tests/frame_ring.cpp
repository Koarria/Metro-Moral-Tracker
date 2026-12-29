#include "frame_ring.h"
#include <cassert>
#include <limits>
int main(){
    using frame_ring::Ring;
    Ring ring;
    assert(!ring.ready(0));
    assert(!ring.configure(1));
    assert(!ring.configure(9));
    assert(ring.configure(3));
    assert(ring.ready(0)&&ring.slot()==0);
    assert(ring.submitted(1)&&ring.slot()==1);
    assert(ring.ready(0)&&ring.submitted(2)&&ring.slot()==2);
    assert(ring.ready(0)&&ring.submitted(3)&&ring.slot()==0);
    assert(!ring.ready(0)&&ring.ready(1));
    assert(ring.last()==3);
    assert(ring.submitted(4)&&ring.slot()==1);
    assert(!ring.ready(1)&&ring.ready(2)&&ring.last()==4);
    assert(!ring.ready(std::numeric_limits<std::uint64_t>::max()));
    assert(ring.configure(2)&&ring.ready(0)&&ring.last()==0&&ring.slot()==0);
}
