#include "export.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace bloom::delivery;

bool fixture(Time n,Frame& f) {
    f.timeUs=n*1000000/30;
    f.firstSample=n*1600;
    f.rgba.resize(1920*1080*4);
    // F2 trim [1,5) at 30fps. Luma identifies the global input tick.
    memset(f.rgba.data(),int(30+n),f.rgba.size());
    f.stereo.resize(3200);
    for(int i=0;i<1600;i++) {
        auto tone=.5*sin(i*2*3.14159265/40);
        f.stereo[i*2]=n<60?tone:0;
        f.stereo[i*2+1]=n>=60?tone:0;
    }
    return true;
}

void test() {
    auto root=fs::current_path()/"cases";
    auto project=root/"source.bloom";
    assert(fs::create_directories(project));
    std::ofstream(project/"original")<<"preserve";
    auto out=root/"screen.mp4";
    Request r{project,out,100000,false,1000000};
    fs::path left;
    auto active=[](Phase,Time,Time){return false;};
    auto reject=[&](Failure expected,auto poll) {
        try {save(r,fixture,poll,left); assert(false);}
        catch(Failure why) {if(why!=expected) throw;}
        assert(left.empty());
        for(auto& entry:fs::directory_iterator(root)) assert(entry.path().extension()!=L".partial");
        std::string s;
        std::ifstream(project/"original")>>s;
        assert(s=="preserve");
    };
    r.target=project/"bad.mp4";
    reject(Failure::path,active);
    r.target=root/"bad:stream.mp4";
    reject(Failure::path,active);
    assert(fs::create_directory(project/"child"));
    r.target=project/"child"/"bad.mp4";
    reject(Failure::path,active);
    r.target=out;
    r.audio=true;
    for(int delta:{-2,2}) {
        auto malformed=[&](Time n,Frame& f){
            fixture(n,f);
            if(n==2) f.stereo.resize(3200+delta);
            return true;
        };
        try { save(r,malformed,active,left); assert(false); }
        catch(Failure why) { assert(why==Failure::invalid && left.empty() && !fs::exists(out)); }
    }
    r.audio=false;
    int flush=0;
    reject(Failure::cancelled,[&](Phase p,Time,Time){return p==Phase::flush && ++flush==2;});
    reject(Failure::space,[](Phase p,Time n,Time){
        if(p==Phase::encode && n==1) throw Failure::space;
        return false;
    });
    assert(!fs::exists(out));
    reject(Failure::publish,[&](Phase p,Time,Time){
        if(p==Phase::publish) std::ofstream(out)<<"old";
        return false;
    });
    std::string old;
    std::ifstream(out)>>old;
    assert(old=="old");
    fs::rename(out,root/"old");
    r.durationUs=4000000;
    save(r,fixture,active,left);
    r.audio=true;
    r.target=root/"mix.mp4";
    save(r,fixture,active,left);
}

int main() {
    try {
        winrt::init_apartment();
        check_hresult(MFStartup(MF_VERSION));
        test();
        check_hresult(MFShutdown());
    } catch(Failure f) {std::cerr<<"Failure "<<int(f); return 1;}
    catch(winrt::hresult_error const& e) {std::cerr<<"HRESULT "<<std::hex<<unsigned(e.code().value); return 1;}
}
