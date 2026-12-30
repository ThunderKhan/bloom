#pragma once
#include "file.h"
namespace bloom::delivery {
struct Video {
    com_ptr<IMFSinkWriter> sink;
    DWORD stream = 0;
    DWORD sound{};
    static constexpr int width=1920, height=1080;
    Video(IMFByteStream* output,bool audio) {
        com_ptr<IMFAttributes> options;
        check_hresult(MFCreateAttributes(options.put(), 3));
        check_hresult(options->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4));
        check_hresult(options->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE));
        // Even the shortest pause group can consist of a single frame.
        check_hresult(options->SetUINT32(MF_LOW_LATENCY, TRUE));
        check_hresult(MFCreateSinkWriterFromURL(nullptr, output, options.get(), sink.put()));
        auto media = [&](GUID subtype) {
            com_ptr<IMFMediaType> mt;
            check_hresult(MFCreateMediaType(mt.put()));
            check_hresult(mt->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video));
            check_hresult(mt->SetGUID(MF_MT_SUBTYPE, subtype));
            check_hresult(mt->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive));
            check_hresult(MFSetAttributeSize(mt.get(), MF_MT_FRAME_SIZE, width, height));
            check_hresult(MFSetAttributeRatio(mt.get(), MF_MT_FRAME_RATE, 30, 1));
            check_hresult(MFSetAttributeRatio(mt.get(), MF_MT_PIXEL_ASPECT_RATIO, 1, 1));
            check_hresult(mt->SetUINT32(MF_MT_YUV_MATRIX,MFVideoTransferMatrix_BT709));
            check_hresult(mt->SetUINT32(MF_MT_VIDEO_PRIMARIES,MFVideoPrimaries_BT709));
            check_hresult(mt->SetUINT32(MF_MT_TRANSFER_FUNCTION,MFVideoTransFunc_709));
            check_hresult(mt->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE,MFNominalRange_16_235));
            return mt;
        };
        auto out = media(MFVideoFormat_H264);
        check_hresult(out->SetUINT32(MF_MT_AVG_BITRATE, 8000000));
        check_hresult(sink->AddStream(out.get(), &stream));
        auto input = media(MFVideoFormat_NV12);
        check_hresult(input->SetUINT32(MF_MT_DEFAULT_STRIDE, width));
        check_hresult(sink->SetInputMediaType(stream, input.get(), nullptr));
        if(audio) {
            auto format=[](bool compressed) {
                com_ptr<IMFMediaType> type;
                check_hresult(MFCreateMediaType(type.put()));
                check_hresult(type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio));
                check_hresult(type->SetGUID(MF_MT_SUBTYPE,compressed?MFAudioFormat_AAC:MFAudioFormat_PCM));
                check_hresult(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS,2));
                check_hresult(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,48000));
                check_hresult(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16));
                check_hresult(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND,compressed?20000:192000));
                if(!compressed) check_hresult(type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT,4));
                return type;
            };
            check_hresult(sink->AddStream(format(true).get(),&sound));
            check_hresult(sink->SetInputMediaType(sound,format(false).get(),nullptr));
        }
        check_hresult(sink->BeginWriting());
    }

    static Time pts(Time n,int hz=30) {
        return n/hz*10000000 + n%hz*10000000/hz;
    }

    void write(DWORD track,const void* source,DWORD size,Time start,Time end) {
        com_ptr<IMFMediaBuffer> buffer;
        check_hresult(MFCreateMemoryBuffer(size, buffer.put()));
        BYTE* data{};
        check_hresult(buffer->Lock(&data, nullptr, nullptr));
        std::memcpy(data, source, size);
        check_hresult(buffer->Unlock());
        check_hresult(buffer->SetCurrentLength(size));
        com_ptr<IMFSample> sample;
        check_hresult(MFCreateSample(sample.put()));
        check_hresult(sample->AddBuffer(buffer.get()));
        check_hresult(sample->SetSampleTime(start));
        check_hresult(sample->SetSampleDuration(end-start));
        check_hresult(sink->WriteSample(track, sample.get()));
    }

    void finish() {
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
    }

    template<class Poll>
    static void verify(IMFByteStream* input,Time count,bool audio,Poll poll) {
        com_ptr<IMFSourceReader> reader;
        check_hresult(MFCreateSourceReaderFromByteStream(input,nullptr,reader.put()));
        com_ptr<IMFMediaType> extra;
        require(reader->GetNativeMediaType(audio?2:1,0,extra.put())==MF_E_INVALIDSTREAMNUMBER);
        if(audio) {
            auto a=DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
            check_hresult(reader->GetNativeMediaType(a,0,extra.put()));
            GUID codec{};
            check_hresult(extra->GetGUID(MF_MT_SUBTYPE,&codec));
            require(codec==MFAudioFormat_AAC && MFGetAttributeUINT32(extra.get(),MF_MT_AUDIO_NUM_CHANNELS,0)==2 &&
                    MFGetAttributeUINT32(extra.get(),MF_MT_AUDIO_SAMPLES_PER_SECOND,0)==48000);
            check_hresult(reader->SetStreamSelection(a,FALSE));
        }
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
        for (Time i = 0; i <= count; ++i) {
            poll();
            com_ptr<IMFSample> frame;
            DWORD flags{};
            Time time{};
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
    }
};
}
