#pragma once
#define NOMINMAX
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <winrt/base.h>
#include <filesystem>
#include <span>
#include <format>
#include <string>
#include <cstdint>
#include <cstring>

namespace bloom::groups {
namespace fs = std::filesystem;
using winrt::check_hresult;
using winrt::com_ptr;
using std::string;
using Tick = int64_t;

enum class Fault { Busy, InvalidProject, DiskLow, Encode, InvalidState, NoVideoTick };
inline void require(bool ok, Fault fault = Fault::Encode) {
    if (!ok) throw fault;
}

struct File {
    winrt::handle h;
    explicit File(const fs::path& path, DWORD mode = CREATE_NEW,
                  DWORD rights = GENERIC_WRITE) {
        HANDLE raw = CreateFileW(path.c_str(), rights, 0, nullptr, mode,
                                 FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (raw == INVALID_HANDLE_VALUE)
            throw GetLastError() == ERROR_SHARING_VIOLATION ? Fault::Busy : Fault::Encode;
        h.attach(raw);
        BY_HANDLE_FILE_INFORMATION info{};
        require(GetFileInformationByHandle(raw, &info) && info.nNumberOfLinks == 1 &&
                !(info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT), Fault::InvalidProject);
    }
    void write(const void* bytes, DWORD size) {
        DWORD written = 0;
        require(WriteFile(h.get(), bytes, size, &written, nullptr) && written == size);
    }
    void write(const string& s) { write(s.data(), static_cast<DWORD>(s.size())); }
    Tick flush() {
        LARGE_INTEGER size{};
        require(FlushFileBuffers(h.get()) && GetFileSizeEx(h.get(), &size));
        return size.QuadPart;
    }
};

struct Video {
    com_ptr<IMFSinkWriter> sink;
    DWORD stream = 0;
    DWORD width, height;
    int count = 0;

    Video(const fs::path& file, bool camera)
        : width(camera ? 1280 : 1920), height(camera ? 720 : 1080) {
        com_ptr<IMFByteStream> output;
        check_hresult(MFCreateFile(MF_ACCESSMODE_READWRITE, MF_OPENMODE_FAIL_IF_EXIST,
                                    MF_FILEFLAGS_NONE, file.c_str(), output.put()));
        com_ptr<IMFAttributes> options;
        check_hresult(MFCreateAttributes(options.put(), 3));
        check_hresult(options->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4));
        check_hresult(options->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE));
        // Even the shortest pause group can consist of a single frame.
        check_hresult(options->SetUINT32(MF_LOW_LATENCY, TRUE));
        check_hresult(MFCreateSinkWriterFromURL(nullptr, output.get(), options.get(), sink.put()));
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
        auto out = media(MFVideoFormat_H264);
        check_hresult(out->SetUINT32(MF_MT_AVG_BITRATE, camera ? 3000000 : 8000000));
        check_hresult(sink->AddStream(out.get(), &stream));
        auto input = media(MFVideoFormat_NV12);
        check_hresult(input->SetUINT32(MF_MT_DEFAULT_STRIDE, width));
        check_hresult(sink->SetInputMediaType(stream, input.get(), nullptr));
        check_hresult(sink->BeginWriting());
    }

    static Tick pts(int n) { return n * 10000000LL / 30; }

    void write(std::span<const BYTE> nv12) {
        const DWORD size = width * height * 3 / 2;
        require(nv12.size() == size && count < 150);
        com_ptr<IMFMediaBuffer> buffer;
        check_hresult(MFCreateMemoryBuffer(size, buffer.put()));
        BYTE* data{};
        check_hresult(buffer->Lock(&data, nullptr, nullptr));
        std::memcpy(data, nv12.data(), size);
        check_hresult(buffer->Unlock());
        check_hresult(buffer->SetCurrentLength(size));
        com_ptr<IMFSample> sample;
        check_hresult(MFCreateSample(sample.put()));
        check_hresult(sample->AddBuffer(buffer.get()));
        check_hresult(sample->SetSampleTime(pts(count)));
        check_hresult(sample->SetSampleDuration(pts(count + 1) - pts(count)));
        check_hresult(sink->WriteSample(stream, sample.get()));
        ++count;
    }

