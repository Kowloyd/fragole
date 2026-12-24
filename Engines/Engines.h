#pragma once
#include "EngineVoice.h"
namespace fx
{
std::unique_ptr<EngineVoice> makeImpact();
std::unique_ptr<EngineVoice> makeResonator();
std::unique_ptr<EngineVoice> makeGranular();
std::unique_ptr<EngineVoice> makeNoiseGlitch();
std::unique_ptr<EngineVoice> makeSynthPercussion();
std::unique_ptr<EngineVoice> makeTexture();
}
