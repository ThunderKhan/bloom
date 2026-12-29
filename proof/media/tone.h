// Synthetic 30 s soundtrack with 100 ms bursts at the video flash times.
#pragma once
#include <cmath>

static void encodeTone(const fs::path& path) {
    com_ptr<IMFSinkWriter> sink;
    check_hresult(MFCreateSinkWriterFromURL(path.c_str(), nullptr, nullptr, sink.put()));
    auto audio = [](GUID subtype, UINT32 bytesPerSecond) {
        com_ptr<IMFMediaType> type;
        check_hresult(MFCreateMediaType(type.put()));
        check_hresult(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio));
        check_hresult(type->SetGUID(MF_MT_SUBTYPE, subtype));
        check_hresult(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2));
        check_hresult(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000));
        check_hresult(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16));
        check_hresult(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bytesPerSecond));
        return type;
    };
    auto compressed = audio(MFAudioFormat_AAC, 20000);
    DWORD stream = 0;
    check_hresult(sink->AddStream(compressed.get(), &stream));
    auto pcm = audio(MFAudioFormat_PCM, 192000);
    check_hresult(pcm->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 4));
    check_hresult(sink->SetInputMediaType(stream, pcm.get(), nullptr));
    check_hresult(sink->BeginWriting());

    constexpr DWORD size = 480 * 4;
    for (int block = 0; block < 3000; ++block) {
        com_ptr<IMFMediaBuffer> buf;
        check_hresult(MFCreateMemoryBuffer(size, buf.put()));
        BYTE* bytes = nullptr;
        check_hresult(buf->Lock(&bytes, nullptr, nullptr));
        short samples[960] = {};
        if (block % 500 >= 200 && block % 500 < 210) {
            for (int i = 0; i < 480; ++i)
                samples[i * 2] = samples[i * 2 + 1] =
                    static_cast<short>(16000 * std::sin(i * 6.283185307179586 / 48));
        }
        std::memcpy(bytes, samples, size);
        check_hresult(buf->Unlock());
        check_hresult(buf->SetCurrentLength(size));
        com_ptr<IMFSample> sample;
        check_hresult(MFCreateSample(sample.put()));
        check_hresult(sample->AddBuffer(buf.get()));
        check_hresult(sample->SetSampleTime(block * 100000LL));
        check_hresult(sample->SetSampleDuration(100000));
        check_hresult(sink->WriteSample(stream, sample.get()));
    }
    check_hresult(sink->Finalize());
}
