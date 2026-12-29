// T001 isolated Windows SDK experiment. No input devices in synthetic mode.
#define NOMINMAX
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <winrt/base.h>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <future>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "windowsapp.lib")
#pragma comment(lib, "user32.lib")

using winrt::check_hresult;
using winrt::com_ptr;
using namespace std::chrono_literals;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

#ifdef BLOOM_ATTENDED
#include "devices.h"
#endif

struct NegotiationError { HRESULT result; };

struct Writer {
    com_ptr<IMFSinkWriter> sink;
    DWORD stream = 0;
    bool camera;
    DWORD width, height;

    Writer(const fs::path& file, bool isCamera, GUID codec = MFVideoFormat_H264)
        : camera(isCamera), width(camera ? 1280 : 1920), height(camera ? 720 : 1080) {
        com_ptr<IMFAttributes> options;
        check_hresult(MFCreateAttributes(options.put(), 1));
        check_hresult(options->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE));
        check_hresult(MFCreateSinkWriterFromURL(file.c_str(), nullptr, options.get(), sink.put()));
        auto media = [&](GUID subtype) {
            com_ptr<IMFMediaType> mt;
            check_hresult(MFCreateMediaType(mt.put()));
            check_hresult(mt->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
            check_hresult(mt->SetGUID(MF_MT_SUBTYPE, subtype));
            check_hresult(mt->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive));
            check_hresult(MFSetAttributeSize(mt.get(), MF_MT_FRAME_SIZE, width, height));
            check_hresult(MFSetAttributeRatio(mt.get(), MF_MT_FRAME_RATE, 30, 1));
            check_hresult(MFSetAttributeRatio(mt.get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1));
            return mt;
        };
        auto out = media(codec);
        check_hresult(out->SetUINT32(MF_MT_AVG_BITRATE, camera ? 3000000 : 8000000));
        auto hr = sink->AddStream(out.get(), &stream);
        if (FAILED(hr)) throw NegotiationError{hr};
        auto input = media(MFVideoFormat_NV12);
        check_hresult(input->SetUINT32(MF_MT_DEFAULT_STRIDE, width));
        hr = sink->SetInputMediaType(stream, input.get(), nullptr);
        if (FAILED(hr)) throw NegotiationError{hr};
        check_hresult(sink->BeginWriting());
    }

    void write(unsigned tick) {
        const DWORD size = width * height * 3 / 2;
        com_ptr<IMFMediaBuffer> buffer;
        check_hresult(MFCreateMemoryBuffer(size, buffer.put()));
        BYTE* p = nullptr;
        check_hresult(buffer->Lock(&p, nullptr, nullptr));
        std::memset(p, 128, size);
        const unsigned word = tick | ((tick % 150 == 60) << 10) | (camera << 11);
        for (int row = 0; row < 64; ++row)
            for (int bit = 0; bit < 12; ++bit)
                std::memset(p + width * row + 16 * bit, (word >> bit & 1) ? 235 : 16, 16);
        check_hresult(buffer->Unlock());
        check_hresult(buffer->SetCurrentLength(size));

        com_ptr<IMFSample> sample;
        check_hresult(MFCreateSample(sample.put()));
        check_hresult(sample->AddBuffer(buffer.get()));
        auto pts = [](unsigned n) { return n * 10000000LL / 30; };
        const auto n = tick % 150;
        check_hresult(sample->SetSampleTime(pts(n)));
        check_hresult(sample->SetSampleDuration(pts(n + 1) - pts(n)));
        check_hresult(sink->WriteSample(stream, sample.get()));
    }
};

#include "tone.h"

static void run(bool attended) {
    const fs::path out = "bloom-media-output";
    if (!fs::create_directory(out))
        throw std::runtime_error("Use a fresh working directory");

    // Confirm that invalid media negotiation fails before touching input devices.
    bool refused = false;
    try { Writer bad(out / "unsupported.mp4", false, GUID{}); }
    catch (const NegotiationError& e) {
        std::cout << "Invalid codec refused: 0x" << std::hex << e.result << std::dec << '\n';
        refused = true;
    }
    if (!refused) throw std::runtime_error("Negative control accepted");
    {
        Writer screen(out / "check-screen.mp4", false);
        Writer camera(out / "check-camera.mp4", true);
        screen.write(0);
        camera.write(0);
        check_hresult(screen.sink->Finalize());
        check_hresult(camera.sink->Finalize());
    }
    encodeTone(out / "tone.mp4");
    std::cout << "Writer pair opened and finalized. Input devices still closed.\n";
#ifdef BLOOM_ATTENDED
    std::future<void> devices;
    if (attended) std::cout << "Start the 30 s marker movie within 4 seconds." << std::endl;
    if (attended) devices = std::async(std::launch::async, exerciseDevices);
#else
    (void)attended;
#endif
    const auto start = Clock::now();
    for (int group = 0; group < 6; ++group) {
        const auto suffix = "-" + std::to_string(group) + ".mp4";
        Writer screen(out / ("screen" + suffix), false);
        Writer camera(out / ("camera" + suffix), true);
        for (unsigned tick = group * 150; tick < (group + 1u) * 150; ++tick) {
            std::this_thread::sleep_until(start + tick * 1s / 30.0);
            screen.write(tick);
            camera.write(tick);
        }
        check_hresult(screen.sink->Finalize());
        check_hresult(camera.sink->Finalize());
        const auto elapsed = std::chrono::duration<double>(Clock::now() - start).count();
        std::cout << "Sealed group " << group << " at " << elapsed << " s" << std::endl;
    }
#ifdef BLOOM_ATTENDED
    if (attended) devices.get();
#endif
    std::cout << "Synthetic writers complete. Decode and device validation remain.\n";
}

int main(int argc, char** argv) {
    bool attended = false;
#ifdef BLOOM_ATTENDED
    attended = argc == 2 && std::string(argv[1]) == "attended";
    if (attended) {
        std::cout << "Reads primary display, sole camera, default mic and playback mix.\n"
                     "Only synthetic frames are stored. Use a dedicated test desktop.\n"
                     "Type YES to consent for this run: ";
        std::string answer;
        if (!std::getline(std::cin, answer) || answer != "YES") return 2;
    }
#endif
    if (!attended && (argc != 2 || std::string(argv[1]) != "synthetic")) return 2;
    int status = 1;
    try {
        winrt::init_apartment();
        check_hresult(MFStartup(MF_VERSION));
        try {
            run(attended);
            status = 0;
        } catch (...) {
            MFShutdown();
            throw;
        }
        check_hresult(MFShutdown());
    } catch (const NegotiationError& e) {
        std::cerr << "Codec negotiation failed: 0x" << std::hex << e.result << '\n';
        return 1;
    } catch (const winrt::hresult_error& e) {
        std::cerr << "Windows API error 0x" << std::hex << static_cast<unsigned>(e.code().value) << '\n';
        return 1;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return status;
}
