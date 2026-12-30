#include "pipeline.hpp"
#include "record_session.h"
#include "record_clock.h"
#include "record_focus.h"
#include <cassert>
#include <cstdio>
int main() {
    int64_t v[16]{};
    v[7]=1;
    for (int op=1;op<=4;op++) assert(record_command(v,16,op,0));
    assert(record_command(v,16,5,1000000) && v[5]==1000000);
    assert(record_time(2,1000000,30,0)==30);
    double xy[2]{};
    assert(record_point(1,0,1,200,100,400,200,0,xy,2) && xy[0]==.5);
    puts("Session, clock and focus bridges linked");
}

