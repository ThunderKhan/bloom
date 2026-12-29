#include "frame.h"
#include "mix.h"
#include <cassert>
int main() {
    int64_t cues[]{0,0}, focus[]{0};
    double box[]{.5,.5,.22}, xy[]{.5,.5}, out[32]{};
    assert(render_plan(0,100,0,0,0,cues,2,box,3,focus,1,xy,2,out,32)==1);
    assert(out[2]==1920);
    assert(render_mix(0,100,0,1,1,1.,0,1.,xy,2,box,0,out,2)==1);
    assert(out[1]==.5);
}
