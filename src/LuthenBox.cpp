#include "mpc_plugin.h"
#include "dsp/math.h"
#include "dsp/smoother.h"

#include <cmath>
#include <cstdint>
#include <array>
#include <vector>
#include <algorithm>

using namespace mpc::dsp;

class AmbientRack : public mpc::Plugin
{
public:
    enum Params
    {
        kOutLevel = 0,
        kRate, kDejavu, kSpread, kScale,
        kModel, kTimbre, kHarmonics, kMorph,
        kStructure, kBrightness, kDamping, kPosition,
        kCloudPos, kCloudSize, kCloudDens, kCloudMix,
        kReverb, kTone, kRunMode,
        kLvcoWave, kSubOct, kLvcfCut, kLvcfRes,
        kPlaitsVol, kRingsVol, kSubVol, kMarblesBias, kLoopLen,
        kRingsGlide, kGrainPitch, kLfoSpeed, kRingsMode, kVoices, kFreeze, kCloudsFb, kCloudsDiff, kRevDecay, kRevMod, kRevDamp, kShimmer, kSubFm, kNoiseBed, kChorus, kStereoWidth, kTapeDrive, kJitter, kLfoDepth,
        kNumParams
    };

    static constexpr int kPlaitsVoices = 6;
    static constexpr int kRingsVoices  = 6;
    static constexpr int kNumModes     = 28;
    static constexpr int kMaxPluckDelay = 2048;
    static constexpr int kSinLutSize   = 1024;
    static constexpr int kWinLutSize   = 512;
    static constexpr int kMaxGrains    = 16;

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "LuthenBox";
        i.vendor = "DLKRaw";
        i.uniqueId = MPC_FOURCC('L', 'T', 'B', 'x');
        i.version = 1000;
        i.isInstrument = true;
        i.numInputs = 0;
        i.numOutputs = 2;
        return i;
    }

    AmbientRack() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        addParam(floatParam ("out_level",  "OUT LEVEL",  -24.0f, 6.0f, -4.0f, "dB", 1));
        addParam(floatParam ("rate",       "RATE",       0.0f, 100.0f, 38.0f, "%", 0));
        addParam(floatParam ("dejavu",     "LOOP PROB",    0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("spread",     "NOTE RANGE",     0.0f, 100.0f, 65.0f, "%", 0));
        addParam(choiceParam("scale",      "SCALE",      {"Minor", "Major", "Pentatonic", "Dorian", "Harmonic Minor", "Blues", "Insen", "Pelog"}, 2));

        addParam(choiceParam("model",      "MODEL",      {"FM", "Harmonic", "String", "Vowel"}, 1));
        addParam(floatParam ("timbre",     "TIMBRE",     0.0f, 100.0f, 42.0f, "%", 0));
        addParam(floatParam ("harmonics",  "HARMONICS",  0.0f, 100.0f, 65.0f, "%", 0));
        addParam(floatParam ("morph",      "MORPH",      0.0f, 100.0f, 48.0f, "%", 0));

        addParam(floatParam ("structure",  "STRUCTURE",  0.0f, 100.0f, 48.0f, "%", 0));
        addParam(floatParam ("brightness", "BRIGHTNESS", 0.0f, 100.0f, 52.0f, "%", 0));
        addParam(floatParam ("damping",    "DAMPING",    0.0f, 100.0f, 75.0f, "%", 0));
        addParam(floatParam ("position",   "STRUM POS",   0.0f, 100.0f, 45.0f, "%", 0));

        addParam(floatParam ("cloud_pos",  "CLOUD POS",  0.0f, 100.0f, 42.0f, "%", 0));
        addParam(floatParam ("cloud_size", "CLOUD SIZE",       0.0f, 100.0f, 68.0f, "%", 0));
        addParam(floatParam ("cloud_dens", "CLOUD DENS",    0.0f, 100.0f, 58.0f, "%", 0));
        addParam(floatParam ("cloud_mix",  "CLOUDS MIX", 0.0f, 100.0f, 52.0f, "%", 0));

        addParam(floatParam ("reverb",     "REVERB",     0.0f, 100.0f, 65.0f, "%", 0));
        addParam(floatParam ("tone",       "TONE",       0.0f, 100.0f, 68.0f, "%", 0));
        addParam(choiceParam("run_mode",   "RUN MODE",   {"MIDI Only", "Sync Play", "Drone"}, 0));
        addParam(choiceParam("lvco_wave",  "WAVE",       {"Sine", "Triangle", "Saw", "Ramp", "Square", "Pulse"}, 1));
        addParam(choiceParam("sub_oct",    "SUB OCT",    {"-2 Oct", "-1 Oct", "0 Oct", "+1 Oct"}, 0));
        addParam(floatParam ("lvcf_cut",   "SUB CUTOFF",   0.0f, 100.0f, 22.0f, "%", 0));
        addParam(floatParam ("lvcf_res",   "SUB RES",   0.0f, 100.0f, 38.0f, "%", 0));
        addParam(floatParam ("plaits_vol",  "PLAITS VOL",  0.0f, 100.0f, 90.0f, "%", 0));
        addParam(floatParam ("rings_vol",   "RINGS VOL",   0.0f, 100.0f, 82.0f, "%", 0));
        addParam(floatParam ("sub_vol",     "SUB VOL",     0.0f, 100.0f, 50.0f, "%", 0));
        addParam(floatParam ("marbles_bias","TRIG BIAS",0.0f, 100.0f, 30.0f, "%", 0));
        addParam(choiceParam("loop_len",    "LOOP LEN",    {"4 Steps", "8 Steps", "12 Steps", "16 Steps"}, 1));
        addParam(floatParam ("rings_glide", "GLIDE", 0.0f, 100.0f, 20.0f, "%", 0));
        addParam(choiceParam("grain_pitch", "GRAIN PITCH", {"-12 st", "0 st", "+12 st"}, 1));
        addParam(floatParam ("lfo_speed",   "LFO SPEED",   10.0f, 300.0f, 100.0f, "%", 0));
        addParam(choiceParam("rings_mode", "RINGS MODE", {"Modal Bell", "String", "Synth Pluck", "Soft Bow", "Handpan", "Kalimba", "FM Bell", "Glass Harp", "Wood Marimba", "Tibetan Bowl", "Steel Gong", "Crystal Chimes", "Tubular Bell", "Nylon Guitar", "Sitar Drone", "Rhodes Tine", "Cello Pizz", "Space Tube", "Ice Choir"}, 4));
                addParam(choiceParam("voices",     "VOICES",     {"Mono", "2", "3", "4", "5", "6"}, 1));

        // 14 Extended Space, Modulation & Master Parameters (Total: 48 params = 3 full 16-knob pages)
        addParam(boolParam  ("freeze",       "FREEZE",       false));
        addParam(floatParam ("clouds_fb",    "CLOUDS FB",    0.0f,  90.0f,  41.0f, "%", 0));
        addParam(floatParam ("clouds_diff",  "CLOUDS DIFF",  0.0f, 100.0f,  50.0f, "%", 0));
        addParam(floatParam ("rev_decay",    "REV DECAY",    0.0f, 100.0f,  65.0f, "%", 0));
        addParam(floatParam ("rev_mod",      "REV MOD",      0.0f, 100.0f,  50.0f, "%", 0));
        addParam(floatParam ("rev_damp",     "REV DAMP",     0.0f, 100.0f,  65.0f, "%", 0));
        addParam(floatParam ("shimmer",      "SHIMMER",      0.0f, 100.0f,   0.0f, "%", 0));
        addParam(floatParam ("sub_fm",       "SUB FM",       0.0f, 100.0f,   0.0f, "%", 0));
        addParam(floatParam ("noise_bed",    "NOISE BED",    0.0f, 100.0f,  25.0f, "%", 0));
        addParam(floatParam ("chorus",       "CHORUS",       0.0f, 100.0f,   0.0f, "%", 0));
        addParam(floatParam ("stereo_width", "STEREO WIDTH", 0.0f, 150.0f, 100.0f, "%", 0));
        addParam(floatParam ("tape_drive",   "TAPE DRIVE",   0.0f, 100.0f,  15.0f, "%", 0));
        addParam(floatParam ("jitter",       "JITTER",       0.0f, 100.0f,  30.0f, "%", 0));
        addParam(floatParam ("lfo_depth",    "LFO DEPTH",    0.0f, 100.0f,  50.0f, "%", 0));

        // 10 Curated Modular Ambient Presets (Index 0 = 3-layer Cardinal Patch)
        // 20 calibrated presets for exact patch.json topology (Plaits->Clouds, Rings+Sub->STMix, 7 Scales, 6 LVCO Waves)
        // Order: Out, Rate, DejaVu, Spread, Scale | Model, Timbre, Harm, Morph | Struct, Bright, Damp, Pos | CPos, CSize, CDens, CMix | Rev, Tone, Run | Wave, FM, Oct, Cut, Res
        // 20 calibrated presets for 33-param engine (with Layer Mixer, Marbles Bias, Loop Len 4..16, Rings Glide, Grain Pitch -12/0/+12, LFO Speed & Pelog)
        // Order: Out, Rate, DejaVu, Spread, Scale | Model, Timbre, Harm, Morph | Struct, Bright, Damp, Pos | CPos, CSize, CDens, CMix | Rev, Tone, Run | Wave, FM, Oct, Cut, Res | PVol, RVol, SVol, Bias, Len, Glide, GPitch, LfoSpd
        // ============================================================
        // ============================================================
        // BOOM BAP 87 BPM PRESETS — MIDI ONLY (play from pads)
        // Order: Out, Rate, DejaVu, Spread, Scale, Model, Timbre, Harm,
        // Morph, Structure, Brightness, Damping, Position,
        // CloudPos, CloudSize, CloudDens, CloudMix,
        // Reverb, Tone, RunMode, LVCOWave, SubOct, LVCFCut, LVCFRes,
        // PVol, RVol, SVol, MarblesBias, LoopLen, RingsGlide, GrainPitch,
        // LfoSpeed, RingsMode
        // ============================================================
        // === BOOM BAP (4) ===
        // === BOOM BAP (4) ===
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// === MODERN BAP (4) ===
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// === LO-FI (4) ===
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// === TRAP (4) ===
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// === DRILL (4) ===
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// === AMBIENT (4) ===
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// === BANK 2: 24 NEW RESONATOR KEYS, PLUCKS & TEXTURES (RINGS MODES 9..18) ===
        // Boom Bap (4)
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// Modern Bap (4)
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// Lo-Fi (4)
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// Drill (4)
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// Trap (4)
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// Ambient (4)
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// === BANK 3 & 4: 48 DEDICATED LO-FI KEYS, PLUCKS, PADS & LEADS (PROGRAMS 49..96) ===
        // 1. Lo-Fi Tape & Vinyl Keys (12)
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// 2. Lo-Fi Plucks, Guitars & Ethnic Chops (12)
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// 3. Lo-Fi Cozy Pads, Choirs & Rain Textures (12)
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// 4. Lo-Fi Leads, Flutes, Bells & Arps (12)
                // === 25 CURATED ORIGINAL PRESETS FOR LUTHENBOX ===
        addProgram("01 Dusty Rhodes       ", { -13.2f, 40.0f, 55.0f, 35.0f, 0,  0, 42.0f, 48.0f, 36.0f,  30.0f, 54.0f, 68.0f, 48.0f,  35.0f, 45.0f, 40.0f, 22.0f,  34.0f, 52.0f, 0,  1, 1, 56.0f, 20.0f,  68.0f, 58.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 4, 3,  0.0f, 28.0f, 35.0f, 42.0f, 40.0f, 52.0f,  0.0f,  8.0f, 16.0f, 35.0f,  95.0f, 22.0f, 32.0f, 40.0f});
        addProgram("02 Vintage Console Keys", { -13.1f, 42.0f, 60.0f, 30.0f, 5,  1, 46.0f, 52.0f, 42.0f,  25.0f, 58.0f, 64.0f, 52.0f,  40.0f, 50.0f, 45.0f, 28.0f,  38.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  86.0f, 70.0f, 20.0f, 50.0f, 1, 18.0f, 1,  95.0f, 5, 4,  0.0f, 30.0f, 40.0f, 46.0f, 50.0f, 50.0f,  0.0f,  6.0f, 22.0f, 52.0f, 105.0f, 48.0f, 45.0f, 45.0f});
        addProgram("03 Velvet Vibraphone  ", { -12.2f, 44.0f, 52.0f, 38.0f, 1,  0, 42.0f, 44.0f, 36.0f,  30.0f, 44.0f, 66.0f, 48.0f,  38.0f, 48.0f, 42.0f, 28.0f,  42.0f, 42.0f, 0,  0, 1, 52.0f, 18.0f,  58.0f, 62.0f, 18.0f, 48.0f, 1, 12.0f, 1,  85.0f, 0,  4,  0.0f, 30.0f, 42.0f, 48.0f, 46.0f, 46.0f,  4.0f,  6.0f, 18.0f, 44.0f, 102.0f, 20.0f, 34.0f, 42.0f});
        addProgram("04 NeoSoul Glass      ", { -13.2f, 45.0f, 50.0f, 52.0f, 3,  0, 54.0f, 60.0f, 48.0f,  40.0f, 74.0f, 68.0f, 58.0f,  48.0f, 58.0f, 55.0f, 40.0f,  54.0f, 66.0f, 0,  0, 2, 68.0f, 16.0f,  84.0f, 82.0f, 20.0f, 50.0f, 2, 16.0f, 2, 115.0f, 7, 4,  0.0f, 36.0f, 52.0f, 60.0f, 55.0f, 72.0f, 18.0f,  8.0f, 12.0f, 64.0f, 125.0f, 22.0f, 28.0f, 50.0f});
        addProgram("05 Silk Chords        ", { -12.8f, 38.0f, 55.0f, 48.0f, 1,  1, 52.0f, 58.0f, 52.0f,  34.0f, 66.0f, 74.0f, 52.0f,  52.0f, 64.0f, 58.0f, 44.0f,  58.0f, 62.0f, 0,  1, 2, 64.0f, 14.0f,  88.0f, 72.0f, 22.0f, 50.0f, 2, 20.0f, 1,  90.0f, 4, 5,  0.0f, 38.0f, 56.0f, 64.0f, 60.0f, 66.0f, 22.0f,  6.0f, 14.0f, 68.0f, 130.0f, 26.0f, 25.0f, 55.0f});
        addProgram("06 Midnight Kalimba   ", { -12.3f, 60.0f, 62.0f, 55.0f, 2,  2, 54.0f, 50.0f, 44.0f,  28.0f, 76.0f, 58.0f, 66.0f,  45.0f, 50.0f, 62.0f, 42.0f,  50.0f, 68.0f, 0,  0, 2, 72.0f, 15.0f,  72.0f, 92.0f, 12.0f, 52.0f, 1, 10.0f, 2, 125.0f, 5, 3,  0.0f, 34.0f, 50.0f, 56.0f, 48.0f, 74.0f, 20.0f,  5.0f, 10.0f, 45.0f, 120.0f, 18.0f, 22.0f, 48.0f});
        addProgram("07 Silk Glide Lead    ", { -8.0f, 48.0f, 50.0f, 42.0f, 3,  3, 58.0f, 54.0f, 56.0f,  36.0f, 68.0f, 70.0f, 54.0f,  46.0f, 56.0f, 52.0f, 36.0f,  52.0f, 62.0f, 0,  2, 2, 64.0f, 22.0f,  86.0f, 74.0f, 18.0f, 50.0f, 1, 58.0f, 1, 105.0f, 1, 0,  0.0f, 34.0f, 48.0f, 56.0f, 52.0f, 66.0f, 14.0f, 10.0f, 12.0f, 52.0f, 118.0f, 28.0f, 24.0f, 52.0f});
        addProgram("08 Cassette Wobble    ", { -13.1f, 32.0f, 66.0f, 38.0f, 0,  0, 40.0f, 42.0f, 38.0f,  26.0f, 40.0f, 70.0f, 46.0f,  48.0f, 60.0f, 50.0f, 36.0f,  46.0f, 40.0f, 0,  0, 1, 46.0f, 14.0f,  60.0f, 56.0f, 16.0f, 48.0f, 1, 28.0f, 1,  78.0f, 4,  3,  0.0f, 36.0f, 54.0f, 60.0f, 74.0f, 44.0f,  4.0f,  6.0f, 24.0f, 56.0f, 106.0f, 22.0f, 65.0f, 62.0f});
        addProgram("09 Rainy Window       ", { -13.0f, 28.0f, 70.0f, 45.0f, 3,  1, 52.0f, 56.0f, 50.0f,  34.0f, 56.0f, 78.0f, 46.0f,  54.0f, 70.0f, 60.0f, 48.0f,  60.0f, 52.0f, 0,  0, 2, 54.0f, 14.0f,  86.0f, 78.0f, 18.0f, 50.0f, 2, 32.0f, 0,  75.0f, 7, 4,  0.0f, 40.0f, 64.0f, 68.0f, 66.0f, 54.0f, 12.0f,  5.0f, 30.0f, 60.0f, 122.0f, 42.0f, 60.0f, 64.0f});
        addProgram("10 Antique MusicBox   ", { -13.0f, 44.0f, 72.0f, 42.0f, 1,  0, 52.0f, 58.0f, 40.0f,  44.0f, 62.0f, 66.0f, 60.0f,  44.0f, 54.0f, 52.0f, 36.0f,  50.0f, 52.0f, 0,  1, 2, 56.0f, 18.0f,  76.0f, 90.0f, 12.0f, 52.0f, 1, 20.0f, 2,  88.0f, 0, 3,  0.0f, 35.0f, 52.0f, 58.0f, 70.0f, 56.0f, 14.0f,  6.0f, 24.0f, 55.0f, 114.0f, 46.0f, 68.0f, 66.0f});
        addProgram("11 Warm Tape Pad      ", { -12.4f, 24.0f, 75.0f, 35.0f, 0,  1, 48.0f, 52.0f, 54.0f,  30.0f, 52.0f, 80.0f, 46.0f,  52.0f, 68.0f, 58.0f, 44.0f,  58.0f, 46.0f, 0,  0, 1, 48.0f, 15.0f,  90.0f, 68.0f, 22.0f, 50.0f, 2, 34.0f, 0,  70.0f, 3, 5,  0.0f, 38.0f, 60.0f, 66.0f, 64.0f, 46.0f,  8.0f,  8.0f, 22.0f, 68.0f, 120.0f, 52.0f, 55.0f, 62.0f});
        addProgram("12 Dark Crystal Bell  ", { -12.9f, 52.0f, 65.0f, 50.0f, 4,  0, 58.0f, 68.0f, 44.0f,  62.0f, 74.0f, 68.0f, 60.0f,  46.0f, 58.0f, 60.0f, 44.0f,  58.0f, 60.0f, 0,  2, 2, 60.0f, 22.0f,  78.0f, 90.0f, 15.0f, 45.0f, 1, 14.0f, 0, 120.0f, 6, 4,  0.0f, 40.0f, 58.0f, 66.0f, 48.0f, 68.0f, 20.0f, 12.0f, 12.0f, 40.0f, 130.0f, 34.0f, 20.0f, 55.0f});
        addProgram("13 Astral Arp         ", { -12.3f, 64.0f, 70.0f, 58.0f, 4,  0, 48.0f, 48.0f, 44.0f,  40.0f, 52.0f, 62.0f, 56.0f,  48.0f, 56.0f, 58.0f, 42.0f,  58.0f, 48.0f, 0,  0, 2, 58.0f, 16.0f,  64.0f, 62.0f, 14.0f, 48.0f, 2, 12.0f, 2, 118.0f, 2,  4,  0.0f, 40.0f, 56.0f, 66.0f, 52.0f, 54.0f, 20.0f,  6.0f, 14.0f, 48.0f, 126.0f, 18.0f, 24.0f, 52.0f});
        addProgram("14 Phantom Flute      ", { -10.9f, 36.0f, 60.0f, 45.0f, 4,  3, 50.0f, 46.0f, 60.0f,  32.0f, 64.0f, 76.0f, 48.0f,  52.0f, 66.0f, 58.0f, 46.0f,  66.0f, 56.0f, 0,  0, 2, 62.0f, 18.0f,  86.0f, 68.0f, 14.0f, 48.0f, 1, 38.0f, 2, 100.0f, 3, 2,  0.0f, 40.0f, 60.0f, 72.0f, 56.0f, 64.0f, 24.0f,  6.0f, 18.0f, 46.0f, 126.0f, 28.0f, 30.0f, 60.0f});
        addProgram("15 Cold Chamber Strings", { -12.1f, 34.0f, 60.0f, 45.0f, 4,  2, 60.0f, 64.0f, 58.0f,  46.0f, 62.0f, 80.0f, 50.0f,  52.0f, 68.0f, 62.0f, 44.0f,  64.0f, 54.0f, 0,  2, 1, 58.0f, 20.0f,  86.0f, 82.0f, 22.0f, 46.0f, 1, 32.0f, 0,  95.0f, 3, 4,  0.0f, 42.0f, 62.0f, 70.0f, 58.0f, 58.0f, 18.0f, 12.0f, 15.0f, 74.0f, 134.0f, 36.0f, 22.0f, 58.0f});
        addProgram("16 Haunted Choir      ", { -12.3f, 28.0f, 65.0f, 50.0f, 6,  3, 64.0f, 58.0f, 62.0f,  52.0f, 58.0f, 82.0f, 48.0f,  58.0f, 74.0f, 66.0f, 50.0f,  70.0f, 52.0f, 0,  2, 1, 56.0f, 20.0f,  88.0f, 70.0f, 20.0f, 46.0f, 2, 42.0f, 0,  85.0f, 3, 5,  0.0f, 45.0f, 68.0f, 76.0f, 62.0f, 56.0f, 28.0f, 10.0f, 20.0f, 68.0f, 138.0f, 38.0f, 24.0f, 60.0f});
        addProgram("17 Celestial Shimmer  ", { -11.8f, 34.0f, 68.0f, 55.0f, 1, 2, 52.0f, 56.0f, 50.0f,  58.0f, 74.0f, 78.0f, 50.0f,  54.0f, 74.0f, 66.0f, 56.0f,  76.0f, 64.0f, 0,  0, 2, 62.0f, 16.0f,  82.0f, 78.0f, 16.0f, 50.0f, 2, 35.0f, 2,  95.0f, 0, 4,  0.0f, 44.0f, 70.0f, 78.0f, 58.0f, 76.0f, 48.0f,  6.0f, 14.0f, 50.0f, 138.0f, 20.0f, 26.0f, 60.0f});
        addProgram("18 Frozen Glacier     ", { -12.2f, 22.0f, 80.0f, 45.0f, 0, 1, 48.0f, 52.0f, 60.0f,  48.0f, 68.0f, 82.0f, 46.0f,  46.0f, 80.0f, 74.0f, 68.0f,  80.0f, 60.0f, 0,  0, 2, 58.0f, 14.0f,  78.0f, 80.0f, 18.0f, 50.0f, 2, 45.0f, 1,  80.0f, 7, 4,  1.0f, 50.0f, 76.0f, 82.0f, 66.0f, 70.0f, 36.0f,  5.0f, 16.0f, 62.0f, 142.0f, 18.0f, 20.0f, 62.0f});
        addProgram("19 Quantum Harp       ", { -12.1f, 54.0f, 58.0f, 62.0f, 3, 2, 54.0f, 48.0f, 46.0f,  34.0f, 78.0f, 70.0f, 68.0f,  46.0f, 62.0f, 66.0f, 50.0f,  72.0f, 66.0f, 0,  0, 2, 74.0f, 14.0f,  68.0f, 92.0f, 14.0f, 52.0f, 2, 20.0f, 2, 110.0f, 7, 4,  0.0f, 42.0f, 64.0f, 74.0f, 52.0f, 80.0f, 42.0f,  4.0f, 12.0f, 46.0f, 134.0f, 16.0f, 24.0f, 52.0f});
        addProgram("20 Solar Horizon      ", { -11.0f, 24.0f, 76.0f, 50.0f, 1, 1, 50.0f, 56.0f, 56.0f,  44.0f, 68.0f, 80.0f, 46.0f,  56.0f, 76.0f, 70.0f, 58.0f,  78.0f, 62.0f, 0,  0, 1, 60.0f, 16.0f,  86.0f, 74.0f, 22.0f, 50.0f, 3, 40.0f, 2,  75.0f, 3, 5,  0.0f, 46.0f, 72.0f, 80.0f, 60.0f, 68.0f, 44.0f,  8.0f, 16.0f, 64.0f, 140.0f, 24.0f, 24.0f, 58.0f});
        addProgram("21 Acoustic Nylon     ", { -12.9f, 46.0f, 60.0f, 32.0f, 5,  2, 44.0f, 48.0f, 36.0f,  26.0f, 52.0f, 62.0f, 56.0f,  38.0f, 42.0f, 46.0f, 24.0f,  36.0f, 50.0f, 0,  0, 1, 54.0f, 18.0f,  36.0f, 92.0f, 16.0f, 50.0f, 1, 10.0f, 1,  92.0f, 13, 3,  0.0f, 30.0f, 38.0f, 46.0f, 38.0f, 50.0f,  0.0f,  5.0f, 20.0f, 32.0f,  95.0f, 48.0f, 38.0f, 38.0f});
        addProgram("22 Bowed Cello        ", { -13.2f, 52.0f, 64.0f, 38.0f, 0,  2, 42.0f, 54.0f, 34.0f,  32.0f, 48.0f, 54.0f, 60.0f,  36.0f, 40.0f, 44.0f, 20.0f,  32.0f, 48.0f, 0,  2, 1, 52.0f, 22.0f,  36.0f, 92.0f, 24.0f, 48.0f, 1,  8.0f, 1,  88.0f, 16, 3,  0.0f, 26.0f, 34.0f, 40.0f, 34.0f, 48.0f,  0.0f,  6.0f, 18.0f, 28.0f,  92.0f, 50.0f, 36.0f, 36.0f});
        addProgram("23 Singing Bowl Pad   ", { -13.2f, 24.0f, 76.0f, 38.0f, 3,  1, 44.0f, 48.0f, 54.0f,  34.0f, 52.0f, 82.0f, 44.0f,  54.0f, 70.0f, 58.0f, 46.0f,  60.0f, 46.0f, 0,  0, 1, 48.0f, 14.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 34.0f, 0,  70.0f, 9,  4,  0.0f, 40.0f, 62.0f, 68.0f, 66.0f, 46.0f, 14.0f,  6.0f, 24.0f, 64.0f, 122.0f, 48.0f, 64.0f, 64.0f});
        addProgram("24 Tibetan Temple     ", { -12.4f, 26.0f, 74.0f, 50.0f, 7,  1, 48.0f, 54.0f, 56.0f,  52.0f, 68.0f, 84.0f, 46.0f,  52.0f, 76.0f, 68.0f, 58.0f,  78.0f, 60.0f, 0,  0, 1, 60.0f, 16.0f,  36.0f, 92.0f, 18.0f, 50.0f, 2, 38.0f, 1,  85.0f, 9,  4,  0.0f, 46.0f, 72.0f, 82.0f, 58.0f, 72.0f, 44.0f,  6.0f, 16.0f, 54.0f, 138.0f, 22.0f, 26.0f, 60.0f});
        addProgram("25 Deep Space Tube    ", { -12.3f, 22.0f, 82.0f, 46.0f, 0,  3, 46.0f, 52.0f, 60.0f,  44.0f, 62.0f, 82.0f, 44.0f,  54.0f, 78.0f, 72.0f, 62.0f,  80.0f, 58.0f, 0,  0, 1, 56.0f, 16.0f,  36.0f, 92.0f, 20.0f, 50.0f, 3, 42.0f, 0,  78.0f, 17, 5,  0.0f, 48.0f, 74.0f, 84.0f, 60.0f, 68.0f, 38.0f,  8.0f, 18.0f, 58.0f, 140.0f, 24.0f, 24.0f, 62.0f});
// Apply Program 0 (BB Dusty Rhodes) immediately on plugin startup
        setProgram(0);

        initSeeds();
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        sampleRate_ = static_cast<float>(sampleRate > 8000.0 ? sampleRate : 44100.0);
        constexpr float kPi = 3.14159265358979323846f;
        for (int n = 0; n <= kSinLutSize; ++n)
            sinLut_[n] = std::sin(2.0f * kPi * static_cast<float>(n) / static_cast<float>(kSinLutSize));
        for (int n = 0; n <= kWinLutSize; ++n)
        {
            const float x = static_cast<float>(n) / static_cast<float>(kWinLutSize);
            hannLut_[n] = 0.5f * (1.0f - std::cos(2.0f * kPi * x));
            triLut_[n]  = 1.0f - std::fabs(2.0f * x - 1.0f);
        }

        cloudBufSize_ = static_cast<int>(sampleRate_ * 2.5f) + 8;
        cloudBufL_.assign(cloudBufSize_, 0.0f);
        cloudBufR_.assign(cloudBufSize_, 0.0f);

        const float sc = sampleRate_ / 29761.0f;
        auto mkLen = [sc](int base) { return std::max(8, static_cast<int>(base * sc) + 4); };
        ap1L_.assign(mkLen(142), 0.0f); ap2L_.assign(mkLen(107), 0.0f);
        ap3L_.assign(mkLen(379), 0.0f); ap4L_.assign(mkLen(277), 0.0f);
        ap1R_.assign(mkLen(149), 0.0f); ap2R_.assign(mkLen(113), 0.0f);
        ap3R_.assign(mkLen(389), 0.0f); ap4R_.assign(mkLen(283), 0.0f);
        tankAp1L_.assign(mkLen(672), 0.0f);  tankDel1L_.assign(mkLen(4453), 0.0f);
        tankAp2L_.assign(mkLen(1800), 0.0f); tankDel2L_.assign(mkLen(3720), 0.0f);
        tankAp1R_.assign(mkLen(908), 0.0f);  tankDel1R_.assign(mkLen(4217), 0.0f);
        tankAp2R_.assign(mkLen(2656), 0.0f); tankDel2R_.assign(mkLen(3163), 0.0f);

        outGainSmoother_.setTime(20.0f, sampleRate);
        toneSmoother_.setTime(20.0f, sampleRate);
        cloudMixSmoother_.setTime(30.0f, sampleRate);
        revMixSmoother_.setTime(30.0f, sampleRate);
        reset();
    }

    void reset() override
    {
        for (auto& v : plaitsVoices_)
        {
            v.active = false; v.note = -1; v.freq = 220.0f; v.velocity = 0.8f;
            v.phase = 0.0f; v.modPhase = 0.0f; v.fbState = 0.0f;
            v.env = 0.0f; v.lpState = 0.0f; v.age = 0;
            v.pluckIdx = 0; v.firZ1 = 0.0f; v.firZ2 = 0.0f; v.f1Ic1 = v.f1Ic2 = v.f2Ic1 = v.f2Ic2 = v.f3Ic1 = v.f3Ic2 = v.f4Ic1 = v.f4Ic2 = 0.0f;
            v.pluckDelay.fill(0.0f);
        }
        for (auto& r : ringsVoices_)
        {
            r.active = false; r.note = -1; r.freq = 330.0f; r.velocity = 0.8f;
            r.excEnv = 0.0f; r.tailSamples = 0; r.age = 0;
            r.ic1.fill(0.0f); r.ic2.fill(0.0f);
            r.a1.fill(0.95f); r.a2.fill(0.01f); r.a3.fill(0.0001f); r.gain.fill(0.0f);
        }
        std::fill(cloudBufL_.begin(), cloudBufL_.end(), 0.0f);
        std::fill(cloudBufR_.begin(), cloudBufR_.end(), 0.0f);
        cloudWriteIdx_ = 0; grainSpawnTimer_ = 0.0f; nextSpawnSamples_ = 400.0f; cloudFbL_ = 0.0f; cloudFbR_ = 0.0f; freezeEnv_ = 0.0f; dcInL_ = dcOutL_ = dcInR_ = dcOutR_ = 0.0f; deHarshLp1_ = deHarshLp2_ = ringsTamerEnv_ = 0.0f; safeEnv_ = safeLpL_ = safeLpR_ = 0.0f; warmMidL_ = warmMidR_ = 0.0f;
        for (int k = 0; k < 4; ++k) { cloudDiffL_[k].fill(0.0f); cloudDiffR_[k].fill(0.0f); }
        cloudDiffIdx_.fill(0);
        for (auto& gr : grains_) gr.active = false;

        for (auto* buf : {&ap1L_, &ap2L_, &ap3L_, &ap4L_, &ap1R_, &ap2R_, &ap3R_, &ap4R_,
                          &tankAp1L_, &tankDel1L_, &tankAp2L_, &tankDel2L_,
                          &tankAp1R_, &tankDel1R_, &tankAp2R_, &tankDel2R_})
        {
            std::fill(buf->begin(), buf->end(), 0.0f);
        }
        revIdx_.fill(0);
        tankLpL_ = 0.0f; tankLpR_ = 0.0f;
        lfoRev1_ = 0.0f; lfoRev2_ = 0.25f;

        timerSec_ = 0.0f; stepCounter_ = 0; loopIndex_ = 0;
        lfo3Phase_ = 0.0f; slewLimiter_.reset(0.0f); slewCvCurrent_ = 0.0f; slewCvTarget_ = 0.0f;
        lvcoPhase_ = 0.0f; lvcfL_.reset();
        lvcfR_.reset();
        toneStateL_ = 0.0f; toneStateR_ = 0.0f;
        outGainSmoother_.snap(dbToGain(get(kOutLevel)));
        toneSmoother_.snap(get(kTone) * 0.01f);
        cloudMixSmoother_.snap(get(kCloudMix) * 0.01f);
        revMixSmoother_.snap(get(kReverb) * 0.01f);
    }

    static inline float stmlibSoftLimit(float x)
    {
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    struct BogaudioShapedSlew
    {
        float last = 0.0f;
        float start = 0.0f;
        float target = 0.0f;
        float phase = 1.0f;
        float invSamples = 0.001f;

        void reset(float v = 0.0f) { last = start = target = v; phase = 1.0f; }

        float next(float in, float riseSec, float fallSec, float shape, float sampleRate)
        {
            if (in != target)
            {
                start = last;
                target = in;
                phase = 0.0f;
                const float timeSec = (target > start) ? riseSec : fallSec;
                invSamples = (timeSec > 0.0002f) ? (1.0f / (timeSec * sampleRate)) : 1.0f;
            }
            if (phase >= 1.0f) { last = target; return last; }
            phase += invSamples;
            if (phase >= 1.0f) { phase = 1.0f; last = target; return last; }
            float curved = phase;
            if (shape < 0.0f)
            {
                const float k = -shape;
                const float logCurve = 1.0f - (1.0f - phase) * (1.0f - phase);
                curved = phase + k * (logCurve - phase);
            }
            else if (shape > 0.0f)
            {
                const float expCurve = phase * phase;
                curved = phase + shape * (expCurve - phase);
            }
            last = start + (target - start) * curved;
            return last;
        }
    };

    // Authentic Bogaudio LVCF MultipoleFilter (src/dsp/filter.hpp: 2x oversampled + non-linear resonance feedback)
    struct BogaudioLVCF
    {
        float s1 = 0.0f, s2 = 0.0f;
        float s3 = 0.0f, s4 = 0.0f;

        void reset() { s1 = s2 = s3 = s4 = 0.0f; }

        float process2x(float in, float cutoffHz, float res, float sampleRate)
        {
            const float osRate = sampleRate * 2.0f;
            const float g = std::tan(3.14159265358979323846f * mpc::clamp(cutoffHz, 20.0f, sampleRate * 0.42f) / osRate);
            const float k = 2.0f - 1.85f * mpc::clamp(res, 0.0f, 0.98f);
            const float a1 = 1.0f / (1.0f + g * (g + k));
            const float a2 = g * a1;
            const float a3 = g * a2;

            float out = 0.0f;
            for (int os = 0; os < 2; ++os)
            {
                // Stage 1 (2-pole LP)
                const float v3_1 = in - s2;
                const float v1_1 = a1 * s1 + a2 * v3_1;
                const float v2_1 = s2 + a2 * s1 + a3 * v3_1;
                s1 = (std::fabs(2.0f * v1_1 - s1) < 1e-15f) ? 0.0f : (2.0f * v1_1 - s1);
                s2 = (std::fabs(2.0f * v2_1 - s2) < 1e-15f) ? 0.0f : (2.0f * v2_1 - s2);

                // Stage 2 (4-pole LP cascade with soft-limited resonance feedback)
                const float fbIn = stmlibSoftLimit(v2_1);
                const float v3_2 = fbIn - s4;
                const float v1_2 = a1 * s3 + a2 * v3_2;
                const float v2_2 = s4 + a2 * s3 + a3 * v3_2;
                s3 = (std::fabs(2.0f * v1_2 - s3) < 1e-15f) ? 0.0f : (2.0f * v1_2 - s3);
                s4 = (std::fabs(2.0f * v2_2 - s4) < 1e-15f) ? 0.0f : (2.0f * v2_2 - s4);
                out = v2_2;
            }
            return out;
        }
    };

    static inline float wm8731Stage(float x)
    {
        const float limited = stmlibSoftLimit(x);
        return std::round(limited * 32768.0f) * (1.0f / 32768.0f);
    }

    inline float frac01(float x) { return x - static_cast<float>(static_cast<int>(x)); }
inline float fastSin(float phase01) const
    {
        float p = phase01 - std::floor(phase01);
        float fIdx = p * static_cast<float>(kSinLutSize);
        int idx = static_cast<int>(fIdx);
        float frac = fIdx - static_cast<float>(idx);
        return sinLut_[idx] + frac * (sinLut_[idx + 1] - sinLut_[idx]);
    }

    inline float grainWindow(float pos01, float textMorph) const
    {
        float fIdx = mpc::clamp(pos01, 0.0f, 1.0f) * static_cast<float>(kWinLutSize);
        int idx = static_cast<int>(fIdx);
        float frac = fIdx - static_cast<float>(idx);
        float wHann = hannLut_[idx] + frac * (hannLut_[idx + 1] - hannLut_[idx]);
        float wTri  = triLut_[idx]  + frac * (triLut_[idx + 1] - triLut_[idx]);
        return wHann + textMorph * (wTri - wHann);
    }

    void process(mpc::ProcessContext& ctx) override
    {
        mpc::ScopedDenormalsOff denormals;

        for (int e = 0; e < ctx.numMidiEvents; ++e)
        {
            const mpc::MidiEvent& ev = ctx.midi[e];
            if (ev.isNoteOn())
            {
                panicMuted_ = false;
                rootNote_ = ev.note();
                const float vel = static_cast<float>(ev.velocity()) / 127.0f;
                triggerPlaits(ev.note(), vel);
                triggerRings(440.0f * std::pow(2.0f, (static_cast<float>(ev.note()) - 69.0f) / 12.0f), vel * 0.85f);
            }
            else if (ev.isNoteOff()) releaseNote(ev.note());
            else if (ev.isAllNotesOff()) allNotesOff();
        }

        const int runMode = static_cast<int>(std::round(get(kRunMode)));
        if (ctx.transport.playing) panicMuted_ = false;
        const bool runMarbles = !panicMuted_ && ((runMode == 2) || (runMode == 1 && ctx.transport.playing));

        const float rateNorm = get(kRate) * 0.01f;
        float stepPeriodSec = 0.25f;
        if (runMode == 1)
        {
            const float bpm = (ctx.transport.bpm > 20.0 && ctx.transport.bpm < 400.0) ? static_cast<float>(ctx.transport.bpm) : 120.0f;
            stepPeriodSec = (60.0f / bpm) * (2.0f * std::pow(0.125f, rateNorm));
        }
        else stepPeriodSec = 1.0f / (0.5f * std::pow(24.0f, rateNorm));

        const int model = static_cast<int>(std::round(get(kModel)));
        const float baseTimbre = get(kTimbre) * 0.01f;
        const float baseHarm = get(kHarmonics) * 0.01f;
        const float baseMorph = get(kMorph) * 0.01f;
        const float brightness = get(kBrightness) * 0.01f;
        const float damping = get(kDamping) * 0.01f;
        const int activeModes = (brightness < 0.28f) ? 14 : ((brightness < 0.55f) ? 20 : kNumModes);

        const float cloudPos  = get(kCloudPos) * 0.01f;
        const float cloudSize = get(kCloudSize) * 0.01f;
        const float cloudDens = get(kCloudDens) * 0.01f;
        cloudMixSmoother_.setTarget(get(kCloudMix) * 0.01f);
        revMixSmoother_.setTarget(get(kReverb) * 0.01f);
        outGainSmoother_.setTarget(dbToGain(get(kOutLevel)));
        toneSmoother_.setTarget(get(kTone) * 0.01f);

        const float dt = 1.0f / sampleRate_;
        const float redAlpha = 1.0f - std::exp(-62.831853f * dt);
        const float redGain  = 1.0f / std::sqrt(redAlpha);
        const float plaitsDecay = std::exp(-1.0f / (sampleRate_ * (0.35f + 1.85f * damping)));
        const float ringsExcDecay = std::exp(-1.0f / (sampleRate_ * 0.038f));
        // 48-param extended DSP active
        const float grainLenSamples = sampleRate_ * (0.012f + 0.54f * cloudSize * cloudSize);
        constexpr float kPi = 3.14159265358979323846f;
        constexpr float kInvTwoPi = 0.15915494309189533577f;

        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : nullptr;

        for (int i = 0; i < ctx.numFrames; ++i)
        {
            const float whiteSmp = (static_cast<float>(nextRng() & 0xFFFF) / 32767.5f) - 1.0f;
            redNoiseJitter_ += redAlpha * (whiteSmp - redNoiseJitter_);
            const float redOut = mpc::clamp(redNoiseJitter_ * redGain * 0.35f, -1.0f, 1.0f);

            if (runMarbles)
            {
                timerSec_ += dt;
                const float effPeriod = stepPeriodSec * (1.0f + (get(kJitter) * 0.003f) * redOut);
                if (timerSec_ >= effPeriod)
                {
                    timerSec_ -= effPeriod;
                    if (timerSec_ >= effPeriod) timerSec_ = 0.0f;
                    stepMarbles();
                }
            }

            // Bogaudio LFO3 (src/LFO3.cpp): shared Phasor in SLOW mode with 0 / 120 / 240 deg phase offsets
            const float lfoMul = (get(kLfoSpeed) * 0.01f) * 1.6f;
            lfo3Phase_  += 0.043f * lfoMul * dt;
            lfo3PhaseB_ += 0.040f * lfoMul * dt;
            lfo3PhaseC_ += 0.015f * lfoMul * dt;
            if (lfo3Phase_  >= 1.0f) lfo3Phase_  -= 1.0f;
            if (lfo3PhaseB_ >= 1.0f) lfo3PhaseB_ -= 1.0f;
            if (lfo3PhaseC_ >= 1.0f) lfo3PhaseC_ -= 1.0f;
            const float lfo3Out1 = fastSin(lfo3Phase_);  // ~23s period -> TIMBRE
            const float lfo3Out2 = fastSin(lfo3PhaseB_); // ~25s period -> HARMONICS
            const float lfo3Out3 = fastSin(lfo3PhaseC_); // ~64s period -> MORPH
            slewCvCurrent_ = slewLimiter_.next(slewCvTarget_, 0.005f, 1.15f, -0.35f, sampleRate_);

            const float lfoD = get(kLfoDepth) * 0.02f; const float timbre = mpc::clamp(baseTimbre + 0.12f * lfoD * lfo3Out1 + 0.10f * slewCvCurrent_, 0.02f, 0.98f);
            const float harmonics = mpc::clamp(baseHarm   + 0.11f * lfoD * lfo3Out2 + 0.08f * slewCvCurrent_, 0.02f, 0.98f);
            const float morph     = mpc::clamp(baseMorph  + 0.14f * lfoD * lfo3Out3, 0.02f, 0.98f);

            float stmixL = 0.0f;
            float stmixR = 0.0f;
            float plaitsBusL = 0.0f, plaitsBusR = 0.0f;

            // === LAYER 1: Melodic Plaits + Low-Pass Gate (t1 + QNT) ===
            for (int vi = 0; vi < kPlaitsVoices; ++vi)
            {
                PlaitsVoice& v = plaitsVoices_[vi];
                if (!v.active) continue;
                v.age++;

                float osc = 0.0f;
                const float phaseInc = v.freq * dt;
                if (model == 0)
                {
                    static const float kFmRatios[7] = {0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 4.0f, 5.0f};
                    const int rIdx = mpc::clamp(static_cast<int>(harmonics * 6.99f), 0, 6);
                    const float ratio = kFmRatios[rIdx];
                    const float modOut = fastSin(v.modPhase + morph * 0.22f * v.fbState);
                    v.fbState = modOut;
                    const float fmIndex = (0.25f + 3.8f * timbre) * v.env * kInvTwoPi;
                    osc = fastSin(v.phase + fmIndex * modOut);
                    v.phase += phaseInc; v.modPhase += phaseInc * ratio;
                    if (v.phase >= 1.0f) v.phase -= 1.0f;
                    if (v.modPhase >= 1.0f) v.modPhase -= std::floor(v.modPhase);
                }
                else if (model == 1)
                {
                    const float peakHarm = 1.0f + harmonics * 10.0f;
                    const float tilt = 0.4f + (1.0f - timbre) * 1.9f;
                    float hSum = 0.0f;
                    for (int h = 1; h <= 10; ++h)
                    {
                        const float hf = static_cast<float>(h);
                        if (hf * v.freq > sampleRate_ * 0.45f) break;
                        const float dist = (hf - peakHarm) / (1.8f + morph * 3.0f);
                        hSum += (std::exp(-0.5f * dist * dist) / std::pow(hf, tilt)) * fastSin(v.phase * hf);
                    }
                    osc = hSum * 0.55f;
                    v.phase += phaseInc;
                    if (v.phase >= 1.0f) v.phase -= 1.0f;
                }
                else if (model == 2)
                {
                    const int dLen = mpc::clamp(static_cast<int>(sampleRate_ / v.freq), 4, kMaxPluckDelay - 1);
                    const int rIdx = (v.pluckIdx - dLen + kMaxPluckDelay) % kMaxPluckDelay;
                    const float delOut = v.pluckDelay[rIdx];
                    const float w2 = 0.08f * morph;
                    const float invSum = 1.0f / (1.0f + w2);
                    const float firOut = (0.5f * (1.0f + timbre) * delOut + 0.5f * (1.0f - timbre) * v.firZ1 + w2 * v.firZ2) * invSum;
                    v.firZ2 = v.firZ1; v.firZ1 = delOut;
                    const float burst = (v.env > 0.78f) ? ((static_cast<float>(nextRng() & 0xFFFF) / 32767.5f - 1.0f) * v.env * 0.65f) : 0.0f;
                    const float fbGain = 0.980f + 0.014f * harmonics;
                    const float smp = stmlibSoftLimit(burst + fbGain * firOut);
                    v.pluckDelay[v.pluckIdx] = smp;
                    v.pluckIdx = (v.pluckIdx + 1) % kMaxPluckDelay;
                    osc = smp * 0.65f;
                }
                else
                {
                    static const float kF1[12] = {290.0f, 360.0f, 460.0f, 590.0f, 750.0f, 660.0f, 540.0f, 410.0f, 260.0f, 480.0f, 620.0f, 270.0f};
                    static const float kF2[12] = {840.0f, 790.0f, 780.0f, 910.0f, 1120.0f, 1680.0f, 1860.0f, 2120.0f, 2320.0f, 1340.0f, 1180.0f, 880.0f};
                    static const float kF3[12] = {2240.0f, 2320.0f, 2400.0f, 2430.0f, 2460.0f, 2490.0f, 2520.0f, 2760.0f, 3020.0f, 1690.0f, 2390.0f, 2200.0f};
                    static const float kF4[12] = {3300.0f, 3320.0f, 3350.0f, 3380.0f, 3400.0f, 3450.0f, 3500.0f, 3580.0f, 3650.0f, 3250.0f, 3380.0f, 3200.0f};

                    const float vPos = mpc::clamp(morph * 10.999f, 0.0f, 10.999f);
                    const int vi0 = static_cast<int>(vPos);
                    const float vf = vPos - static_cast<float>(vi0);

                    const float tract = 0.68f + 0.72f * timbre;
                    const float f1T = mpc::clamp((kF1[vi0] + vf * (kF1[vi0 + 1] - kF1[vi0])) * tract, 140.0f, sampleRate_ * 0.42f);
                    const float f2T = mpc::clamp((kF2[vi0] + vf * (kF2[vi0 + 1] - kF2[vi0])) * tract, 300.0f, sampleRate_ * 0.42f);
                    const float f3T = mpc::clamp((kF3[vi0] + vf * (kF3[vi0 + 1] - kF3[vi0])) * tract, 800.0f, sampleRate_ * 0.44f);
                    const float f4T = mpc::clamp((kF4[vi0] + vf * (kF4[vi0 + 1] - kF4[vi0])) * tract, 1200.0f, sampleRate_ * 0.45f);

                    v.f1Cur += 0.04f * (f1T - v.f1Cur);
                    v.f2Cur += 0.04f * (f2T - v.f2Cur);
                    v.f3Cur += 0.04f * (f3T - v.f3Cur);
                    v.f4Cur += 0.04f * (f4T - v.f4Cur);

                    const float p = v.phase;
                    float saw = 2.0f * p - 1.0f;
                    if (p < phaseInc)
                    {
                        const float t = p / std::max(1e-6f, phaseInc);
                        saw -= (t + t - t * t - 1.0f);
                    }
                    else if (p > 1.0f - phaseInc)
                    {
                        const float t = (p - 1.0f) / std::max(1e-6f, phaseInc);
                        saw -= (t * t + t + t + 1.0f);
                    }
                    const float glottalPulse = (p < 0.40f) ? fastSin(p * 1.25f) : (-0.30f * (1.0f - p));
                    const float samPulse = (p < (0.15f + 0.22f * harmonics)) ? 1.0f : -0.42f;
                    const float rawGlottal = (0.60f * saw + 0.40f * glottalPulse) * (1.0f - 0.50f * harmonics) + samPulse * (0.50f * harmonics);
                    v.glottalLp += 0.42f * (rawGlottal - v.glottalLp);

                    const float glottalOpenEnv = (p < 0.48f) ? fastSin(p * 1.0416f) : 0.12f;
                    const float rndBreath = (static_cast<float>(nextRng() & 0xFFFF) / 32767.5f - 1.0f);
                    const float breath = rndBreath * glottalOpenEnv * (0.08f + 0.12f * harmonics);
                    const float excVoice = v.glottalLp + breath;

                    auto runFormant = [dt](float freqHz, float qVal, float& ic1, float& ic2, float inSmp) -> float
                    {
                        const float g = std::tan(kPi * freqHz * dt);
                        const float k = 1.0f / qVal;
                        const float a1 = 1.0f / (1.0f + g * (g + k));
                        const float a2 = g * a1;
                        const float a3 = g * a2;
                        const float v3 = inSmp - ic2;
                        const float v1 = a1 * ic1 + a2 * v3;
                        const float v2 = ic2 + a2 * ic1 + a3 * v3;
                        ic1 = (std::fabs(2.0f * v1 - ic1) < 1e-15f) ? 0.0f : (2.0f * v1 - ic1);
                        ic2 = (std::fabs(2.0f * v2 - ic2) < 1e-15f) ? 0.0f : (2.0f * v2 - ic2);
                        return v1;
                    };

                    const float dampQ = 0.88f + 0.32f * (get(kDamping) * 0.01f);
                    const float q1 = (6.0f + 4.0f * harmonics) * dampQ;
                    const float q2 = (7.0f + 5.0f * harmonics) * dampQ;
                    const float q3 = (8.5f + 5.5f * harmonics) * dampQ;
                    const float y1 = runFormant(v.f1Cur, q1, v.f1Ic1, v.f1Ic2, excVoice) * 1.15f;
                    const float y2 = runFormant(v.f2Cur, q2, v.f2Ic1, v.f2Ic2, excVoice) * 0.85f;
                    const float y3 = runFormant(v.f3Cur, q3, v.f3Ic1, v.f3Ic2, excVoice) * 0.52f;
                    const float y4 = runFormant(v.f4Cur, 10.0f, v.f4Ic1, v.f4Ic2, excVoice) * 0.26f;

                    osc = stmlibSoftLimit((y1 + y2 + y3 + y4) * 0.90f);

                    v.phase += phaseInc;
                    if (v.phase >= 1.0f) v.phase -= 1.0f;
                }
                const float lpgCutoff = 180.0f + (1600.0f + 4200.0f * timbre) * v.env * v.env;
                const float lpgAlpha = mpc::clamp(2.0f * kPi * lpgCutoff * dt, 0.002f, 0.95f);
                v.lpState += lpgAlpha * (osc * v.env - v.lpState);
                if (!std::isfinite(v.lpState) || std::fabs(v.lpState) < 1e-15f) v.lpState = 0.0f;

                const float sig = v.lpState * v.velocity * 0.55f;
                const float pan = (vi == 0) ? -0.25f : 0.25f;
                plaitsBusL += sig * (0.5f - 0.5f * pan);
                plaitsBusR += sig * (0.5f + 0.5f * pan);

                if (v.held && runMode == 0)
                {
                    if (v.env > 0.85f) v.env *= plaitsDecay;
                }
                else
                {
                    v.env *= plaitsDecay;
                    if (v.env < 0.0001f) v.active = false;
                }
            }

            // === LAYER 2: Unquantized Rings Plucks / Chimes (t2 + unquantized V/OCT) ===
            int activeRingsVoices = 0;
            for (const auto& rv : ringsVoices_) if (rv.active) ++activeRingsVoices;
            const float polyTame = (activeRingsVoices > 1) ? (1.0f / (1.0f + 0.16f * static_cast<float>(activeRingsVoices - 1))) : 1.0f;
            float ringsBusL = 0.0f, ringsBusR = 0.0f;
            for (int ri = 0; ri < kRingsVoices; ++ri)
            {
                RingsVoice& r = ringsVoices_[ri];
                if (!r.active) continue;
                r.age++;
                if ((r.age & 63u) == 0u)
                {
                    const float glideAmt = get(kRingsGlide) * 0.011f;
                    const float ageSecPre = static_cast<float>(r.age) * dt; const float rGlideMult = (glideAmt > 0.01f) ? (1.0f - 0.35f * glideAmt * fastExpNeg(ageSecPre / (0.04f + 0.38f * glideAmt))) : 1.0f; const float glidedFreq = (r.freq * rGlideMult) * std::pow(2.0f, slewCvCurrent_ * glideAmt);
                    configureRingsVoice(r, glidedFreq, (r.velocity - 0.5f) - std::min(0.25f, static_cast<float>(r.age) / (sampleRate_ * 8.0f)));
                }

                const float rawNoise = (r.excEnv > 0.02f) ? ((static_cast<float>(nextRng() & 0xFFFF) / 32767.5f - 1.0f) * r.excEnv) : 0.0f;
                const float excAlpha = 0.12f + 0.78f * brightness;
                r.excLp += excAlpha * (rawNoise - r.excLp);
                const float rAgeSec = static_cast<float>(r.age) * dt; const float softAttack4ms = (rAgeSec < 0.004f) ? (rAgeSec * 250.0f) : 1.0f; const float exc = r.excLp * softAttack4ms * polyTame;
                r.excEnv *= ringsExcDecay;
                // natural exciter decay without continuous howl

                const int rMode = static_cast<int>(std::round(get(kRingsMode)));
                float resSum = 0.0f;
                const float ageSec = static_cast<float>(r.age) * dt; const float glideAmt = get(kRingsGlide) * 0.01f; const float rGlideMult = (glideAmt > 0.01f) ? (1.0f - 0.35f * glideAmt * fastExpNeg(ageSec / (0.04f + 0.38f * glideAmt))) : 1.0f; 
                if (r.held && runMode == 0)
                {
                    if (r.env > 0.78f) r.env *= r.envDecay;
                }
                else
                {
                    r.env *= r.envDecay;
                }
                                const float envDecay = r.env;
                

                if (rMode == 0) // Modal Bell (28-mode metallic resonator)
                {
                    for (int m = 0; m < activeModes; ++m)
                    {
                        const float inM = exc * r.gain[m];
                        const float v3 = inM - r.ic2[m];
                        const float v1 = r.a1[m] * r.ic1[m] + r.a2[m] * v3;
                        const float v2 = r.ic2[m] + r.a2[m] * r.ic1[m] + r.a3[m] * v3;
                        float n1 = 2.0f * v1 - r.ic1[m];
                        float n2 = 2.0f * v2 - r.ic2[m];
                        if (std::fabs(n1) < 1e-15f) n1 = 0.0f;
                        if (std::fabs(n2) < 1e-15f) n2 = 0.0f;
                        r.ic1[m] = n1;
                        r.ic2[m] = n2;
                        resSum += v1;
                    }
                    resSum *= 0.90f;
                }
                else if (rMode == 1) // String (bright plucked steel string)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float brightEnv = fastExpNeg(ageSec * (3.2f - 2.2f * brightness));
                    const float saw = (2.0f * ph - 1.0f) * brightEnv;
                    resSum = (fastSin(ph) * 0.65f + saw * (0.35f + 0.45f * brightness) + exc * 0.4f) * envDecay * 0.72f;
                }
                else if (rMode == 2) // Synth Pluck (snappy resonant triangle)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float tri = 4.0f * std::fabs(ph - 0.5f) - 1.0f;
                    const float fEnv = fastExpNeg(ageSec / (0.06f + 0.35f * brightness));
                    resSum = (tri * (0.55f + 0.45f * fEnv) + fastSin(frac01(ph * 2.0f)) * 0.35f * fEnv) * fastExpNeg(ageSec / (0.16f + 1.3f * damping)) * 0.78f;
                }
                else if (rMode == 3) // Soft Bow (slow cello/violin bow swell)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float swellIn = 1.0f - fastExpNeg(ageSec / 0.42f);
                    const float bowSaw = (2.0f * ph - 1.0f) * 0.35f * brightness;
                    resSum = (0.72f * fastSin(ph) + 0.34f * fastSin(frac01(ph * 2.0f)) + bowSaw) * swellIn * fastExpNeg(ageSec / (1.4f + 4.2f * damping)) * 0.72f;
                }
                else if (rMode == 4) // Handpan (hollow steel drum + octave & fifth)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float octEnv = fastExpNeg(ageSec / (0.28f + 1.4f * damping));
                    const float fifthEnv = fastExpNeg(ageSec / (0.14f + 0.75f * brightness));
                    const float thump = fastSin(frac01(ageSec * 115.0f)) * fastExpNeg(ageSec / 0.018f) * 0.38f;
                    resSum = (fastSin(ph) + fastSin(frac01(ph * 2.0f)) * (0.52f * octEnv) + fastSin(frac01(ph * 2.9966f)) * (0.32f * fifthEnv) + thump) * envDecay * 0.68f;
                }
                else if (rMode == 5) // Kalimba (percussive thumb-piano tine + wood box)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float tineClick = fastSin(frac01(ph * 6.26f)) * fastExpNeg(ageSec / 0.024f) * (0.45f + 0.5f * brightness);
                    const float woodBox = fastSin(frac01(ageSec * 175.0f)) * fastExpNeg(ageSec / 0.055f) * 0.36f;
                    resSum = (fastSin(ph) + tineClick + woodBox) * fastExpNeg(ageSec / (0.20f + 1.4f * damping)) * 0.74f;
                }
                else if (rMode == 6) // FM Bell (metallic DX7-style bell)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float modIdx = (0.35f + 0.75f * (get(kStructure) * 0.01f)) * fastExpNeg(ageSec / (0.14f + 0.95f * brightness));
                    resSum = fastSin(frac01(ph + modIdx * fastSin(frac01(ageSec * (r.freq * rGlideMult) * 3.5f)) + 4.0f)) * envDecay * 0.72f;
                }
                else if (rMode == 7) // Glass Harp (singing wet crystal rim)
                {
                    const float vib = 1.0f + 0.0045f * fastSin(frac01(ageSec * 5.2f));
                    const float ph = frac01(ageSec * (r.freq * rGlideMult) * vib);
                    const float swellIn = 1.0f - fastExpNeg(ageSec / 0.28f);
                    resSum = (0.78f * fastSin(ph) + 0.28f * fastSin(frac01(ph * 2.756f)) * (0.4f + 0.6f * brightness)) * swellIn * envDecay * 0.72f;
                }
                else if (rMode == 8) // Wood Marimba (hollow rosewood bar + 4th harmonic)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float bar4 = fastSin(frac01(ph * 3.98f)) * fastExpNeg(ageSec / 0.042f) * (0.38f + 0.55f * brightness);
                    resSum = (fastSin(ph) + bar4) * fastExpNeg(ageSec / (0.14f + 1.0f * damping)) * 0.78f;
                }
                else if (rMode == 9) // Tibetan Bowl (deep bronze singing bowl with beating harmonics)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float swell = 1.0f - fastExpNeg(ageSec / 0.34f);
                    const float beat = 0.75f + 0.25f * fastSin(frac01(ageSec * 3.1f));
                    const float m1 = fastSin(ph) * beat;
                    const float m2 = fastSin(frac01(ph * 2.773f)) * (0.55f * (0.35f + 0.65f * brightness));
                    const float m3 = fastSin(frac01(ph * 5.184f)) * (0.35f * brightness);
                    resSum = (m1 + m2 + m3) * swell * fastExpNeg(ageSec / (1.6f + 4.8f * damping)) * 0.65f;
                }
                else if (rMode == 10) // Steel Gong (explosive inharmonic crash & shimmer)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult) * 0.5f);
                    const float bloom = 1.0f - 0.65f * fastExpNeg(ageSec / 0.22f);
                    const float g1 = fastSin(ph);
                    const float g2 = fastSin(frac01(ph * 1.4142f)) * 0.58f;
                    const float g3 = fastSin(frac01(ph * 2.2361f)) * (0.48f * (0.4f + 0.6f * brightness));
                    const float g4 = fastSin(frac01(ph * 3.3166f)) * 0.42f * brightness;
                    resSum = (g1 + g2 + g3 + g4 + exc * 0.6f) * bloom * fastExpNeg(ageSec / (1.3f + 4.2f * damping)) * 0.55f;
                }
                else if (rMode == 11) // Crystal Chimes (high sparkling ice bells)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult) * 2.0f);
                    const float c1 = fastSin(ph) * 0.52f;
                    const float c2 = fastSin(frac01(ph * 2.01f)) * (0.52f + 0.35f * brightness);
                    const float c3 = fastSin(frac01(ph * 3.48f)) * (0.42f * brightness);
                    resSum = (c1 + c2 + c3) * fastExpNeg(ageSec / (0.8f + 3.0f * damping)) * 0.62f;
                }
                else if (rMode == 12) // Tubular Bell (heavy church chime)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float b1 = fastSin(ph) * 0.8f;
                    const float b2 = fastSin(frac01(ph * 1.498f)) * 0.55f;
                    const float b3 = fastSin(frac01(ph * 2.0f)) * 0.45f;
                    const float b4 = fastSin(frac01(ph * 2.996f)) * (0.38f * brightness) * fastExpNeg(ageSec / 0.4f);
                    resSum = (b1 + b2 + b3 + b4) * fastExpNeg(ageSec / (1.1f + 3.5f * damping)) * 0.58f;
                }
                else if (rMode == 13) // Nylon Guitar (warm classical finger-pluck)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float h2Env = fastExpNeg(ageSec / (0.11f + 0.28f * brightness));
                    const float nail = exc * fastExpNeg(ageSec / 0.012f) * 0.45f;
                    const float warm = fastSin(ph) + fastSin(frac01(ph * 2.0f)) * (0.58f * h2Env) + nail;
                    resSum = warm * fastExpNeg(ageSec / (0.26f + 1.4f * damping)) * 0.74f;
                }
                else if (rMode == 14) // Sitar Drone (distinctive curved-bridge buzz)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float bridgeBuzz = (std::fabs(fastSin(frac01(ph * 4.0f))) * 2.0f - 1.0f) * (0.48f + 0.45f * brightness) * fastExpNeg(ageSec / (0.45f + 1.6f * damping));
                    const float symp = fastSin(frac01(ph * 1.5f)) * 0.32f;
                    resSum = (fastSin(ph) * 0.65f + bridgeBuzz + symp) * fastExpNeg(ageSec / (0.65f + 2.6f * damping)) * 0.66f;
                }
                else if (rMode == 15) // Rhodes Tine (electric piano bell + warm bark)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float tineBell = fastSin(frac01(ph * 7.0f)) * fastExpNeg(ageSec / 0.032f) * (0.42f + 0.48f * brightness);
                    const float bark = fastSin(frac01(ph * 2.0f)) * fastExpNeg(ageSec / 0.16f) * 0.38f;
                    resSum = (fastSin(ph) + tineBell + bark) * fastExpNeg(ageSec / (0.50f + 2.4f * damping)) * 0.74f;
                }
                else if (rMode == 16) // Cello Pizz (thick woody string pluck)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult) * 0.5f);
                    const float woodBody = fastSin(frac01(ageSec * 135.0f)) * fastExpNeg(ageSec / 0.06f) * 0.48f;
                    const float str2 = fastSin(frac01(ph * 2.0f)) * fastExpNeg(ageSec / 0.14f) * (0.48f * (0.3f + 0.7f * brightness));
                    resSum = (fastSin(ph) * 0.85f + str2 + woodBody) * fastExpNeg(ageSec / (0.24f + 1.3f * damping)) * 0.76f;
                }
                else if (rMode == 17) // Space Tube (hollow wind-pipe odd harmonics)
                {
                    const float ph = frac01(ageSec * (r.freq * rGlideMult));
                    const float swell = 1.0f - fastExpNeg(ageSec / 0.18f);
                    const float h3 = fastSin(frac01(ph * 3.0f)) * (0.52f * (0.3f + 0.7f * brightness));
                    const float h5 = fastSin(frac01(ph * 5.0f)) * (0.34f * brightness);
                    resSum = (fastSin(ph) * 0.75f + h3 + h5 + exc * 0.25f) * swell * fastExpNeg(ageSec / (0.75f + 2.8f * damping)) * 0.66f;
                }
                else // rMode == 18: Ice Choir (formant vocal A-O-U resonator)
                {
                    const float vib = 1.0f + 0.0055f * fastSin(frac01(ageSec * 5.4f));
                    const float ph = frac01(ageSec * (r.freq * rGlideMult) * vib);
                    const float swell = 1.0f - fastExpNeg(ageSec / 0.36f);
                    const float formant = fastSin(frac01(ph * 2.0f)) * 0.45f + fastSin(frac01(ph * 3.0f)) * (0.35f * brightness) + fastSin(frac01(ph * 4.0f)) * 0.22f;
                    resSum = (fastSin(ph) * 0.65f + formant) * swell * fastExpNeg(ageSec / (1.05f + 3.6f * damping)) * 0.68f;
                }

                const float rVol = get(kRingsVol) * 0.01f;
                const float posTilt = 0.65f + 0.70f * (get(kPosition) * 0.01f); const float rSig = stmlibSoftLimit(resSum * posTilt * r.velocity) * rVol;
                const float pan = (ri == 0) ? 0.42f : -0.42f;
                ringsBusL += rSig * (0.5f - 0.5f * pan);
                ringsBusR += rSig * (0.5f + 0.5f * pan);

                if (r.excEnv < 0.0001f)
                {
                    r.tailSamples--;
                    if (r.tailSamples <= 0) r.active = false;
                }
            }

                        // === RINGS ANTI-HARSHNESS ENGINE (3.8kHz De-Harsh Band + Dynamic Peak Tamer) ===
            {
                const float rMono = 0.5f * (ringsBusL + ringsBusR);
                // Band-pass extraction around sensitive 3.8 kHz harshness zone
                deHarshLp1_ += 0.48f * (rMono - deHarshLp1_);
                deHarshLp2_ += 0.28f * (deHarshLp1_ - deHarshLp2_);
                const float harsh3k8 = deHarshLp1_ - deHarshLp2_;
                const float harshCut = 0.38f + 0.25f * (get(kBrightness) * 0.01f);
                ringsBusL -= harsh3k8 * harshCut;
                ringsBusR -= harsh3k8 * harshCut;

                // Dynamic Resonance Tamer (rounds sharp phase spikes on chords)
                const float rEnergy = 0.5f * (ringsBusL * ringsBusL + ringsBusR * ringsBusR);
                const float tCoeff = (rEnergy > ringsTamerEnv_) ? 0.008f : 0.0004f;
                ringsTamerEnv_ += tCoeff * (rEnergy - ringsTamerEnv_);
                const float rRms = std::sqrt(ringsTamerEnv_ + 1e-12f);
                if (rRms > 0.24f)
                {
                    const float gainTame = 0.45f + 0.55f * (0.24f / rRms);
                    ringsBusL *= gainTame;
                    ringsBusR *= gainTame;
                }
                stmixL += ringsBusL;
                stmixR += ringsBusR;
            }
            const float nBed = get(kNoiseBed) * 0.0022f;
            stmixL += redOut * nBed * 0.5f;
            stmixR += redOut * nBed;

            // === LAYER 3: Bogaudio LVCO (Follows Played Bass Note + 6 Waves + FM + 24dB LVCF CUT/RES) ===
            {
                float bassHz = 0.0f;
                float bassEnv = 0.0f;
                for (const auto& pv : plaitsVoices_)
                {
                    if (pv.active && pv.env > 0.01f)
                    {
                        if (bassHz == 0.0f || pv.freq < bassHz) { bassHz = pv.freq; bassEnv = pv.env; }
                    }
                }
                if (bassHz == 0.0f)
                {
                    for (const auto& rv : ringsVoices_)
                    {
                        if (rv.active && rv.env > 0.01f)
                        {
                            if (bassHz == 0.0f || rv.freq < bassHz) { bassHz = rv.freq; bassEnv = rv.env; }
                        }
                    }
                }
                if (bassHz == 0.0f && runMarbles)
                {
                    bassHz = 440.0f * std::pow(2.0f, (static_cast<float>(rootNote_) - 69.0f) / 12.0f);
                    bassEnv = 1.0f;
                }

                if (bassHz > 0.0f)
                {
                    const int octSemi = (static_cast<int>(std::round(get(kSubOct))) - 2) * 12;
                    const float fmDepth = get(kSubFm) * 0.01f;
                    const float targetHz = bassHz * std::pow(2.0f, static_cast<float>(octSemi) / 12.0f);
                    const float fmMod = 1.0f + fmDepth * (0.35f * redOut + 0.18f * fastSin(lvcoPhase_ * 2.0f));
                    const float subFreq = mpc::clamp(targetHz * fmMod, 24.0f, 2400.0f);
                    lvcoPhase_ += subFreq * dt;
                    if (lvcoPhase_ >= 1.0f) lvcoPhase_ -= 1.0f;

                    const int w = static_cast<int>(std::round(get(kLvcoWave)));
                    const float ph = lvcoPhase_;
                    float rawSub = 0.0f;
                    if (w == 0) rawSub = fastSin(ph);
                    else if (w == 1) { const float tr = 4.0f * std::fabs(ph - 0.5f) - 1.0f; rawSub = tr * (1.5f - 0.5f * tr * tr); }
                    else if (w == 2) rawSub = (2.0f * ph - 1.0f) * 0.85f;
                    else if (w == 3) rawSub = (1.0f - 2.0f * ph) * 0.85f;
                    else if (w == 4) rawSub = ((ph < 0.5f) ? 1.0f : -1.0f) * 0.78f;
                    else             rawSub = ((ph < 0.25f) ? 1.0f : -1.0f) * 0.78f;

                    const float baseCut = 45.0f * std::pow(145.0f, get(kLvcfCut) * 0.01f);
                    const float lvcfCut = mpc::clamp(baseCut * std::pow(2.0f, slewCvCurrent_ * 0.45f), 35.0f, 4500.0f);
                    const float lvcfRes = get(kLvcfRes) * 0.0096f;
                    const float filteredSub = lvcfL_.process2x(rawSub, lvcfCut, lvcfRes, sampleRate_);

                    const float sVol = get(kSubVol) * 0.01f;
                    const float subOut = filteredSub * bassEnv * (1.15f * sVol * sVol + 0.25f * sVol);
                    stmixL += subOut;
                    stmixR += subOut;
                }
            }

            // === LAYER 4: MI Clouds Granular Engine (32kHz Diffuser + Manual Density + Feedback) ===
            const float cMix = cloudMixSmoother_.process();
            const bool freeze = getBool(kFreeze) || (cMix > 0.97f);
            if (!freeze && cloudBufSize_ > 0)
            {
                
                cloudBufL_[cloudWriteIdx_] = stmlibSoftLimit(stmixL * 1.35f + cloudFbL_ * (get(kCloudsFb) * 0.0095f));
                cloudBufR_[cloudWriteIdx_] = stmlibSoftLimit(stmixR * 1.35f + cloudFbR_ * (get(kCloudsFb) * 0.0095f));
                cloudWriteIdx_ = (cloudWriteIdx_ + 1) % cloudBufSize_;
            }

            
            if (cloudBufSize_ > 16)
            {
                grainSpawnTimer_ += 1.0f;
                if (grainSpawnTimer_ >= nextSpawnSamples_)
                {
                    grainSpawnTimer_ = 0.0f;
                    const float baseInterval = sampleRate_ / (1.5f + 88.0f * cloudDens * cloudDens);
                    if (cloudDens > 0.52f)
                    {
                        const float rndInterval = 0.25f + 1.5f * (static_cast<float>(nextRng() & 0xFFFF) / 65535.0f);
                        nextSpawnSamples_ = std::max(32.0f, baseInterval * rndInterval);
                    }
                    else
                    {
                        nextSpawnSamples_ = std::max(32.0f, baseInterval);
                    }

                    for (int gi = 0; gi < kMaxGrains; ++gi)
                    {
                        if (!grains_[gi].active)
                        {
                            Grain& gr = grains_[gi];
                            gr.active = true;
                            gr.pos = 0.0f;
                            const float effLen = grainLenSamples * (0.35f + 0.85f * cloudDens); gr.invLen = 1.0f / std::max(64.0f, effLen);
                            const float jitter = (static_cast<float>(nextRng() & 0xFFFF) / 65535.0f - 0.5f) * (0.04f + 0.52f * cloudSize);
                            const float lookSpan = freeze ? mpc::clamp(0.04f + (1.0f - cloudPos) * 0.35f + jitter * 0.3f, 0.03f, 0.45f) : mpc::clamp(1.0f - cloudPos + jitter, 0.02f, 0.95f); const float lookback = lookSpan * static_cast<float>(cloudBufSize_ - 16);
                            float start = static_cast<float>(cloudWriteIdx_) - lookback;
                            if (start < 0.0f) start += static_cast<float>(cloudBufSize_);
                            gr.readIdx = start;
                            const int gpIdx = static_cast<int>(std::round(get(kGrainPitch)));
                            const float basePitchInc = (gpIdx == 0) ? 0.5f : ((gpIdx == 2) ? 2.0f : 1.0f);
                            gr.pitchInc = freeze ? (basePitchInc * (1.0f + 0.35f * fastSin(kPi * (cloudPos - 0.5f)))) : basePitchInc;
                            gr.pan = 0.18f + 0.64f * (static_cast<float>((nextRng() >> 8) & 0xFF) / 255.0f);
                            break;
                        }
                    }
                }
            }

            float cloudL = 0.0f;
            float cloudR = 0.0f;
            const float textMorph = mpc::clamp(1.0f - cloudSize * 1.3f, 0.0f, 1.0f);
            if (cloudBufSize_ > 16)
            {
                for (int gi = 0; gi < kMaxGrains; ++gi)
                {
                    Grain& gr = grains_[gi];
                    if (!gr.active) continue;
                    const float w = grainWindow(gr.pos, textMorph);
                    const int i0 = static_cast<int>(gr.readIdx) % cloudBufSize_;
                    const int im1 = (i0 - 1 + cloudBufSize_) % cloudBufSize_;
                    const int i1 = (i0 + 1) % cloudBufSize_;
                    const int i2 = (i0 + 2) % cloudBufSize_;
                    const float t = gr.readIdx - std::floor(gr.readIdx);

                    auto hermite = [](float xm1, float x0, float x1, float x2, float f) -> float {
                        const float c = (x1 - xm1) * 0.5f;
                        const float v = x0 - x1;
                        const float w = c + v;
                        const float a = w + v + (x2 - x0) * 0.5f;
                        const float bNeg = w + a;
                        return (((a * f) - bNeg) * f + c) * f + x0;
                    };
                    const float sL = hermite(cloudBufL_[im1], cloudBufL_[i0], cloudBufL_[i1], cloudBufL_[i2], t);
                    const float sR = hermite(cloudBufR_[im1], cloudBufR_[i0], cloudBufR_[i1], cloudBufR_[i2], t);
                    cloudL += sL * w * (1.0f - gr.pan);
                    cloudR += sR * w * gr.pan;

                    gr.readIdx += gr.pitchInc;
                    if (gr.readIdx >= static_cast<float>(cloudBufSize_)) gr.readIdx -= static_cast<float>(cloudBufSize_);
                    gr.pos += gr.invLen;
                    if (gr.pos >= 1.0f) gr.active = false;
                }
            }

            const float normGrains = 1.35f / std::sqrt(1.0f + 4.0f * cloudDens);
            cloudL *= normGrains;
            cloudR *= normGrains;

            const float diffAmt = mpc::clamp((get(kCloudsDiff) * 0.01f) * 0.72f, 0.0f, 0.72f);
            if (diffAmt > 0.01f)
            {
                const float srScale32k = sampleRate_ / 32000.0f;
                const int kLensL[4] = {
                    std::min(148, static_cast<int>(47 * srScale32k)),
                    std::min(148, static_cast<int>(73 * srScale32k)),
                    std::min(148, static_cast<int>(113 * srScale32k)),
                    std::min(148, static_cast<int>(149 * srScale32k))
                };
                const int kLensR[4] = {
                    std::min(156, static_cast<int>(53 * srScale32k)),
                    std::min(156, static_cast<int>(79 * srScale32k)),
                    std::min(156, static_cast<int>(127 * srScale32k)),
                    std::min(156, static_cast<int>(157 * srScale32k))
                };
                for (int st = 0; st < 4; ++st)
                {
                    int il = cloudDiffIdx_[st] % kLensL[st];
                    float dl = cloudDiffL_[st][il];
                    float vl = cloudL - diffAmt * dl;
                    cloudDiffL_[st][il] = (std::fabs(vl) < 1e-15f) ? 0.0f : vl;
                    cloudL = dl + diffAmt * vl;

                    int ir = cloudDiffIdx_[st] % kLensR[st];
                    float dr = cloudDiffR_[st][ir];
                    float vr = cloudR - diffAmt * dr;
                    cloudDiffR_[st][ir] = (std::fabs(vr) < 1e-15f) ? 0.0f : vr;
                    cloudR = dr + diffAmt * vr;

                    cloudDiffIdx_[st]++;
                }
            }

            cloudFbL_ = (std::fabs(cloudL) < 1e-15f) ? 0.0f : cloudL;
            cloudFbR_ = (std::fabs(cloudR) < 1e-15f) ? 0.0f : cloudR;

            const float clBusL = plaitsBusL * (1.0f - 0.62f * cMix) + cloudL * cMix;
            const float clBusR = plaitsBusR * (1.0f - 0.62f * cMix) + cloudR * cMix;
            const float pVol = get(kPlaitsVol) * 0.01f;
            const float preRevL = stmixL + clBusL * 0.906f * pVol;
            const float preRevR = stmixR + clBusR * 0.906f * pVol;

            // === LAYER 5: Valley Plateau / Dattorro Reverb ===
            const float rWet = revMixSmoother_.process();
            float revOutL = 0.0f;
            float revOutR = 0.0f;
            if (rWet > 0.0005f)
            {
                const float decay = 0.50f + 0.482f * (get(kRevDecay) * 0.01f);
                constexpr float kInDiff1 = 0.75f;
                constexpr float kInDiff2 = 0.625f;
                constexpr float kDecDiff1 = 0.70f;
                constexpr float kDecDiff2 = 0.50f;

                auto procAp = [this](std::vector<float>& buf, int slot, float in, float coeff) -> float
                {
                    const int len = static_cast<int>(buf.size());
                    int idx = revIdx_[slot];
                    const float d = buf[idx];
                    const float v = in - coeff * d;
                    buf[idx] = (std::fabs(v) < 1e-15f) ? 0.0f : v;
                    revIdx_[slot] = (idx + 1) % len;
                    return d + coeff * v;
                };

                // Valley Plateau input HPF (~110 Hz) + LPF (~8.5 kHz) pre-conditioning
                revHpL_ += 0.016f * (preRevL - revHpL_);
                revHpR_ += 0.016f * (preRevR - revHpR_);
                revInLpL_ += 0.55f * ((preRevL - revHpL_) - revInLpL_);
                revInLpR_ += 0.55f * ((preRevR - revHpR_) - revInLpR_);
                const float shimAmt = get(kShimmer) * 0.012f; const float shimL = (std::fabs(revInLpL_) - 0.6366f * std::fabs(revInLpL_)) * 0.0f + (std::fabs(revInLpL_) - revInLpL_ * 0.5f) * (shimAmt * 0.45f); const float hpInL = revInLpL_ + shimL;
                const float shimR = (std::fabs(revInLpR_) - revInLpR_ * 0.5f) * (shimAmt * 0.45f); const float hpInR = revInLpR_ + shimR;
                float dL = procAp(ap1L_, 0, hpInL * 0.5f, kInDiff1);
                dL = procAp(ap2L_, 1, dL, kInDiff1);
                dL = procAp(ap3L_, 2, dL, kInDiff2);
                dL = procAp(ap4L_, 3, dL, kInDiff2);

                float dR = procAp(ap1R_, 4, hpInR * 0.5f, kInDiff1);
                dR = procAp(ap2R_, 5, dR, kInDiff1);
                dR = procAp(ap3R_, 6, dR, kInDiff2);
                dR = procAp(ap4R_, 7, dR, kInDiff2);

                lfoRev1_ += 0.37f * dt; if (lfoRev1_ >= 1.0f) lfoRev1_ -= 1.0f;
                lfoRev2_ += 0.53f * dt; if (lfoRev2_ >= 1.0f) lfoRev2_ -= 1.0f;
                const float rModAmt = get(kRevMod) * 0.02f; const float mod1 = fastSin(lfoRev1_) * 8.0f * rModAmt;
                const float mod2 = fastSin(lfoRev2_) * 8.0f * rModAmt;

                auto readTank = [this](std::vector<float>& buf, int slot, float in, float modOfs) -> float
                {
                    const int len = static_cast<int>(buf.size());
                    int wIdx = revIdx_[slot];
                    buf[wIdx] = (std::fabs(in) < 1e-15f) ? 0.0f : in;
                    float rPos = static_cast<float>(wIdx) - (static_cast<float>(len - 12) + modOfs);
                    if (rPos < 0.0f) rPos += static_cast<float>(len);
                    const int i0 = static_cast<int>(rPos) % len;
                    const int i1 = (i0 + 1) % len;
                    const float fr = rPos - std::floor(rPos);
                    revIdx_[slot] = (wIdx + 1) % len;
                    return buf[i0] + fr * (buf[i1] - buf[i0]);
                };

                float tL = stmlibSoftLimit(dL + decay * tankLpR_);
                tL = procAp(tankAp1L_, 8, tL, -kDecDiff1);
                tL = readTank(tankDel1L_, 9, tL, mod1);
                const float rDampLp = 0.12f + 0.65f * (1.0f - get(kRevDamp) * 0.01f); tankLpL_ += rDampLp * (tL - tankLpL_);
                if (std::fabs(tankLpL_) < 1e-15f) tankLpL_ = 0.0f;
                tL = procAp(tankAp2L_, 10, tankLpL_ * decay, kDecDiff2);
                revOutL = readTank(tankDel2L_, 11, tL, 0.0f);

                float tR = stmlibSoftLimit(dR + decay * tankLpL_);
                tR = procAp(tankAp1R_, 12, tR, -kDecDiff1);
                tR = readTank(tankDel1R_, 13, tR, mod2);
                tankLpR_ += rDampLp * (tR - tankLpR_);
                if (std::fabs(tankLpR_) < 1e-15f) tankLpR_ = 0.0f;
                tR = procAp(tankAp2R_, 14, tankLpR_ * decay, kDecDiff2);
                revOutR = readTank(tankDel2R_, 15, tR, 0.0f);
            }

            const float wetMix = rWet * 0.68f;
            float postL = preRevL * (1.0f - 0.35f * wetMix) + revOutL * wetMix;
            float postR = preRevR * (1.0f - 0.35f * wetMix) + revOutR * wetMix;

                        // Stereo Chorus + Stereo Width + Tape Saturation Drive
            {
                const float chAmt = get(kChorus) * 0.008f;
                if (chAmt > 0.0005f)
                {
                    const float chMod = fastSin(lfoRev1_ * 1.7f);
                    const float tmpL = postL + chAmt * postR * (0.7f + 0.3f * chMod);
                    const float tmpR = postR + chAmt * postL * (0.7f - 0.3f * chMod);
                    postL = tmpL;
                    postR = tmpR;
                }
                const float wAmt = get(kStereoWidth) * 0.01f;
                const float midS  = 0.5f * (postL + postR);
                const float sideS = 0.5f * (postL - postR) * wAmt;
                postL = midS + sideS;
                postR = midS - sideS;

                const float tDrive = 1.0f + (get(kTapeDrive) * 0.04f);
                if (tDrive > 1.01f)
                {
                    const float invT = 1.0f / stmlibSoftLimit(tDrive);
                    postL = stmlibSoftLimit(postL * tDrive) * invT;
                    postR = stmlibSoftLimit(postR * tDrive) * invT;
                }
            }
                        // Master DC-Blocker (prevents DC offset pegging MPC meters while audio is quiet)
            {
                const float dcL = postL - dcInL_ + 0.9965f * dcOutL_;
                dcInL_ = postL;
                dcOutL_ = dcL;
                postL = dcL;

                const float dcR = postR - dcInR_ + 0.9965f * dcOutR_;
                dcInR_ = postR;
                dcOutR_ = dcR;
                postR = dcR;
                postL = 0.841f * std::tanh(postL / 0.841f);
                postR = 0.841f * std::tanh(postR / 0.841f);
            }
            const float toneNorm = toneSmoother_.process();
            const float cutoff = 400.0f * std::pow(35.0f, toneNorm);
            const float alpha = mpc::clamp(2.0f * kPi * cutoff * dt, 0.001f, 0.99f);
            toneStateL_ += alpha * (postL - toneStateL_);
            toneStateR_ += alpha * (postR - toneStateR_);
            if (std::fabs(toneStateL_) < 1e-15f) toneStateL_ = 0.0f;
            if (std::fabs(toneStateR_) < 1e-15f) toneStateR_ = 0.0f;

            const float gain = outGainSmoother_.process();
            if (outL) outL[i] = wm8731Stage(toneStateL_ * gain);
            if (outR) outR[i] = wm8731Stage(toneStateR_ * gain);
        }
    }

