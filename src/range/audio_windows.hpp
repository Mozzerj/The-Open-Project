// windows.cpp uses this file to deliver mixed stereo blocks to Windows.
// It uses the sound mixer for samples and XAudio2 for device playback.
#pragma once
#include <objbase.h>
#include <xaudio2.h>
#include "sound.hpp"

namespace top::range {
// Stream interleaved stereo blocks in submission order. The four slots
// remain owned by XAudio2 until consumed. Calls run on the client thread.
class Audio {
    IXAudio2* engine{};
    IXAudio2MasteringVoice* master{};
    IXAudio2SourceVoice* voice{};
    std::array<Mixer::Block,4> buffers{};
    std::size_t next{};
    bool silent{};
    HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
public:
    Mixer mixer;
    Audio() {
        if (FAILED(com) || FAILED(XAudio2Create(&engine,0,XAUDIO2_DEFAULT_PROCESSOR))) return;
        if (FAILED(engine->CreateMasteringVoice(&master))) return;
        WAVEFORMATEX format{WAVE_FORMAT_PCM,2,sampleRate,sampleRate*4,4,16,0};
        if (FAILED(engine->CreateSourceVoice(&voice,&format))) return;
        if (FAILED(voice->Start())) {
            voice->DestroyVoice();
            voice=nullptr;
        }
    }
    Audio(const Audio&)=delete;
    Audio& operator=(const Audio&)=delete;
    bool available() const { return voice!=nullptr; }
    void mute(bool muted) {
        if (!voice || muted==silent) return;
        silent=muted;
        master->SetVolume(silent ? 0.f : 1.f);
        if (silent) mixer.clear();
    }
    void update(const Player& listener) {
        stream([&](Mixer::Block& block){ mixer.mix(listener,block); });
    }
    template<class Fill> void stream(Fill fill) {
        if (!voice || silent) return;
        XAUDIO2_VOICE_STATE state{};
        voice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
        for (auto queued=state.BuffersQueued;queued<buffers.size();++queued) {
            auto& block=buffers[next];
            fill(block);
            XAUDIO2_BUFFER buffer{};
            buffer.AudioBytes=UINT32(block.size()*sizeof(block[0]));
            buffer.pAudioData=reinterpret_cast<const BYTE*>(block.data());
            if (FAILED(voice->SubmitSourceBuffer(&buffer))) break;
            next=(next+1)%buffers.size();
        }
    }
    ~Audio() {
        if (voice) voice->DestroyVoice();
        if (master) master->DestroyVoice();
        if (engine) engine->Release();
        if (SUCCEEDED(com)) CoUninitialize();
    }
};
} // namespace top::range
