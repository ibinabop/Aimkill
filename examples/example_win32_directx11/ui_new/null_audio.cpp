#include "null_audio.h"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

#pragma comment(lib, "winmm.lib")

namespace StormAudio
{
    static constexpr int kSampleRate  = 44100;
    static constexpr int kChannels    = 2;
    static constexpr int kChunkFrames = 2048;
    static constexpr int kNumBuffers  = 4;

    struct ActiveVoice
    {
        int    variant = 0; // 0 = crack, 1 = roll
        size_t pos     = 0;
        float  gain    = 1.0f;
        float  pan     = 0.0f;
    };

    static std::atomic<bool>  g_running{ false };
    static std::atomic<bool>  g_active{ false };
    static std::atomic<bool>  g_muted{ false };
    static std::atomic<float> g_rainVol{ 0.36f };
    static std::atomic<float> g_thunderVol{ 0.90f };

    static std::vector<float> g_rainBuf;
    static std::vector<float> g_thunderBuf[2];

    static std::mutex               g_voiceMutex;
    static std::vector<ActiveVoice> g_voices;

    static std::atomic<bool>  g_threadDone{ true };
    static std::thread  g_thread;
    static HWAVEOUT     g_waveOut = nullptr;
    static std::mt19937 g_rng(0x5A17E3D1u);

    static inline float SoftClip(float x) { return std::tanh(x); }

    static float RandSigned(std::mt19937& rng)
    {
        std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
        return dist(rng);
    }

    static float Rand01(std::mt19937& rng)
    {
        std::uniform_real_distribution<float> dist(0.0f, 1.0f);
        return dist(rng);
    }

    static void SynthesizeRainBuffer()
    {
        const size_t frames = static_cast<size_t>(kSampleRate) * 8;
        g_rainBuf.assign(frames * 2, 0.0f);
        std::mt19937 rng(0x1234ABCu);

        float b0L = 0, b1L = 0, b2L = 0;
        float b0R = 0, b1R = 0, b2R = 0;
        float lpL = 0, lpR = 0;
        float hpPrevL = 0, hpPrevR = 0;
        float windLP = 0;

        for (size_t i = 0; i < frames; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
            const float twoPi = 6.2831853f;
            const float swell = 0.78f + 0.14f * std::sin(twoPi * t / 8.0f) + 0.08f * std::sin(twoPi * 2.0f * t / 8.0f + 1.1f);

            float wL = RandSigned(rng);
            float wR = RandSigned(rng);

            b0L = 0.997f * b0L + wL * 0.0290f;
            b1L = 0.985f * b1L + wL * 0.0325f;
            b2L = 0.950f * b2L + wL * 0.0480f;
            float pinkL = (b0L + b1L + b2L + wL * 0.18f) * 0.35f;

            b0R = 0.997f * b0R + wR * 0.0290f;
            b1R = 0.985f * b1R + wR * 0.0325f;
            b2R = 0.950f * b2R + wR * 0.0480f;
            float pinkR = (b0R + b1R + b2R + wR * 0.18f) * 0.35f;

            lpL += 0.24f * (pinkL - lpL);
            lpR += 0.24f * (pinkR - lpR);
            float rainL = lpL - hpPrevL * 0.35f;
            float rainR = lpR - hpPrevR * 0.35f;
            hpPrevL = lpL;
            hpPrevR = lpR;

            float windN = (wL + wR) * 0.5f;
            windLP += 0.008f * (windN - windLP);
            float wind = windLP * 0.85f * swell;

            float dropL = (Rand01(rng) < 0.0022f) ? RandSigned(rng) * 0.14f : 0.0f;
            float dropR = (Rand01(rng) < 0.0022f) ? RandSigned(rng) * 0.14f : 0.0f;

            g_rainBuf[i * 2 + 0] = (rainL * swell + wind + dropL) * 0.58f;
            g_rainBuf[i * 2 + 1] = (rainR * swell + wind + dropR) * 0.58f;
        }

        const size_t xfade = static_cast<size_t>(kSampleRate * 0.6f);
        for (size_t i = 0; i < xfade; ++i)
        {
            float a = static_cast<float>(i) / static_cast<float>(xfade);
            size_t tail = frames - xfade + i;
            g_rainBuf[i * 2 + 0] = g_rainBuf[i * 2 + 0] * a + g_rainBuf[tail * 2 + 0] * (1.0f - a);
            g_rainBuf[i * 2 + 1] = g_rainBuf[i * 2 + 1] * a + g_rainBuf[tail * 2 + 1] * (1.0f - a);
        }
        g_rainBuf.resize((frames - xfade) * 2);
    }