private:
    struct PlaitsVoice
    {
        bool active = false;
        int note = -1;
        float freq = 220.0f;
        float velocity = 0.8f;
        float phase = 0.0f;
        float modPhase = 0.0f;
        float fbState = 0.0f;
        float env = 0.0f;
        bool held = false;
        float lpState = 0.0f;
        uint32_t age = 0;

        int pluckIdx = 0;
        float firZ1 = 0.0f;
        float firZ2 = 0.0f;
        std::array<float, kMaxPluckDelay> pluckDelay{};
        float f4Ic1 = 0.0f, f4Ic2 = 0.0f;
        float f1Cur = 400.0f, f2Cur = 1100.0f, f3Cur = 2400.0f, f4Cur = 3350.0f;
        float glottalLp = 0.0f;
        float f1Ic1 = 0.0f, f1Ic2 = 0.0f, f2Ic1 = 0.0f, f2Ic2 = 0.0f, f3Ic1 = 0.0f, f3Ic2 = 0.0f;
    };

        static inline float fastExpNeg(float x) noexcept
    {
        if (x <= 0.0f) return 1.0f;
        if (x > 16.0f) return 0.0f;
        const float d = 1.0f + x * (1.0f + x * (0.48f + 0.235f * x));
        return 1.0f / d;
    }

    struct RingsVoice
    {
        bool active = false;
        int note = -1;
        float freq = 330.0f;
        float velocity = 0.8f;
        float excEnv = 0.0f; float excLp = 0.0f;
        float env = 1.0f;
        float envDecay = 0.9999f;
        bool held = false;
        int tailSamples = 0;
        uint32_t age = 0;

        std::array<float, kNumModes> ic1{};
        std::array<float, kNumModes> ic2{};
        std::array<float, kNumModes> a1{};
        std::array<float, kNumModes> a2{};
        std::array<float, kNumModes> a3{};
        std::array<float, kNumModes> gain{};
    };

    struct Grain
    {
        bool active = false;
        float pos = 0.0f;
        float invLen = 0.001f;
        float readIdx = 0.0f;
        float pitchInc = 1.0f;
        float pan = 0.5f;
    };

    void configureRingsVoice(RingsVoice& r, float baseFreq, float modOffset)
    {
        const float structure = get(kStructure) * 0.01f;
        const float brightness = mpc::clamp(get(kBrightness) * 0.01f + 0.08f * modOffset, 0.05f, 0.98f);
        const float damping = mpc::clamp(get(kDamping) * 0.01f + 0.06f * slewCvCurrent_, 0.05f, 0.98f);
        const float pos = mpc::clamp(get(kPosition) * 0.01f + 0.05f * fastSin(lfo3Phase_) + 0.04f * modOffset, 0.02f, 0.98f);

        const float stiffness = structure * structure * 0.68f;
        const float baseQ = std::min(380.0f, 34.0f * std::pow(18.0f, damping));
        const float qLoss = brightness * (2.0f - brightness) * 0.85f + 0.15f;
        const float dampRate = 0.45f + (1.0f - qLoss) * 1.4f;
        constexpr float kPi = 3.14159265358979323846f;

        for (int m = 0; m < kNumModes; ++m)
        {
            const float kf = static_cast<float>(m + 1);
            const float modeFreq = baseFreq * kf * std::sqrt(1.0f + stiffness * kf * kf);
            if (modeFreq >= std::min(9200.0f, sampleRate_ * 0.32f))
            {
                r.gain[m] = 0.0f;
                continue;
            }
            const float hfDamp = (modeFreq > 3500.0f) ? (3500.0f / modeFreq) : 1.0f; const float modeQ = std::max(4.0f, (baseQ * hfDamp) / std::pow(kf, dampRate));
            const float g = std::tan(kPi * modeFreq / sampleRate_);
            const float k = 1.0f / modeQ;
            const float a1 = 1.0f / (1.0f + g * (g + k));
            r.a1[m] = a1;
            r.a2[m] = g * a1;
            r.a3[m] = g * r.a2[m];

            const float spatial = std::fabs(std::sin(kPi * kf * pos));
            const float brightWeight = std::pow(brightness + 0.15f, kf * 0.14f);
            r.gain[m] = (spatial * brightWeight) / std::sqrt(kf);
        }
    }

    void initSeeds()
    {
        for (int i = 0; i < 16; ++i) seeds_[i] = nextRng();
    }

    uint32_t nextRng()
    {
        rng_ ^= (rng_ << 13);
        rng_ ^= (rng_ >> 17);
        rng_ ^= (rng_ << 5);
        return rng_;
    }

    float shapeMarblesSpread(float u01, float sp) const
    {
        // Manual p.9 & p.12-13: 0=constant, 0.5=bell curve, 0.65=uniform, 1.0=bimodal extremes
        const float centered = u01 * 2.0f - 1.0f; // -1..+1
        if (sp <= 0.5f)
        {
            // Bell-like curve scaled by spread width
            const float bell = centered * (0.45f + 0.55f * centered * centered);
            return bell * (sp * 2.0f);
        }
        else if (sp <= 0.7f)
        {
            // Morph from bell to uniform across full range
            const float t = (sp - 0.5f) * 5.0f;
            const float bell = centered * (0.45f + 0.55f * centered * centered);
            return bell + t * (centered - bell);
        }
        else
        {
            // Morph from uniform to bimodal extremes (octave jumps at 100%)
            const float t = (sp - 0.7f) / 0.3f;
            const float sign = (centered >= 0.0f) ? 1.0f : -1.0f;
            const float mag = std::pow(std::fabs(centered), 1.0f - 0.85f * t);
            return sign * mag;
        }
    }

    void stepMarbles()
    {
        stepCounter_++;
        const float dj = get(kDejavu) * 0.01f;
        const int loopLenSteps = (static_cast<int>(std::round(get(kLoopLen))) + 1) * 4;
        loopIndex_ %= loopLenSteps;

        // Manual p.7 & p.16:
        // < 0.47: mutate loop; 0.47..0.53: virtual notch (locked loop); > 0.53: random jump/shuffle inside loop
        int readSlot = loopIndex_;
        if (dj < 0.47f)
        {
            const float mutateProb = 1.0f - (dj / 0.47f);
            const float r = static_cast<float>(nextRng() & 0xFFFF) / 65535.0f;
            if (r < mutateProb) seeds_[loopIndex_] = nextRng();
        }
        else if (dj > 0.53f)
        {
            const float shuffleProb = (dj - 0.53f) / 0.47f;
            const float r = static_cast<float>(nextRng() & 0xFFFF) / 65535.0f;
            if (r < shuffleProb)
            {
                readSlot = static_cast<int>(nextRng() % loopLenSteps);
            }
        }

        const uint32_t seed = seeds_[readSlot];
        loopIndex_ = (loopIndex_ + 1) % loopLenSteps;

        const float sp = get(kSpread) * 0.01f;
        const float u1 = static_cast<float>(seed & 0x0FFF) / 4095.0f;
        const float u2 = static_cast<float>((seed >> 12) & 0x0FFF) / 4095.0f;
        const float uCoin = static_cast<float>((seed >> 24) & 0xFF) / 255.0f;

        // Marbles Right X Bias = 0.29639 (downward register gravity)
        const float biasExp = 2.2f - 2.4f * (get(kMarblesBias) * 0.01f);
        const float biasedU1 = std::pow(mpc::clamp(u1, 0.0001f, 0.9999f), mpc::clamp(biasExp, 0.35f, 2.5f));
        const float norm1 = shapeMarblesSpread(biasedU1, sp);
        const float norm2 = shapeMarblesSpread(u2, sp);

        // X3 -> SLEW BGA -> Sub-bass foundation
        slewCvTarget_ = norm1;

        // t1 (jittery master clock) -> Rings STRUM (per patch.json cable 5920803832499144)
        const float trigProb = 0.15f + 0.80f * (get(kMarblesBias) * 0.01f); if (uCoin < trigProb)
        {
            const float ringsNote = static_cast<float>(rootNote_) + norm2 * 14.0f;
            const float freq = 440.0f * std::pow(2.0f, (ringsNote - 69.0f) / 12.0f);
            triggerRings(freq * std::pow(2.0f, 8.60241f / 12.0f), 0.55f + 0.45f * u1);
        }

        // t2 (syncopated coin-toss stored in loop) -> Quantized Plaits + Offset (per patch.json cable 7255671959735470)
        if (uCoin > (1.0f - 0.56747f))
        {
            const float rawNote = static_cast<float>(rootNote_) + norm1 * 18.0f;
            const int note = quantizeScale(rawNote, static_cast<int>(std::round(get(kScale))));
            triggerPlaits(note, 0.72f + 0.28f * u2);
        }

        if (false)
        {
            const float unquantNote = static_cast<float>(rootNote_) + norm2 * 20.0f;
            const float freq = mpc::clamp(440.0f * std::pow(2.0f, (unquantNote - 69.0f) / 12.0f), 80.0f, 3200.0f);
            triggerRings(freq * std::pow(2.0f, 20.60241f / 12.0f), 0.55f + 0.45f * u1);
        }
    }

    int quantizeScale(float rawNote, int scaleIdx) const
    {
        static const int kMinor[7]      = {0, 2, 3, 5, 7, 8, 10};
        static const int kMajor[7]      = {0, 2, 4, 5, 7, 9, 11};
        static const int kPentatonic[5] = {0, 2, 4, 7, 9};
        static const int kDorian[7]     = {0, 2, 3, 5, 7, 9, 10};
        static const int kHarmMinor[7]  = {0, 2, 3, 5, 7, 8, 11};
        static const int kBlues[6]      = {0, 3, 5, 6, 7, 10};
        static const int kInsen[5]      = {0, 1, 5, 7, 10};
        static const int kPelog[5]      = {0, 1, 3, 7, 8};

        const int* deg = kPentatonic;
        int count = 5;
        if (scaleIdx == 0) { deg = kMinor; count = 7; }
        else if (scaleIdx == 1) { deg = kMajor; count = 7; }
        else if (scaleIdx == 3) { deg = kDorian; count = 7; }
        else if (scaleIdx == 4) { deg = kHarmMinor; count = 7; }
        else if (scaleIdx == 5) { deg = kBlues; count = 6; }
        else if (scaleIdx == 6) { deg = kInsen; count = 5; }
        else if (scaleIdx == 7) { deg = kPelog; count = 5; }

        const int rounded = static_cast<int>(std::round(rawNote));
        const int diff = rounded - rootNote_;
        const int oct = static_cast<int>(std::floor(static_cast<float>(diff) / 12.0f));
        const int semi = diff - oct * 12;

        int best = deg[0];
        int minD = 999;
        for (int i = 0; i < count; ++i)
        {
            const int d = std::abs(semi - deg[i]);
            if (d < minD) { minD = d; best = deg[i]; }
        }
        // GrandeModular Quantizer.hpp: also check octave wrap-around (+12 semitones)
        if (std::abs(semi - (deg[0] + 12)) < minD) { minD = std::abs(semi - (deg[0] + 12)); best = deg[0] + 12; }
        if (std::abs(semi - (deg[count - 1] - 12)) < minD) best = deg[count - 1] - 12;
        return mpc::clamp(rootNote_ + oct * 12 + best, 36, 96);
    }

    void triggerPlaits(int note, float velocity)
    {
        if (velocity <= 0.001f) { releaseNote(note); return; }
        const int maxVoices = mpc::clamp(static_cast<int>(std::round(get(kVoices))) + 1, 1, kPlaitsVoices);
        for (int vi = maxVoices; vi < kPlaitsVoices; ++vi) { plaitsVoices_[vi].active = false; plaitsVoices_[vi].held = false; }
        int idx = 0;
        if (maxVoices > 1)
        {
            bool foundFree = false;
            for (int vi = 0; vi < maxVoices; ++vi)
            {
                if (!plaitsVoices_[vi].active) { idx = vi; foundFree = true; break; }
            }
            if (!foundFree)
            {
                uint32_t maxAge = 0;
                for (int vi = 0; vi < maxVoices; ++vi)
                {
                    if (plaitsVoices_[vi].age >= maxAge) { maxAge = plaitsVoices_[vi].age; idx = vi; }
                }
            }
        }

        PlaitsVoice& v = plaitsVoices_[idx];
        v.active = true;
        v.note = note;
        v.freq = mpc::clamp(440.0f * std::pow(2.0f, (static_cast<float>(note) - 69.0f) / 12.0f), 27.5f, sampleRate_ * 0.42f);
        v.velocity = velocity;
        v.phase = 0.0f;
        v.modPhase = 0.0f;
        v.fbState = 0.0f;
        v.env = 1.0f;
        v.held = true;
        v.age = 0;
        v.pluckIdx = 0;
        v.firZ1 = 0.0f;
        v.firZ2 = 0.0f;
        v.pluckDelay.fill(0.0f);
    }

    void triggerRings(float freq, float velocity)
    {
        if (velocity <= 0.001f) return;
        const int maxVoices = mpc::clamp(static_cast<int>(std::round(get(kVoices))) + 1, 1, kRingsVoices);
        for (int vi = maxVoices; vi < kRingsVoices; ++vi) { ringsVoices_[vi].active = false; ringsVoices_[vi].held = false; }
        int idx = 0;
        if (maxVoices > 1)
        {
            bool foundFree = false;
            for (int vi = 0; vi < maxVoices; ++vi)
            {
                if (!ringsVoices_[vi].active) { idx = vi; foundFree = true; break; }
            }
            if (!foundFree)
            {
                uint32_t maxAge = 0;
                for (int vi = 0; vi < maxVoices; ++vi)
                {
                    if (ringsVoices_[vi].age >= maxAge) { maxAge = ringsVoices_[vi].age; idx = vi; }
                }
            }
        }

        RingsVoice& r = ringsVoices_[idx];
        r.active = true;
        r.note = static_cast<int>(std::round(69.0f + 12.0f * std::log2(mpc::clamp(freq, 20.0f, 20000.0f) / 440.0f)));
        r.freq = mpc::clamp(freq, 40.0f, sampleRate_ * 0.42f);
        r.velocity = velocity;
        r.excEnv = 1.0f;
        r.age = 0;
        r.excLp = 0.0f;
        r.ic1.fill(0.0f);
        r.ic2.fill(0.0f);

        const float damping = get(kDamping) * 0.01f;
        r.env = 1.0f;
        r.held = true;
        r.envDecay = std::exp(-1.0f / (sampleRate_ * (0.35f + 3.2f * damping)));
        r.tailSamples = static_cast<int>(sampleRate_ * (0.30f + 2.4f * damping));
        configureRingsVoice(r, r.freq, velocity - 0.5f);
    }

    void releaseNote(int note)
    {
        for (auto& v : plaitsVoices_)
            if (v.active && v.note == note) v.held = false;
        for (auto& r : ringsVoices_)
            if (r.active && r.note == note) r.held = false;
    }

    void allNotesOff()
    {
        panicMuted_ = true;
        for (auto& gr : grains_) gr.active = false;
        for (auto& v : plaitsVoices_) { v.active = false; v.env = 0.0f; }
        for (auto& r : ringsVoices_) { r.active = false; r.excEnv = 0.0f; r.tailSamples = 0; }
    }

    float sampleRate_ = 44100.0f;
    std::array<float, kSinLutSize + 1> sinLut_{};
    std::array<float, kWinLutSize + 1> hannLut_{};
    std::array<float, kWinLutSize + 1> triLut_{};

    std::array<PlaitsVoice, kPlaitsVoices> plaitsVoices_{};
    std::array<RingsVoice, kRingsVoices> ringsVoices_{};

    uint32_t seeds_[16]{};
    uint32_t rng_ = 0x2468ACE1u;
    int loopIndex_ = 0;
    uint32_t stepCounter_ = 0;
    float timerSec_ = 0.0f;
    float redNoiseJitter_ = 0.0f;
    float lfo3Phase_ = 0.0f, lfo3PhaseB_ = 0.333333f, lfo3PhaseC_ = 0.666667f;
    BogaudioShapedSlew slewLimiter_;
    float slewCvCurrent_ = 0.0f;
    float slewCvTarget_ = 0.0f;
    float lvcoPhase_ = 0.0f;
    BogaudioLVCF lvcfL_;
    BogaudioLVCF lvcfR_;
    int rootNote_ = 60;
    bool panicMuted_ = false;

    int cloudBufSize_ = 0;
    std::vector<float> cloudBufL_;
    std::vector<float> cloudBufR_;
    int cloudWriteIdx_ = 0;
    float grainSpawnTimer_ = 0.0f;
    float nextSpawnSamples_ = 400.0f;
    float cloudFbL_ = 0.0f;
    float freezeEnv_ = 0.0f;
    float dcInL_ = 0.0f, dcOutL_ = 0.0f, dcInR_ = 0.0f, dcOutR_ = 0.0f;
    float deHarshLp1_ = 0.0f, deHarshLp2_ = 0.0f, ringsTamerEnv_ = 0.0f;
    float safeEnv_ = 0.0f, safeLpL_ = 0.0f, safeLpR_ = 0.0f;
    float warmMidL_ = 0.0f, warmMidR_ = 0.0f;
    float cloudFbR_ = 0.0f;
    std::array<std::array<float, 149>, 4> cloudDiffL_{};
    std::array<std::array<float, 157>, 4> cloudDiffR_{};
    std::array<int, 4> cloudDiffIdx_{};
    std::array<Grain, kMaxGrains> grains_{};

    std::vector<float> ap1L_, ap2L_, ap3L_, ap4L_;
    std::vector<float> ap1R_, ap2R_, ap3R_, ap4R_;
    std::vector<float> tankAp1L_, tankDel1L_, tankAp2L_, tankDel2L_;
    std::vector<float> tankAp1R_, tankDel1R_, tankAp2R_, tankDel2R_;
    std::array<int, 16> revIdx_{};
    float tankLpL_ = 0.0f;
    float tankLpR_ = 0.0f;
    float revHpL_ = 0.0f;
    float revHpR_ = 0.0f;
    float revInLpL_ = 0.0f;
    float revInLpR_ = 0.0f;
    float lfoRev1_ = 0.0f;
    float lfoRev2_ = 0.25f;

    float toneStateL_ = 0.0f;
    float toneStateR_ = 0.0f;
    Smoother outGainSmoother_;
    Smoother toneSmoother_;
    Smoother cloudMixSmoother_;
    Smoother revMixSmoother_;
};

MPC_PLUGIN_ENTRY(AmbientRack)