#pragma once
#include <objbase.h>
#include <xaudio2.h>
#include "sound.hpp"

namespace top::range {
// Voices reference immutable PCM until destroyed. Never block the frame
// waiting for playback, including when there is no default output device.
class Audio {
    IXAudio2* engine{};
    IXAudio2MasteringVoice* master{};
    std::array<IXAudio2SourceVoice*,16> voices{};
    std::array<Clip,static_cast<std::size_t>(Cue::count)> clips;
    bool silent{};
    HRESULT com=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
public:
    Audio() {
        if (FAILED(com) || FAILED(XAudio2Create(&engine))) return;
        if (FAILED(engine->CreateMasteringVoice(&master))) return;
        WAVEFORMATEX format{WAVE_FORMAT_PCM,1,sampleRate,sampleRate*2,2,16,0};
        for (std::size_t i=0;i<clips.size();++i) clips[i]=synthesize(static_cast<Cue>(i));
        for (auto& voice:voices) {
            if (FAILED(engine->CreateSourceVoice(&voice,&format))) break;
            if (FAILED(voice->Start())) {
                voice->DestroyVoice();
                voice=nullptr;
                break;
            }
        }
    }
    Audio(const Audio&)=delete;
    Audio& operator=(const Audio&)=delete;
    bool available() const { return voices.front()!=nullptr; }
    void mute(bool muted) {
        if (master && muted!=silent && SUCCEEDED(master->SetVolume(muted ? 0.f : 1.f)))
            silent=muted;
    }
    void play(Cue cue,float gain) {
        for (auto voice:voices) {
            if (!voice) return;
            XAUDIO2_VOICE_STATE state{};
            voice->GetState(&state,XAUDIO2_VOICE_NOSAMPLESPLAYED);
            if (state.BuffersQueued) continue;
            const Clip& clip=clips[static_cast<std::size_t>(cue)];
            XAUDIO2_BUFFER buffer{};
            buffer.Flags=XAUDIO2_END_OF_STREAM;
            buffer.AudioBytes=UINT32(clip.size()*sizeof(clip[0]));
            buffer.pAudioData=reinterpret_cast<const BYTE*>(clip.data());
            voice->SetVolume(gain);
            voice->SubmitSourceBuffer(&buffer);
            return;
        }
    }
    ~Audio() {
        for (auto voice:voices) if (voice) voice->DestroyVoice();
        if (master) master->DestroyVoice();
        if (engine) engine->Release();
        if (SUCCEEDED(com)) CoUninitialize();
    }
};
} // namespace top::range
