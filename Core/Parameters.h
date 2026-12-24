#pragma once
// Single source of truth for every parameter. Each X-macro row creates the enum
// index the DSP reads AND the ID, range, default, unit and label used by the
// host, GUI, presets and tests, so they can never drift apart.
// Rows are append-only: IDs are the preset format. Never rename or reuse one.
#include "Common.h"
#include <string>
#include <string_view>

namespace fx
{
//        id          name               min    max    default centre  unit   choices
#define FX_COMMON(X) \
 X(on,        "On",               0,1,1,0,"b","") \
 X(volume,    "Volume",          -60,12,-6,-12,"dB","") \
 X(pan,       "Pan",             -1,1,0,0,"","") \
 X(tune,      "Tune",            -48,48,0,0,"st","") \
 X(fine,      "Fine Tune",       -100,100,0,0,"ct","") \
 X(attack,    "Attack",           0,5,0,0.3f,"s","") \
 X(decay,     "Decay",            0.005f,30,2,1.5f,"s","") \
 X(sustain,   "Sustain",          0,1,1,0,"","") \
 X(release,   "Release",          0.005f,20,0.4f,0.6f,"s","") \
 X(oneShot,   "One-Shot",         0,1,1,0,"b","") \
 X(velSens,   "Velocity",         0,1,0.7f,0,"","") \
 X(keyTrack,  "Key Tracking",     0,1,1,0,"","") \
 X(keyLow,    "Key Zone Low",     0,127,0,0,"n","") \
 X(keyHigh,   "Key Zone High",    0,127,127,0,"n","") \
 X(filter,    "Filter",           0,3,0,0,"c","Off|Low-Pass|Band-Pass|High-Pass") \
 X(cutoff,    "Cutoff",           20,20000,8000,1000,"Hz","") \
 X(reso,      "Filter Resonance", 0.5f,12,0.7f,3,"Q","") \
 X(filterVel, "Velocity > Cutoff",-1,1,0,0,"","") \
 X(filterMod, "Wheel > Cutoff",  -1,1,0,0,"","") \
 X(filterAT,  "Aftertouch > Cutoff",-1,1,0,0,"","") \
 X(mute,      "Mute",             0,1,0,0,"b","") \
 X(solo,      "Solo",             0,1,0,0,"b","") \
 X(output,    "Output",           0,1,0,0,"c","Main|Individual") \
 X(air,       "Air",              0,1,0,0,"","") \
 X(loCut,     "Lo Cut",           20,8000,20,400,"Hz","") \
 X(hiCut,     "Hi Cut",           200,20000,20000,3000,"Hz","") \
 X(sendRev,   "Reverb Send",      0,1,0,0,"","") \
 X(sendDly,   "Delay Send",       0,1,0,0,"","") \
 X(lock,      "Sound Lock",       0,1,0,0,"b","") \
 X(ins1Type,  "Insert 1",         0,13,0,0,"c","Off|Saturation|Tape|Clipper|Bitcrush|Wavefold|Ring Mod|Freq Shift|Pitch Shift|Short Delay|Transient|Compressor|Stutter|Reverse") \
 X(ins1A,     "Insert 1 Amount",  0,1,0.5f,0,"","") \
 X(ins1B,     "Insert 1 Color",   0,1,0.5f,0,"","") \
 X(ins1Mix,   "Insert 1 Mix",     0,1,1,0,"","") \
 X(ins2Type,  "Insert 2",         0,13,0,0,"c","Off|Saturation|Tape|Clipper|Bitcrush|Wavefold|Ring Mod|Freq Shift|Pitch Shift|Short Delay|Transient|Compressor|Stutter|Reverse") \
 X(ins2A,     "Insert 2 Amount",  0,1,0.5f,0,"","") \
 X(ins2B,     "Insert 2 Color",   0,1,0.5f,0,"","") \
 X(ins2Mix,   "Insert 2 Mix",     0,1,1,0,"","") \
 X(route,     "Route To",         0,6,0,0,"c","Main|Impact|Resonator|Granular|Noise / Glitch|Synth Percussion|Texture") \
 X(fbAmt,     "Feedback",         0,0.95f,0,0,"","") \
 X(fbTime,    "Feedback Time",    0.001f,0.25f,0.02f,0.03f,"s","")

#define FX_IMPACT(X) \
 X(wave,      "Wave",             0,3,0,0,"","") \
 X(osc2,      "Osc 2 Level",      0,1,0,0,"","") \
 X(osc2Ratio, "Osc 2 Ratio",      0.25f,8,1.5f,2,"x","") \
 X(pitchStart,"Pitch Start",      0,72,30,24,"st","") \
 X(pitchEnd,  "Pitch End",       -24,24,0,0,"st","") \
 X(pitchTime, "Pitch Time",       0.002f,2,0.09f,0.2f,"s","") \
 X(pitchCurve,"Pitch Curve",      0,1,0.8f,0,"","") \
 X(transient, "Transient",        0,1,0.5f,0,"","") \
 X(transTone, "Transient Tone",   100,12000,2500,1500,"Hz","") \
 X(transTime, "Transient Decay",  0.001f,0.2f,0.02f,0.03f,"s","") \
 X(body,      "Body",             0,1,0.8f,0,"","") \
 X(bodyTime,  "Body Decay",       0.02f,12,0.7f,1,"s","") \
 X(punch,     "Punch",            0,1,0.3f,0,"","") \
 X(sub,       "Sub Level",        0,1,0.3f,0,"","") \
 X(subTime,   "Sub Decay",        0.02f,12,1,1.2f,"s","") \
 X(subOct,    "Sub Octave",       0,1,0,0,"c","Unison|-1 Octave") \
 X(noise,     "Noise Amount",     0,1,0.1f,0,"","") \
 X(noiseTime, "Noise Decay",      0.005f,6,0.15f,0.4f,"s","") \
 X(resonance, "Resonance",        0,1,0.2f,0,"","") \
 X(damping,   "Damping",          0,1,0.4f,0,"","") \
 X(drive,     "Drive",            0,1,0.15f,0,"","") \
 X(bright,    "Brightness",       0,1,0.6f,0,"","") \
 X(layers,    "Layered Hits",     1,12,1,0,"i","") \
 X(layerTime, "Layer Spacing",    0.002f,0.2f,0.012f,0.03f,"s","") \
 X(reverse,   "Reverse Time",     0,6,0,1,"s","")

#define FX_MODELS "Gong|Tam-Tam|Tubular Bell|Metal Plate|Metal Bar|Steel Drum|Anvil|Cymbal|Suspended Metal|Woodblock|Temple Block|Log Drum|Slit Drum|Marimba|Glass Bowl|Glass Bell|Ceramic|Crystal|Spring|Industrial Pipe|Cable|Mechanical|Scraped Metal|Drum Membrane|Timpani|Frame Drum|Hand Drum|Tunable Membrane"
#define FX_RESONATOR(X) \
 X(model1,    "Model 1",          0,27,25,0,"c",FX_MODELS) \
 X(model2,    "Model 2",          0,27,3,0,"c",FX_MODELS) \
 X(model3,    "Model 3",          0,27,23,0,"c",FX_MODELS) \
 X(level1,    "Level 1",          0,1,1,0,"","") \
 X(level2,    "Level 2",          0,1,0,0,"","") \
 X(level3,    "Level 3",          0,1,0,0,"","") \
 X(tune2,     "Tune 2",          -36,36,7,0,"st","") \
 X(tune3,     "Tune 3",          -36,36,-12,0,"st","") \
 X(exciter,   "Excitation",       0,5,2,0,"c","Impulse|Noise|Mallet|Bow|Friction|Pluck") \
 X(excTime,   "Excitation Time",  0,1,0.35f,0,"","") \
 X(excHard,   "Hardness",         0,1,0.5f,0,"","") \
 X(inharm,    "Inharmonicity",    0,2,1,0,"","") \
 X(resonance, "Resonance",        0,1,0.5f,0,"","") \
 X(ring,      "Resonator Decay",  0.05f,8,1,1,"x","") \
 X(damping,   "Damping",          0,1,0.3f,0,"","") \
 X(material,  "Material",         0,1,0.6f,0,"","") \
 X(strike,    "Strike Position",  0.02f,0.98f,0.31f,0,"","") \
 X(stiffness, "Stiffness",        0,1,0.05f,0,"","") \
 X(bright,    "Brightness",       0,1,0.6f,0,"","") \
 X(density,   "Modal Density",    0,1,0.7f,0,"","") \
 X(distrib,   "Modal Distribution",-1,1,0,0,"","") \
 X(spread,    "Stereo Spread",    0,1,0.6f,0,"","") \
 X(tonal,     "Tonality",         0,1,1,0,"","")

#define FX_GRANULAR(X) \
 X(source,    "Grain Source",     0,5,0,0,"c","Oscillator|Noise|FM|Resonator|Transient|Impulse") \
 X(sourceMix, "Source Scatter",   0,1,0,0,"","") \
 X(size,      "Grain Size",       0.001f,0.5f,0.03f,0.06f,"s","") \
 X(density,   "Grain Density",    0.5f,200,20,25,"/s","") \
 X(position,  "Grain Position",   0,1,0.4f,0,"","") \
 X(posRnd,    "Position Random",  0,1,0.3f,0,"","") \
 X(pitch,     "Grain Pitch",     -36,36,0,0,"st","") \
 X(pitchRnd,  "Pitch Random",     0,36,5,0,"st","") \
 X(shape,     "Grain Envelope",   0,1,0.2f,0,"","") \
 X(grainPan,  "Grain Pan",       -1,1,0,0,"","") \
 X(spread,    "Grain Spread",     0,1,0.7f,0,"","") \
 X(reverse,   "Reverse Probability",0,1,0,0,"","") \
 X(spray,     "Spray",            0,1,0.2f,0,"","") \
 X(freeze,    "Freeze",           0,1,0,0,"b","") \
 X(scatter,   "Scatter",          0,1,0.3f,0,"","") \
 X(cloud,     "Cloud Density",    1,8,1,0,"i","") \
 X(distrib,   "Grain Distribution",0,2,1,0,"c","Even|Stochastic|Bouncing") \
 X(cluster,   "Grain Clustering", 0,1,0,0,"","") \
 X(sync,      "Grain Sync",       0,6,0,0,"c","Free|1/4|1/8|1/8T|1/16|1/16T|1/32") \
 X(mod,       "Grain Modulation", 0,1,0.3f,0,"","")

#define FX_NOISES "White|Pink|Brown|Coloured|Band-Limited|Digital Impulses|Random Pulse|Electrical Burst|Crackle|Stochastic"
#define FX_GLITCH(X) \
 X(sourceA,   "Source A",         0,9,0,0,"c",FX_NOISES) \
 X(sourceB,   "Source B",         0,9,8,0,"c",FX_NOISES) \
 X(mix,       "A/B Mix",          0,1,0.3f,0,"","") \
 X(tone,      "Tone",             50,16000,3000,1500,"Hz","") \
 X(width,     "Bandwidth",        0,1,0.5f,0,"","") \
 X(rate,      "Event Rate",       1,2000,80,120,"/s","") \
 X(bodyTime,  "Burst Decay",      0.002f,12,0.18f,0.6f,"s","") \
 X(transient, "Transient",        0,1,0.3f,0,"","") \
 X(bits,      "Bit Depth",        1,16,16,8,"bit","") \
 X(srate,     "Rate Reduction",   0,1,0,0,"","") \
 X(fold,      "Wavefolder",       0,1,0,0,"","") \
 X(ring,      "Ring Amount",      0,1,0,0,"","") \
 X(ringFreq,  "Ring Frequency",   10,8000,440,600,"Hz","") \
 X(shift,     "Frequency Shift", -2000,2000,0,0,"Hz","") \
 X(dist,      "Digital Distortion",0,1,0.1f,0,"","") \
 X(stutter,   "Stutter Amount",   0,1,0,0,"","") \
 X(stutTime,  "Stutter Length",   0.002f,0.25f,0.04f,0.05f,"s","") \
 X(burst,     "Glitch Burst",     1,32,1,0,"i","") \
 X(burstRate, "Burst Rate",       4,200,24,40,"/s","") \
 X(burstAccel,"Burst Acceleration",-1,1,0,0,"","") \
 X(glitch,    "Glitch Sequencer", 0,1,0,0,"","") \
 X(glitchRate,"Glitch Rate",      1,64,12,16,"/s","") \
 X(stereo,    "Stereo",           0,1,0.4f,0,"","") \
 X(sync,      "Tempo Sync",       0,1,1,0,"b","")

#define FX_WAVES "Sine|Triangle|Saw|Square|Wavetable|Additive"
#define FX_OSC(X,N,W,R,L,F) \
 X(wave##N,  "Osc " #N " Wave",      0,5,W,0,"c",FX_WAVES) \
 X(ratio##N, "Osc " #N " Frequency", 0.05f,32,R,2,"x","") \
 X(fine##N,  "Osc " #N " Fine",      -100,100,0,0,"ct","") \
 X(phase##N, "Osc " #N " Phase",     0,1,0,0,"","") \
 X(level##N, "Osc " #N " Level",     0,1,L,0,"","") \
 X(time##N,  "Osc " #N " Decay",     0.003f,20,1,1.2f,"s","") \
 X(input##N, "Osc " #N " Mod Input", 0,4,F,0,"c","None|Osc 1|Osc 2|Osc 3|Osc 4") \
 X(pm##N,    "Osc " #N " PM Amount", 0,1,0,0,"","") \
 X(fm##N,    "Osc " #N " FM Amount", 0,1,0,0,"","") \
 X(am##N,    "Osc " #N " AM Amount", 0,1,0,0,"","") \
 X(rm##N,    "Osc " #N " Ring Mod",  0,1,0,0,"","") \
 X(fb##N,    "Osc " #N " Feedback",  0,1,0,0,"","") \
 X(sync##N,  "Osc " #N " Hard Sync", 0,1,0,0,"b","")
#define FX_SYNTH(X) \
 FX_OSC(X,1,0,1,0.8f,2) FX_OSC(X,2,0,1.41f,0,3) FX_OSC(X,3,0,2.76f,0,4) FX_OSC(X,4,0,5.4f,0,0) \
 X(table,     "Wavetable Position",0,1,0.3f,0,"","") \
 X(tableEnv,  "Wavetable Envelope",-1,1,0,0,"","") \
 X(morph,     "Harmonic Morph",   0,1,0,0,"","") \
 X(tilt,      "Harmonic Tilt",    0,1,0.4f,0,"","") \
 X(pitchAmt,  "Pitch Env Amount",-48,72,0,0,"st","") \
 X(pitchTime, "Pitch Env Time",   0.002f,2,0.05f,0.15f,"s","") \
 X(sub,       "Sub Oscillator",   0,1,0,0,"","") \
 X(noise,     "Noise Level",      0,1,0,0,"","") \
 X(noiseTime, "Noise Decay",      0.005f,5,0.15f,0.3f,"s","") \
 X(noiseTone, "Noise Tone",       100,16000,5000,2500,"Hz","") \
 X(claps,     "Clap Bursts",      1,8,1,0,"i","") \
 X(unison,    "Unison",           1,5,1,0,"i","") \
 X(detune,    "Unison Detune",    0,100,12,0,"ct","") \
 X(drive,     "Drive",            0,1,0.05f,0,"","") \
 X(h1,"Harmonic 1",0,1,1,0,"","") X(h2,"Harmonic 2",0,1,0.5f,0,"","") X(h3,"Harmonic 3",0,1,0.33f,0,"","") X(h4,"Harmonic 4",0,1,0.25f,0,"","") \
 X(h5,"Harmonic 5",0,1,0.2f,0,"","") X(h6,"Harmonic 6",0,1,0.16f,0,"","") X(h7,"Harmonic 7",0,1,0.14f,0,"","") X(h8,"Harmonic 8",0,1,0.12f,0,"","") \
 X(h9,"Harmonic 9",0,1,0,0,"","") X(h10,"Harmonic 10",0,1,0,0,"","") X(h11,"Harmonic 11",0,1,0,0,"","") X(h12,"Harmonic 12",0,1,0,0,"","") \
 X(h13,"Harmonic 13",0,1,0,0,"","") X(h14,"Harmonic 14",0,1,0,0,"","") X(h15,"Harmonic 15",0,1,0,0,"","") X(h16,"Harmonic 16",0,1,0,0,"","")

#define FX_TEXTURES "Spectral|Noise Texture|Harmonic Cloud|Resonant Drone|Granular Atmosphere|Modulated Noise|Feedback"
#define FX_TEXTURE(X) \
 X(sourceA,   "Source A",         0,6,2,0,"c",FX_TEXTURES) \
 X(sourceB,   "Source B",         0,6,3,0,"c",FX_TEXTURES) \
 X(mix,       "A/B Mix",          0,1,0.4f,0,"","") \
 X(evolution, "Evolution",        0,1,0.5f,0,"","") \
 X(density,   "Density",          0,1,0.5f,0,"","") \
 X(specSpread,"Spectral Spread",  0,1,0.5f,0,"","") \
 X(harmonicity,"Harmonicity",     0,1,0.8f,0,"","") \
 X(motion,    "Motion",           0,1,0.4f,0,"","") \
 X(motionRate,"Motion Rate",      0.02f,20,0.3f,1,"Hz","") \
 X(drift,     "Drift",            0,1,0.3f,0,"","") \
 X(length,    "Texture Length",   0.1f,30,6,5,"s","") \
 X(width,     "Stereo Width",     0,1,0.8f,0,"","") \
 X(modDepth,  "Modulation Depth", 0,1,0.3f,0,"","") \
 X(resonance, "Resonance",        0,1,0.5f,0,"","") \
 X(bright,    "Brightness",       0,1,0.5f,0,"","")

#define FX_TRACK(X) \
 X(on,        "Track On",         0,1,1,0,"b","") \
 X(pattern,   "Pattern",          1,128,1,0,"i","") \
 X(note,      "Base Note",        0,127,60,0,"n","") \
 X(velocity,  "Track Velocity",   0,1,1,0,"","") \
 X(prob,      "Track Probability",0,1,1,0,"","") \
 X(rndVel,    "Random Velocity",  0,1,0,0,"","") \
 X(rndPitch,  "Random Pitch",     0,24,0,0,"st","") \
 X(rndPan,    "Random Pan",       0,1,0,0,"","") \
 X(rndDecay,  "Random Decay",     0,1,0,0,"","") \
 X(lock,      "Generator Lock",   0,1,0,0,"b","")

#define FX_GLOBAL(X) \
 X(master,    "Master Volume",   -60,12,0,-12,"dB","") \
 X(limiter,   "Safety Limiter",   0,1,1,0,"b","") \
 X(tempo,     "Tempo",            20,300,120,0,"bpm","") \
 X(hostSync,  "Follow Host",      0,1,1,0,"b","") \
 X(seqRun,    "Sequencer Run",    0,1,0,0,"b","") \
 X(songMode,  "Arrangement Mode", 0,1,0,0,"b","") \
 X(seed,      "Seed",             0,9999,1,0,"i","") \
 X(voiceMode, "Voice Mode",       0,2,0,0,"c","Polyphonic|Monophonic|Unison") \
 X(polyphony, "Polyphony",        1,16,16,0,"i","") \
 X(priority,  "Voice Stealing",   0,2,0,0,"c","Oldest|Quietest|Keep Lowest Note") \
 X(uniVoices, "Unison Voices",    2,8,3,0,"i","") \
 X(uniDetune, "Unison Detune",    0,100,15,0,"ct","") \
 X(glide,     "Glide",            0,4,0,0.3f,"s","") \
 X(bendRange, "Bend Range",       0,24,2,0,"st","") \
 X(variation, "Voice Variation",  0,1,0.15f,0,"","") \
 X(genComplex,"Complexity",       0,1,0.5f,0,"","") \
 X(genDensity,"Density",          0,1,0.45f,0,"","") \
 X(genGroove, "Groove",           0,1,0.3f,0,"","") \
 X(genRandom, "Randomness",       0,1,0.3f,0,"","") \
 X(genStable, "Rhythmic Stability",0,1,0.7f,0,"","") \
 X(genVary,   "Variation",        0,1,0.3f,0,"","") \
 X(genSync,   "Syncopation",      0,1,0.3f,0,"","") \
 X(genRepeat, "Repetition",       0,1,0.6f,0,"","") \
 X(genHuman,  "Humanization",     0,1,0.2f,0,"","") \
 X(genPoly,   "Polymeter",        0,1,0,0,"","") \
 X(genTrip,   "Triplets",         0,1,0,0,"","") \
 X(meter,     "Time Signature",   0,12,0,0,"c","4/4|2/4|3/4|5/4|6/4|7/4|3/8|5/8|6/8|7/8|9/8|11/8|12/8") \
 X(meterFit,  "Fit To Bar",       0,2,0,0,"c","Auto|Always|Off") \
 X(speed,     "Pattern Speed",    0,2,1,0,"c","1/2x|1x|2x") \
 X(evoAmount, "Evolve Intensity", 0,1,0,0,"","") \
 X(evoSpeed,  "Evolve Speed",     0,1,0.5f,0,"","") \
 X(evoVary,   "Evolve Variation", 0,1,0.4f,0,"","") \
 X(evoStable, "Evolve Stability", 0,1,0.6f,0,"","")

#define FX_EFFECTS(X) \
 X(revMode,   "Reverb Mode",      0,6,2,0,"c","Room|Chamber|Hall|Plate|Shimmer|Infinite|Experimental") \
 X(revSize,   "Reverb Size",      0,1,0.5f,0,"","") \
 X(revDecay,  "Reverb Decay",     0.1f,30,2.5f,3,"s","") \
 X(revPre,    "Reverb Pre-Delay", 0,0.25f,0.012f,0.04f,"s","") \
 X(revDiff,   "Reverb Diffusion", 0,1,0.75f,0,"","") \
 X(revDamp,   "Reverb Damping",   0,1,0.35f,0,"","") \
 X(revMod,    "Reverb Modulation",0,1,0.3f,0,"","") \
 X(revWidth,  "Reverb Width",     0,1.5f,1,0,"","") \
 X(revFreeze, "Reverb Freeze",    0,1,0,0,"b","") \
 X(revLevel,  "Reverb Level",    -60,12,0,-12,"dB","") \
 X(dlyMode,   "Delay Mode",       0,6,1,0,"c","Stereo|Ping Pong|Multi-Tap|Tape|Granular|Rhythmic|Feedback Matrix") \
 X(dlySync,   "Delay Sync",       0,11,6,0,"c","Free|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16.|1/16|1/16T|1/32") \
 X(dlyTime,   "Delay Time",       0.005f,2,0.375f,0.3f,"s","") \
 X(dlyFb,     "Delay Feedback",   0,1.1f,0.4f,0,"","") \
 X(dlyTone,   "Delay Filter",     200,18000,6500,3000,"Hz","") \
 X(dlyMod,    "Delay Modulation", 0,1,0.1f,0,"","") \
 X(dlyDiff,   "Delay Diffusion",  0,1,0,0,"","") \
 X(dlyWidth,  "Delay Width",      0,1.5f,1,0,"","") \
 X(dlyRev,    "Delay > Reverb",   0,1,0.15f,0,"","") \
 X(dlyLevel,  "Delay Level",     -60,12,0,-12,"dB","")

#define FX_MOD(X) \
 X(shape1,"LFO 1 Shape",0,8,0,0,"c","Sine|Triangle|Saw|Reverse Saw|Square|Pulse|Random|Sample & Hold|Custom") \
 X(lsync1,"LFO 1 Sync",0,14,7,0,"c","Free|8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(rate1,"LFO 1 Rate",0.01f,40,1,2,"Hz","") \
 X(phase1,"LFO 1 Phase",0,1,0,0,"","") \
 X(shape2,"LFO 2 Shape",0,8,0,0,"c","Sine|Triangle|Saw|Reverse Saw|Square|Pulse|Random|Sample & Hold|Custom") \
 X(lsync2,"LFO 2 Sync",0,14,4,0,"c","Free|8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(rate2,"LFO 2 Rate",0.01f,40,1,2,"Hz","") \
 X(phase2,"LFO 2 Phase",0,1,0,0,"","") \
 X(shape3,"LFO 3 Shape",0,8,0,0,"c","Sine|Triangle|Saw|Reverse Saw|Square|Pulse|Random|Sample & Hold|Custom") \
 X(lsync3,"LFO 3 Sync",0,14,10,0,"c","Free|8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(rate3,"LFO 3 Rate",0.01f,40,1,2,"Hz","") \
 X(phase3,"LFO 3 Phase",0,1,0,0,"","") \
 X(shape4,"LFO 4 Shape",0,8,0,0,"c","Sine|Triangle|Saw|Reverse Saw|Square|Pulse|Random|Sample & Hold|Custom") \
 X(lsync4,"LFO 4 Sync",0,14,2,0,"c","Free|8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(rate4,"LFO 4 Rate",0.01f,40,1,2,"Hz","") \
 X(phase4,"LFO 4 Phase",0,1,0,0,"","") \
 X(a1,"ADSR 1 Attack",0,10,0.01f,0.5f,"s","") \
 X(dd1,"ADSR 1 Decay",0.005f,20,0.4f,1,"s","") \
 X(ss1,"ADSR 1 Sustain",0,1,0,0,"","") \
 X(r1,"ADSR 1 Release",0.005f,20,0.3f,1,"s","") \
 X(a2,"ADSR 2 Attack",0,10,0.01f,0.5f,"s","") \
 X(dd2,"ADSR 2 Decay",0.005f,20,0.4f,1,"s","") \
 X(ss2,"ADSR 2 Sustain",0,1,0,0,"","") \
 X(r2,"ADSR 2 Release",0.005f,20,0.3f,1,"s","") \
 X(a3,"ADSR 3 Attack",0,10,0.01f,0.5f,"s","") \
 X(dd3,"ADSR 3 Decay",0.005f,20,0.4f,1,"s","") \
 X(ss3,"ADSR 3 Sustain",0,1,0,0,"","") \
 X(r3,"ADSR 3 Release",0.005f,20,0.3f,1,"s","") \
 X(a4,"ADSR 4 Attack",0,10,0.01f,0.5f,"s","") \
 X(dd4,"ADSR 4 Decay",0.005f,20,0.4f,1,"s","") \
 X(ss4,"ADSR 4 Sustain",0,1,0,0,"","") \
 X(r4,"ADSR 4 Release",0.005f,20,0.3f,1,"s","") \
 X(a5,"ADSR 5 Attack",0,10,0.01f,0.5f,"s","") \
 X(dd5,"ADSR 5 Decay",0.005f,20,0.4f,1,"s","") \
 X(ss5,"ADSR 5 Sustain",0,1,0,0,"","") \
 X(r5,"ADSR 5 Release",0.005f,20,0.3f,1,"s","") \
 X(a6,"ADSR 6 Attack",0,10,0.01f,0.5f,"s","") \
 X(dd6,"ADSR 6 Decay",0.005f,20,0.4f,1,"s","") \
 X(ss6,"ADSR 6 Sustain",0,1,0,0,"","") \
 X(r6,"ADSR 6 Release",0.005f,20,0.3f,1,"s","") \
 X(d1,"Decay 1 Time",0.005f,20,0.05f,0.6f,"s","") \
 X(dc1,"Decay 1 Curve",0,1,0.3f,0,"","") \
 X(d2,"Decay 2 Time",0.005f,20,0.12f,0.6f,"s","") \
 X(dc2,"Decay 2 Curve",0,1,0.3f,0,"","") \
 X(d3,"Decay 3 Time",0.005f,20,0.3f,0.6f,"s","") \
 X(dc3,"Decay 3 Curve",0,1,0.3f,0,"","") \
 X(d4,"Decay 4 Time",0.005f,20,0.8f,0.6f,"s","") \
 X(dc4,"Decay 4 Curve",0,1,0.3f,0,"","") \
 X(d5,"Decay 5 Time",0.005f,20,2,0.6f,"s","") \
 X(dc5,"Decay 5 Curve",0,1,0.3f,0,"","") \
 X(d6,"Decay 6 Time",0.005f,20,5,0.6f,"s","") \
 X(dc6,"Decay 6 Curve",0,1,0.3f,0,"","") \
 X(rrate1,"Random 1 Rate",0,13,6,0,"c","8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(rsm1,"Random 1 Smooth",0,1,0,0,"","") \
 X(rrate2,"Random 2 Rate",0,13,3,0,"c","8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(rsm2,"Random 2 Smooth",0,1,0.5f,0,"","") \
 X(rrate3,"Random 3 Rate",0,13,9,0,"c","8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(rsm3,"Random 3 Smooth",0,1,0,0,"","") \
 X(rrate4,"Random 4 Rate",0,13,2,0,"c","8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(rsm4,"Random 4 Smooth",0,1,1,0,"","") \
 X(shRate,"Sample & Hold Rate",0,13,9,0,"c","8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(stepRate,"Step Rate",0,13,11,0,"c","8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(stepLen,"Step Length",1,16,16,0,"i","") \
 X(s1,"Step 1",-1,1,0,0,"","") \
 X(s2,"Step 2",-1,1,0,0,"","") \
 X(s3,"Step 3",-1,1,0,0,"","") \
 X(s4,"Step 4",-1,1,0,0,"","") \
 X(s5,"Step 5",-1,1,0,0,"","") \
 X(s6,"Step 6",-1,1,0,0,"","") \
 X(s7,"Step 7",-1,1,0,0,"","") \
 X(s8,"Step 8",-1,1,0,0,"","") \
 X(s9,"Step 9",-1,1,0,0,"","") \
 X(s10,"Step 10",-1,1,0,0,"","") \
 X(s11,"Step 11",-1,1,0,0,"","") \
 X(s12,"Step 12",-1,1,0,0,"","") \
 X(s13,"Step 13",-1,1,0,0,"","") \
 X(s14,"Step 14",-1,1,0,0,"","") \
 X(s15,"Step 15",-1,1,0,0,"","") \
 X(s16,"Step 16",-1,1,0,0,"","") \
 X(folSrc,"Follower Input",0,6,0,0,"c","Main|Impact|Resonator|Granular|Noise / Glitch|Synth Percussion|Texture") \
 X(folAtt,"Follower Attack",0.0005f,0.5f,0.005f,0.02f,"s","") \
 X(folRel,"Follower Release",0.005f,3,0.15f,0.2f,"s","") \
 X(clkRate,"Clock Rate",0,13,6,0,"c","8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(clkWidth,"Clock Width",0,1,0.5f,0,"","") \
 X(genRate,"Generative Rate",0,13,9,0,"c","8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(genChange,"Generative Change",0,1,0.15f,0,"","") \
 X(c1,"Custom Point 1",-1,1,0.000f,0,"","") \
 X(c2,"Custom Point 2",-1,1,0.545f,0,"","") \
 X(c3,"Custom Point 3",-1,1,0.707f,0,"","") \
 X(c4,"Custom Point 4",-1,1,0.532f,0,"","") \
 X(c5,"Custom Point 5",-1,1,0.400f,0,"","") \
 X(c6,"Custom Point 6",-1,1,0.532f,0,"","") \
 X(c7,"Custom Point 7",-1,1,0.707f,0,"","") \
 X(c8,"Custom Point 8",-1,1,0.545f,0,"","") \
 X(c9,"Custom Point 9",-1,1,0.000f,0,"","") \
 X(c10,"Custom Point 10",-1,1,-0.545f,0,"","") \
 X(c11,"Custom Point 11",-1,1,-0.707f,0,"","") \
 X(c12,"Custom Point 12",-1,1,-0.532f,0,"","") \
 X(c13,"Custom Point 13",-1,1,-0.400f,0,"","") \
 X(c14,"Custom Point 14",-1,1,-0.532f,0,"","") \
 X(c15,"Custom Point 15",-1,1,-0.707f,0,"","") \
 X(c16,"Custom Point 16",-1,1,-0.545f,0,"","") \
 X(amt1,"Mod 1 Amount",-1,1,0,0,"","") \
 X(amt2,"Mod 2 Amount",-1,1,0,0,"","") \
 X(amt3,"Mod 3 Amount",-1,1,0,0,"","") \
 X(amt4,"Mod 4 Amount",-1,1,0,0,"","") \
 X(amt5,"Mod 5 Amount",-1,1,0,0,"","") \
 X(amt6,"Mod 6 Amount",-1,1,0,0,"","") \
 X(amt7,"Mod 7 Amount",-1,1,0,0,"","") \
 X(amt8,"Mod 8 Amount",-1,1,0,0,"","") \
 X(amt9,"Mod 9 Amount",-1,1,0,0,"","") \
 X(amt10,"Mod 10 Amount",-1,1,0,0,"","") \
 X(amt11,"Mod 11 Amount",-1,1,0,0,"","") \
 X(amt12,"Mod 12 Amount",-1,1,0,0,"","") \
 X(amt13,"Mod 13 Amount",-1,1,0,0,"","") \
 X(amt14,"Mod 14 Amount",-1,1,0,0,"","") \
 X(amt15,"Mod 15 Amount",-1,1,0,0,"","") \
 X(amt16,"Mod 16 Amount",-1,1,0,0,"","") \
 X(amt17,"Mod 17 Amount",-1,1,0,0,"","") \
 X(amt18,"Mod 18 Amount",-1,1,0,0,"","") \
 X(amt19,"Mod 19 Amount",-1,1,0,0,"","") \
 X(amt20,"Mod 20 Amount",-1,1,0,0,"","") \
 X(amt21,"Mod 21 Amount",-1,1,0,0,"","") \
 X(amt22,"Mod 22 Amount",-1,1,0,0,"","") \
 X(amt23,"Mod 23 Amount",-1,1,0,0,"","") \
 X(amt24,"Mod 24 Amount",-1,1,0,0,"","") \
 X(amt25,"Mod 25 Amount",-1,1,0,0,"","") \
 X(amt26,"Mod 26 Amount",-1,1,0,0,"","") \
 X(amt27,"Mod 27 Amount",-1,1,0,0,"","") \
 X(amt28,"Mod 28 Amount",-1,1,0,0,"","") \
 X(amt29,"Mod 29 Amount",-1,1,0,0,"","") \
 X(amt30,"Mod 30 Amount",-1,1,0,0,"","") \
 X(amt31,"Mod 31 Amount",-1,1,0,0,"","") \
 X(amt32,"Mod 32 Amount",-1,1,0,0,"","")

#define FX_MORPH(X) \
 X(amount,    "Morph Amount",     0,1,0,0,"","") \
 X(x,         "Morph X",          0,1,0,0,"","") \
 X(y,         "Morph Y",          0,1,0,0,"","") \
 X(wander,    "Random Morph",     0,1,0,0,"","") \
 X(wanderRate,"Random Morph Rate",0,13,2,0,"c","8/1|4/1|2/1|1/1|1/2|1/4.|1/4|1/4T|1/8.|1/8|1/8T|1/16|1/16T|1/32") \
 X(rhythm,    "Morph Rhythm",     0,1,0,0,"b","")

#define FX_MASTER(X) \
 X(loGain,    "Low Gain",        -12,12,0,0,"dB","") \
 X(loFreq,    "Low Frequency",    40,500,110,140,"Hz","") \
 X(midGain,   "Mid Gain",        -12,12,0,0,"dB","") \
 X(midFreq,   "Mid Frequency",    200,8000,1200,1200,"Hz","") \
 X(midQ,      "Mid Width",        0.3f,5,0.8f,1.2f,"Q","") \
 X(hiGain,    "High Gain",       -12,12,0,0,"dB","") \
 X(hiFreq,    "High Frequency",   2000,16000,7500,6000,"Hz","") \
 X(width,     "Stereo Width",     0,2,1,0,"","") \
 X(monoBelow, "Mono Below",       20,400,20,120,"Hz","") \
 X(glue,      "Glue Compressor",  0,1,0,0,"","")

#define FX_ENUM(id, ...) id,
struct Com { enum : int { FX_COMMON(FX_ENUM) count }; };
struct Imp { enum : int { FX_IMPACT(FX_ENUM) count }; };
struct Res { enum : int { FX_RESONATOR(FX_ENUM) count }; };
struct Grn { enum : int { FX_GRANULAR(FX_ENUM) count }; };
struct Gli { enum : int { FX_GLITCH(FX_ENUM) count }; };
struct Syn { enum : int { FX_SYNTH(FX_ENUM) count }; };
struct Tex { enum : int { FX_TEXTURE(FX_ENUM) count }; };
struct Trk { enum : int { FX_TRACK(FX_ENUM) count }; };
struct Eff { enum : int { FX_EFFECTS(FX_ENUM) count }; };
struct Mod { enum : int { FX_MOD(FX_ENUM) count }; };
struct Mor { enum : int { FX_MORPH(FX_ENUM) count }; };
struct Mst { enum : int { FX_MASTER(FX_ENUM) count }; };
struct Glo { enum : int { FX_GLOBAL(FX_ENUM) count }; };
#undef FX_ENUM

constexpr std::array<int, kNumEngines> kEngineCounts { Imp::count, Res::count, Grn::count, Gli::count, Syn::count, Tex::count };
constexpr int engineBase (int e) { int b = Glo::count; for (int i = 0; i < e; ++i) b += Com::count + kEngineCounts[(size_t) i]; return b; } // commons first
constexpr int commonIdx (int e, int c) { return engineBase (e) + c; }
constexpr int engineIdx (int e, int p) { return engineBase (e) + Com::count + p; }
constexpr int trackIdx (int t, int p) { return engineBase (kNumEngines) + t * Trk::count + p; }
constexpr int fxIdx (int p) { return trackIdx (kNumEngines, 0) + p; }
constexpr int masterIdx (int p) { return fxIdx (Eff::count) + Mod::count + Mor::count + p; }
constexpr int kNumParams = masterIdx (Mst::count);

// Sound, rhythm and session never travel together in a preset.
enum class Scope { Sound, Rhythm, Session };
Scope scopeOf (int param);
bool isChannelSound (int param, int engine); // what a single-channel preset may touch (no mixer settings)

enum class Kind { Float, Int, Bool, Choice, Note };
struct ParamDef
{
    std::string id, name; float min = 0, max = 1, def = 0, centre = 0; std::string unit; Kind kind = Kind::Float;
    std::vector<std::string> choices; int group = -1; // -1 global, 0..5 engine, 6..11 track, 12 effects, 13 modulation, 14 morph, 15 master
    float sanitise (float v) const;
    bool discrete() const { return kind != Kind::Float; }
};
const std::vector<ParamDef>& paramDefs();
int findParam (std::string_view id); // -1 when unknown
const char* engineName (int e);
}
