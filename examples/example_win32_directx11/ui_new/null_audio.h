#pragma once

namespace StormAudio
{
    bool Init();
    void Shutdown();
    void SetActive(bool active);
    void SetMuted(bool muted);
    bool IsMuted();
    void SetVolumes(float rainVol, float thunderVol);
    void TriggerThunder(int variant = 0);
}