    Tick finish(const fs::path& path) {
        // WriteSample can return before a cold sink has accepted its first
        // frame. Give pending work a bounded chance to reach the MP4 muxer.
        // Encoders with lookahead may deliver only on Finalize, so always
        // drain and validate the actual decoded count below.
        const auto start = GetTickCount64();
        MF_SINK_WRITER_STATISTICS stats{};
        stats.cb = sizeof stats;
        do {
            check_hresult(sink->GetStatistics(stream, &stats));
            if (stats.qwNumSamplesProcessed) break;
            Sleep(2);
        } while (GetTickCount64() - start < 250);
        check_hresult(sink->NotifyEndOfSegment(stream));
        check_hresult(sink->Finalize());
        sink = nullptr;
        auto bytes = File(path, OPEN_EXISTING).flush();
        require(bytes > 0);
        // Reopen without any encoder state. Bound the read loop to the planned window.
        com_ptr<IMFSourceReader> reader;
        check_hresult(MFCreateSourceReaderFromURL(path.c_str(), nullptr, reader.put()));
        constexpr DWORD video = static_cast<DWORD>(MF_SOURCE_READER_FIRST_VIDEO_STREAM);
        com_ptr<IMFMediaType> type;
        check_hresult(reader->GetNativeMediaType(video, 0, type.put()));
        GUID codec{};
        UINT32 w{}, h{};
        check_hresult(type->GetGUID(MF_MT_SUBTYPE, &codec));
        check_hresult(MFGetAttributeSize(type.get(), MF_MT_FRAME_SIZE, &w, &h));
        require(codec == MFVideoFormat_H264 && w == width && h == height);
        type = nullptr;
        check_hresult(MFCreateMediaType(type.put()));
        check_hresult(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
        check_hresult(type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12));
        check_hresult(reader->SetCurrentMediaType(video, nullptr, type.get()));
        for (int i = 0; i <= count; ++i) {
            com_ptr<IMFSample> frame;
            DWORD flags{};
            Tick time{};
            check_hresult(reader->ReadSample(video, 0, nullptr, &flags, &time, frame.put()));
            require(!(flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_STREAMTICK)));
            if (i == count) {
                require(!frame && (flags & MF_SOURCE_READERF_ENDOFSTREAM));
                break;
            }
            DWORD length{};
            require(frame && time >= pts(i) - 1000 && time <= pts(i) + 1000);
            check_hresult(frame->GetTotalLength(&length));
            require(length >= width * height * 3 / 2);
        }
        return bytes;
    }
};

// Little-endian Windows PCM16. Patch sizes only after the exact tick count is known.
struct Wave {
    File file;
    DWORD channels, count = 0;
    Wave(const fs::path& path, DWORD n) : file(path), channels(n) {
        char blank[44]{};
        file.write(blank, sizeof blank);
    }
    void write(std::span<const int16_t> pcm) {
        require(!pcm.empty() && pcm.size() % channels == 0 &&
                pcm.size() / channels <= 240000 - count);
        file.write(pcm.data(), static_cast<DWORD>(pcm.size_bytes()));
        count += static_cast<DWORD>(pcm.size() / channels);
    }
    Tick finish() {
        const DWORD size = count * channels * 2;
        const DWORD header[] = {0x46464952, size + 36, 0x45564157, 0x20746d66,
            16, (channels << 16) | 1, 48000, 96000 * channels,
            (16u << 16) | (2 * channels), 0x61746164, size};
        require(SetFilePointerEx(file.h.get(), {}, nullptr, FILE_BEGIN));
        file.write(header, sizeof header);
        require(file.flush() == 44 + size);
        file.h.close();
        return 44 + size;
    }
};
}
