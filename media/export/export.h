#pragma once
#include "encode.h"

namespace bloom::delivery {
struct Frame {
    Time timeUs{},firstSample{};
    std::vector<BYTE> rgba;
    std::vector<double> stereo;
    bool clipped{};
};

// Full-range Rec.709 RGB to limited-range NV12. Average chroma over each 2x2 block.
inline void convert(const Frame& f,std::vector<BYTE>& pixels) {
    constexpr int width=1920, area=width*1080;
    require(f.rgba.size()==4*area);
    for(int y=0;y<1080;y+=2) for(int x=0;x<width;x+=2) {
        int pos=y*width+x, u=0,v=0;
        for(int i:{pos,pos+1,pos+width,pos+width+1}) {
            auto p=&f.rgba[4*i];
            int r=p[0],g=p[1],b=p[2];
            pixels[i]=BYTE(16+((2991*r+10064*g+1016*b+8192)>>14));
            u+=-1649*r-5547*g+7196*b;
            v+=7196*r-6536*g-660*b;
        }
        int offset=area+y/2*width+x;
        pixels[offset]=BYTE(128+((u+32768)>>16));
        pixels[offset+1]=BYTE(128+((v+32768)>>16));
    }
}

enum class Phase { encode, flush, check, publish };
struct Request {
    fs::path project,target;
    Time durationUs;
    bool audio;
};

// One serial COM/MF worker and a provider already pinned to the saved revision.
// Poll returns true on cancellation. On failure report any nonempty leftover path locally.
template<class Pull,class Poll>
bool save(Request r,Pull pull,Poll poll,fs::path& leftover) {
    leftover.clear();
    require(r.durationUs>0 && r.durationUs<=(INT64_MAX-1000000)/48000);
    auto count=(r.durationUs*30+999999)/1000000;
    Directory project(r.project), parent(r.target.parent_path(),&project.id);
    auto name=r.target.filename().wstring();
    require(name.find(L'\0')==name.npos && r.target.extension()==L".mp4" && name.find_first_of(L":*?\"<>|")==name.npos &&
            r.target.native().size()<MAX_PATH,Failure::path);
    constexpr Time reserve=512LL<<20;
    auto space=[&](Time need) {
        ULARGE_INTEGER free{};
        require(GetDiskFreeSpaceExW(r.target.parent_path().c_str(),&free,nullptr,nullptr) &&
                free.QuadPart>=uint64_t(reserve+need),Failure::space);
    };
    space(((r.durationUs+999999)/1000000)*(r.audio?1224000:1200000));
    GUID id{}; check_hresult(CoCreateGuid(&id));
    wchar_t suffix[40]{}; StringFromGUID2(id,suffix,40);
    auto tmp=r.target.parent_path()/(std::wstring(suffix)+L".partial");
    auto file=std::make_shared<handle>();
    HANDLE h=CreateFileW(tmp.c_str(),GENERIC_READ|GENERIC_WRITE|DELETE,0,nullptr,
                         CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    require(h!=INVALID_HANDLE_VALUE,Failure::path);
    file->attach(h);
    try {
        auto stop=[&](Phase phase,Time n) { require(!poll(phase,n,count),Failure::cancelled); };
        auto output=bytes(file);
        Video writer(output.get(),r.audio);
        std::vector<BYTE> pixels(1920*1080*3/2);
        Frame f;
        bool clipped=false;
        Time samples=0;
        for(Time n=0;n<count;++n) {
            stop(Phase::encode,n);
            if(n%30==0) space(0);
            require(pull(n,f) && f.timeUs==n*1000000/30);
            convert(f,pixels);
            writer.write(writer.stream,pixels.data(),DWORD(pixels.size()),Video::pts(n),Video::pts(n+1));
            if(!r.audio) continue;
            require(f.firstSample==samples && f.stereo.size()%2==0 && f.stereo.size()<=3202);
            clipped|=f.clipped;
            std::vector<int16_t> pcm;
            for(double s:f.stereo) {
                require(std::isfinite(s) && std::abs(s)<=1);
                pcm.push_back(int16_t(std::round(s*32767)));
            }
            if(!pcm.empty()) {
                Time next=samples+pcm.size()/2;
                writer.write(writer.sound,pcm.data(),DWORD(pcm.size()*2),Video::pts(samples,48000),Video::pts(next,48000));
                samples=next;
            }
        }
        require(!r.audio || (samples>0 && std::abs(samples-r.durationUs*48000/1000000)<=1));
        stop(Phase::flush,count);
        writer.finish();
        check_hresult(output->Flush());
        output=nullptr;
        require(FlushFileBuffers(h),Failure::space);
        stop(Phase::flush,count);
        Video::verify(bytes(file).get(),count,r.audio,[&]{stop(Phase::check,count);});
        space(0);
        stop(Phase::publish,count);
        publish(h,r.target);
        return clipped;
    } catch (...) {
        FILE_DISPOSITION_INFO disposition{TRUE};
        if(!SetFileInformationByHandle(h,FileDispositionInfo,&disposition,sizeof disposition))
            leftover=tmp;
        throw;
    }
}
}