    static void SynthesizeThunderBuffer(int variant)
    {
        const float duration = (variant == 0) ? 6.8f : 7.8f;
        const size_t frames = static_cast<size_t>(kSampleRate * duration);
        auto& out = g_thunderBuf[variant];
        out.assign(frames * 2, 0.0f);

        std::mt19937 rng(variant == 0 ? 0xC0FFEE11u : 0xDEADBEEF2u);

        float lp1L = 0, lp2L = 0, lp3L = 0;
        float lp1R = 0, lp2R = 0, lp3R = 0;
        float crackLP_L = 0, crackLP_R = 0;
        float brownMod = 0;
        float subPhase = 0.0f;

        for (size_t i = 0; i < frames; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
            const float u = t / duration;

            brownMod = brownMod * 0.9992f + RandSigned(rng) * 0.032f;
            float rumbleMod = std::clamp(0.72f + brownMod * 1.45f, 0.18f, 1.45f);

            float boomEnv = 0.0f;
            float crackEnv = 0.0f;
            if (variant == 0)
            {
                crackEnv = (t < 0.012f) ? (t / 0.012f) : std::exp(-(t - 0.012f) * 7.8f);
                if (t > 0.20f)
                    crackEnv += 0.48f * std::exp(-(t - 0.20f) * 5.2f) * (std::min)(1.0f, (t - 0.20f) * 60.0f);

                boomEnv =
                    (std::min)(1.0f, t * 28.0f) * std::exp(-t * 0.62f) * 0.95f +
                    std::exp(-std::pow((t - 0.68f) / 0.42f, 2.0f)) * 0.72f +
                    std::exp(-std::pow((t - 1.55f) / 0.68f, 2.0f)) * 0.56f +
                    std::exp(-std::pow((t - 2.85f) / 0.95f, 2.0f)) * 0.34f +
                    std::exp(-std::pow((t - 4.30f) / 1.25f, 2.0f)) * 0.18f;
            }
            else
            {
                crackEnv = (t > 0.18f ? std::exp(-(t - 0.18f) * 3.8f) * (std::min)(1.0f, (t - 0.18f) * 18.0f) : 0.0f) * 0.55f;
                boomEnv =
                    (std::min)(1.0f, t * 6.5f) * std::exp(-t * 0.44f) * 0.65f +
                    std::exp(-std::pow((t - 1.10f) / 0.62f, 2.0f)) * 0.88f +
                    std::exp(-std::pow((t - 2.65f) / 0.95f, 2.0f)) * 0.60f +
                    std::exp(-std::pow((t - 4.45f) / 1.30f, 2.0f)) * 0.32f;
            }

            float tailFade = (u > 0.82f) ? (std::max)(0.0f, (1.0f - u) / 0.18f) : 1.0f;

            float common = RandSigned(rng);
            float nL = common * 0.58f + RandSigned(rng) * 0.42f;
            float nR = common * 0.58f + RandSigned(rng) * 0.42f;

            float cut = (variant == 0 ? 0.055f : 0.036f) * std::exp(-t * 0.48f) + 0.0068f;
            lp1L += cut * (nL - lp1L);
            lp2L += (cut * 0.85f) * (lp1L - lp2L);
            lp3L += (cut * 0.55f) * (lp2L - lp3L);

            lp1R += cut * (nR - lp1R);
            lp2R += (cut * 0.85f) * (lp1R - lp2R);
            lp3R += (cut * 0.55f) * (lp2R - lp3R);

            float crackCut = 0.24f * std::exp(-t * 2.2f) + 0.045f;
            crackLP_L += crackCut * (nL - crackLP_L);
            crackLP_R += crackCut * (nR - crackLP_R);

            float subFreq = (variant == 0 ? 54.0f : 44.0f) - 12.0f * (std::min)(1.0f, t / 3.5f);
            subPhase += 6.2831853f * subFreq / static_cast<float>(kSampleRate);
            float subWave = std::sin(subPhase) * boomEnv * (variant == 0 ? 0.30f : 0.22f);

            float rumbleL = (lp2L * 2.6f + lp3L * 4.8f) * boomEnv * rumbleMod;
            float rumbleR = (lp2R * 2.6f + lp3R * 4.8f) * boomEnv * rumbleMod;
            float crackL  = crackLP_L * crackEnv * (variant == 0 ? 1.55f : 0.65f);
            float crackR  = crackLP_R * crackEnv * (variant == 0 ? 1.55f : 0.65f);

            float pop = 0.0f;
            if (variant == 0 && t < 0.55f && Rand01(rng) < 0.015f * std::exp(-t * 4.5f))
                pop = RandSigned(rng) * 0.72f * crackEnv;

            out[i * 2 + 0] = SoftClip((rumbleL + crackL + subWave + pop) * 0.92f) * tailFade;
            out[i * 2 + 1] = SoftClip((rumbleR + crackR + subWave + pop * 0.85f) * 0.92f) * tailFade;
        }
    }

