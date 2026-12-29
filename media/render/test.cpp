#include "pull.h"
#include "../../store/groups/groups.h"
#include <cassert>
#include <iostream>

using namespace bloom::render;

void generate(const fs::path& root) {
    using namespace bloom::groups;
    Take writer(root,{true,1,0});
    for (int part=0;part<2;++part) {
        writer.begin();
        if (part==0) writer.event({0,0,Kind::Bubble});
        else {
            writer.event({2000000,0,Kind::Split});
            writer.event({3000000,0,Kind::Focus,.5,.5});
        }
        const int firstFrame=part ? 60 : 0;
        const int endFrame=part ? 180 : 60;
        Bytes screen(1920*1080*3/2,128), camera(1280*720*3/2,128);
        memset(camera.data(),235,1280*720);
        for (int i=firstFrame;i<endFrame;++i) {
            memset(screen.data(),30+i,1920*1080);
            for (int y=0;y<1080;++y) memset(screen.data()+1920*y,16,240);
            writer.frame(false,i,screen);
            writer.frame(true,i,camera);
        }
        std::vector<int16_t> audio((endFrame-firstFrame)*1600);
        for (size_t j=0;j<audio.size();++j) audio[j]=j%48<24 ? 8192 : -8192;
        writer.audio(false,firstFrame*1600,audio);
        writer.seal(part ? 6000000 : 2000000,part ? Take::End::Stop : Take::End::Pause);
    }
    writer.complete();
}

void check(const fs::path& root) {
    Revision r{root,{{0,2000000},{2000000,6000000}},1000000,5000000,true,false,
        {1,2.0,false},{},{0,1,2000000,3},{3000000},{.915625,.85,.22,.5,.5,.22},{.5,.5}};
    Renderer renderer(r,true);
    Scrubber scrub;
    auto old=scrub.request(), newest=scrub.request();
    assert(scrub.publish(old,{})==Result::stale && !scrub.take());
    std::vector<int> landmarks{0,29,30,33,36,60,66,102,119};
    std::vector<Bytes> reference;
    Frame frame;
    auto red=[&](int x,int y){return frame.rgba[(1920*y+x)*4];};
    for (int n=0;n<120;++n) {
        require(renderer.pull(n,frame)==Result::ready);
        assert(frame.timeUs==n*1000000LL/30 && frame.firstSample==n*1600);
        assert(frame.stereo.size()==3200 && !frame.clipped);
        for (int j=0;j<1600;++j) {
            double expected=(n*1600+j)%48<24 ? .5 : -.5;
            assert(frame.stereo[j*2]==expected && frame.stereo[j*2+1]==expected);
        }
        if (std::find(landmarks.begin(),landmarks.end(),n)==landmarks.end()) continue;
        reference.push_back(frame.rgba);
        if (n==0) {
            assert(red(1758,918)>245 && red(1645,810)<80);
            assert(red(1637,918)<80 && red(1642,918)>245);
        }
        if (n==33) assert(red(1200,540)>155 && red(1200,540)<190);
        if (n>=36) {
            assert(red(1200,540)>245 && red(1200,10)==0);
            assert(std::abs(red(480,540)-(44+n)*255/219)<6);
        }
        if (n==66) assert(red(10,540)>110);
        if (n==102) assert(red(10,540)<6);
    }
    assert(renderer.pull(120,frame)==Result::end && frame.rgba.empty());
    for (int k:{8,1,5,0,7,3,6,2,4}) {
        require(renderer.pull(landmarks[k],frame)==Result::ready);
        assert(reference[k]==frame.rgba);
        for (int j=0;j<1600;++j) {
            double expected=(landmarks[k]*1600+j)%48<24 ? .5 : -.5;
            assert(frame.stereo[j*2]==expected && frame.stereo[j*2+1]==expected);
        }
    }
    assert(scrub.publish(newest,std::move(frame))==Result::ready);
    assert(scrub.publish(old,{})==Result::stale);
    assert(scrub.take()->timeUs==1200000 && !scrub.take());

    // Rec.709 limited red, green, blue, black, white. Exact input avoids codec noise.
    Compositor gpu(true);
    double plan[32]{};
    plan[14]=1920; plan[15]=1080; plan[26]=plan[27]=plan[28]=1;
    Bytes bars(1920*1080*3/2);
    const int colors[][3]={{63,102,240},{173,42,26},{32,240,118},{16,128,128},{235,128,128}};
    for(int x=0;x<1920;x+=2) {
        auto v=colors[x/384];
        bars[x]=bars[x+1]=BYTE(v[0]);
        bars[1920*1080+x]=BYTE(v[1]);
        bars[1920*1080+x+1]=BYTE(v[2]);
    }
    auto rgb=gpu.compose(plan,bars,{});
    for(int i=0;i<5;++i) for(int c=0;c<3;++c)
        assert(std::abs(rgb[i*384*4+c]-((i==c || i==4)?255:0))<=3);

    r.root/="missing";
    Renderer bad(r,true);
    assert(bad.pull(0,frame)==Result::unavailable && frame.rgba.empty());
    assert(bad.pull(1,frame)==Result::unavailable);
    puts("F2 linear frames, random seeks, stereo, mask, zoom, matte, Rec.709 and failure checks passed");
}

int wmain(int argc,wchar_t** argv) {
    assert(argc==2);
    try {
        winrt::init_apartment();
        check_hresult(MFStartup(MF_VERSION));
        auto root=fs::path(argv[1])/"synthetic.bloom";
        generate(root);
        puts("Generated two groups");
        check(root);
        check_hresult(MFShutdown());
        return 0;
    } catch(const winrt::hresult_error& e) { std::cerr<<std::hex<<e.code().value<<'\n'; }
      catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; }
      catch(...) { std::cerr<<"Group preparation failed\n"; }
    return 1;
}
