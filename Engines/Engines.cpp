#include "Engines.h"
namespace fx
{
std::unique_ptr<EngineVoice> createEngineVoice (int e)
{
    switch (e) { case 0: return makeImpact(); case 1: return makeResonator(); case 2: return makeGranular();
                 case 3: return makeNoiseGlitch(); case 4: return makeSynthPercussion(); default: return makeTexture(); }
}
}