    static void AudioThreadMain()
    {
        WAVEFORMATEX wfx = {};
        wfx.wFormatTag      = WAVE_FORMAT_PCM;
        wfx.nChannels       = kChannels;
        wfx.nSamplesPerSec  = kSampleRate;
        wfx.wBitsPerSample  = 16;
        wfx.nBlockAlign     = (wfx.nChannels * wfx.wBitsPerSample) / 8;
        wfx.nAvgBytesPerSec = wfx.nSamplesPerSec * wfx.nBlockAlign;

        if (waveOutOpen(&g_waveOut, WAVE_MAPPER, &wfx, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
        {
            g_waveOut = nullptr;
            return;
        }

        std::vector<int16_t> pcmBuffers[kNumBuffers];
        WAVEHDR headers[kNumBuffers] = {};

        for (int b = 0; b < kNumBuffers; ++b)
        {
            pcmBuffers[b].assign(kChunkFrames * kChannels, 0);
            headers[b].lpData         = reinterpret_cast<LPSTR>(pcmBuffers[b].data());
            headers[b].dwBufferLength = static_cast<DWORD>(pcmBuffers[b].size() * sizeof(int16_t));
            waveOutPrepareHeader(g_waveOut, &headers[b], sizeof(WAVEHDR));
            headers[b].dwFlags |= WHDR_DONE;
        }

        size_t rainPos = 0;
        const size_t rainFrames = g_rainBuf.size() / 2;
        float masterGain = g_active.load() ? 1.0f : 0.0f;

        while (g_running.load())
        {
            bool wroteAny = false;
            for (int b = 0; b < kNumBuffers; ++b)
            {
                if (!(headers[b].dwFlags & WHDR_DONE))
                    continue;

                wroteAny = true;
                auto& dst = pcmBuffers[b];

                const float targetMaster = (g_active.load() && !g_muted.load()) ? 1.0f : 0.0f;
                const float rVol = g_rainVol.load();
                const float tVol = g_thunderVol.load();

                std::lock_guard<std::mutex> lock(g_voiceMutex);

                for (int i = 0; i < kChunkFrames; ++i)
                {
                    masterGain += (targetMaster - masterGain) * 0.00075f;

                    float mixL = 0.0f;
                    float mixR = 0.0f;

                    if (rainFrames > 0)
                    {
                        mixL += g_rainBuf[rainPos * 2 + 0] * rVol;
                        mixR += g_rainBuf[rainPos * 2 + 1] * rVol;
                        rainPos = (rainPos + 1) % rainFrames;
                    }

                    for (size_t v = 0; v < g_voices.size(); )
                    {
                        auto& voice = g_voices[v];
                        const auto& buf = g_thunderBuf[voice.variant & 1];
                        const size_t totalFrames = buf.size() / 2;

                        if (voice.pos >= totalFrames)
                        {
                            g_voices.erase(g_voices.begin() + static_cast<ptrdiff_t>(v));
                            continue;
                        }

                        float gainL = voice.gain * tVol * (std::min)(1.0f, 1.0f - voice.pan);
                        float gainR = voice.gain * tVol * (std::min)(1.0f, 1.0f + voice.pan);
                        mixL += buf[voice.pos * 2 + 0] * gainL;
                        mixR += buf[voice.pos * 2 + 1] * gainR;
                        voice.pos++;
                        ++v;
                    }

                    mixL = SoftClip(mixL * masterGain);
                    mixR = SoftClip(mixR * masterGain);

                    dst[i * 2 + 0] = static_cast<int16_t>(std::clamp(mixL * 32000.0f, -32767.0f, 32767.0f));
                    dst[i * 2 + 1] = static_cast<int16_t>(std::clamp(mixR * 32000.0f, -32767.0f, 32767.0f));
                }

                waveOutWrite(g_waveOut, &headers[b], sizeof(WAVEHDR));
            }

            if (!wroteAny)
                Sleep(8);
        }

        waveOutReset(g_waveOut);
        for (int b = 0; b < kNumBuffers; ++b)
            waveOutUnprepareHeader(g_waveOut, &headers[b], sizeof(WAVEHDR));
        waveOutClose(g_waveOut);
        g_waveOut = nullptr;
        g_threadDone.store(true);
    }

    bool Init()
    {
        if (g_running.load())
            return true;

        SynthesizeRainBuffer();
        SynthesizeThunderBuffer(0);
        SynthesizeThunderBuffer(1);

        g_running.store(true);
        g_threadDone.store(false);
        g_thread = std::thread(AudioThreadMain);
        return true;
    }

    void Shutdown()
    {
        if (!g_running.load())
            return;

        g_active.store(false);
        g_muted.store(true);
        g_running.store(false);

        // Wait briefly for clean waveOut close; detach if audio driver stalls so window never freezes
        for (int i = 0; i < 25 && !g_threadDone.load(); ++i)
            Sleep(10);

        if (g_thread.joinable())
        {
            if (g_threadDone.load())
                g_thread.join();
            else
                g_thread.detach();
        }
    }

    void SetActive(bool active)
    {
        g_active.store(active);
    }

    void SetMuted(bool muted)
    {
        g_muted.store(muted);
    }

    bool IsMuted()
    {
        return g_muted.load();
    }

    void SetVolumes(float rainVol, float thunderVol)
    {
        g_rainVol.store(std::clamp(rainVol, 0.0f, 1.0f));
        g_thunderVol.store(std::clamp(thunderVol, 0.0f, 1.0f));
    }

    void TriggerThunder(int variant)
    {
        if (!g_active.load())
            return;

        std::lock_guard<std::mutex> lock(g_voiceMutex);
        if (g_voices.size() >= 4)
            g_voices.erase(g_voices.begin());

        ActiveVoice v;
        v.variant = variant & 1;
        v.pos     = 0;
        v.gain    = 0.85f + Rand01(g_rng) * 0.25f;
        v.pan     = RandSigned(g_rng) * 0.25f;
        g_voices.push_back(v);
    }
}
