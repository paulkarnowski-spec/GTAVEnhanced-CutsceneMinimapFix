// Port of the cutscene clock from ThirteenAG's GTAV.FusionFix (Cutscenes.ixx), GPL-3.0.
// Cutscenes run on the audio position, which only moves in mixer blocks. The time follows the
// game's frame step instead and is pulled towards the audio position.
#pragma once
#include <cstdint>
#include <cmath>
namespace CutsceneClock {
constexpr float ResyncSeconds = 0.25f;  // the audio jumped, or the game hitched
constexpr float PullSeconds = 0.5f;
constexpr int TimeOffset = 0xBF4, StateOffset = 0xC30, SkippingState = 9;  // Enhanced
inline float* pTimeStep = nullptr;
inline float fLastTime = 0.0f;
inline float Update(uintptr_t manager, float audio) {
    const float time = *reinterpret_cast<float*>(manager + TimeOffset);
    const int state = *reinterpret_cast<int*>(manager + StateOffset);
    const float next = time + *pTimeStep;
    const float error = audio - next;
    if (state == SkippingState || time < fLastTime || std::fabs(error) > ResyncSeconds) fLastTime = audio;
    else fLastTime = next + *pTimeStep * error / PullSeconds;
    return fLastTime;
}
}
