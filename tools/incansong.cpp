/* incansong.cpp -- synthesizes the Incan faction song, an 8-bit chiptune, into a WAV file.
 *
 * "Inti Raymi" (the festival of the sun): an ORIGINAL huayno in A minor pentatonic, 2/4 at
 * 112 bpm, written for bunmei.  It does not quote any existing song.  Four NES-like voices:
 *   - quena (lead): 25% pulse with delayed vibrato;
 *   - charango: 12.5% pulse, plucked sixteenth arpeggios over the chord of the bar;
 *   - bass: 4-bit stepped triangle, root and fifth;
 *   - bombo + shaker: pitch-dropping kick and LFSR noise.
 * Form: 2 bars intro (charango, bass, drums), theme A (8 bars), theme B an octave-ish higher
 * (8 bars), final A held with a short ring.  About 20 s.  Deterministic: same binary, same file.
 * Mono 16-bit 44.1 kHz like the other faction songs, normalized to about -16 LUFS as they are.
 *
 * Usage: g++ -O2 -std=c++17 tools/incansong.cpp -o tmp/incansong && ./tmp/incansong sounds/incan.wav
 */
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <vector>

static const int    SR = 44100;
static const double BPM = 112.0;
static const double SIXTEENTH = 60.0/BPM/4.0;
static const int    STEPS_PER_BAR = 8;          // 2/4: eight sixteenths a bar.
static const double TAIL = 1.5;                 // Ring after the last bar.
static const double TARGET_RMS_DB = -14.5;     // Lands at about -16 LUFS (ffmpeg ebur128).
static const double LOWPASS_HZ = 6000.0;       // Smooths the raw pulses, as the other songs sound.

struct Note { int midi; int len; };             // midi 0 = rest; len in sixteenths.

// Melody, bar by bar.  Huayno rhythm: eighth, sixteenth, sixteenth.
static const std::vector<std::vector<Note>> MELODY = {
    // Intro: no lead.
    {{0,8}}, {{0,8}},
    // Theme A.
    {{76,2},{76,1},{74,1},{72,2},{74,2}},
    {{76,2},{79,1},{76,1},{74,4}},
    {{72,2},{72,1},{69,1},{67,2},{69,2}},
    {{72,2},{74,1},{72,1},{69,4}},
    {{76,2},{76,1},{74,1},{72,2},{74,2}},
    {{76,2},{79,1},{76,1},{74,4}},
    {{72,2},{74,1},{72,1},{69,2},{67,2}},
    {{69,6},{0,2}},
    // Theme B.
    {{81,2},{81,1},{79,1},{76,2},{79,2}},
    {{81,2},{84,1},{81,1},{79,4}},
    {{76,2},{79,1},{76,1},{74,2},{72,2}},
    {{74,2},{76,1},{74,1},{72,4}},
    {{81,2},{81,1},{79,1},{76,2},{79,2}},
    {{81,2},{79,1},{76,1},{79,4}},
    {{76,2},{74,1},{72,1},{74,2},{72,2}},
    {{69,8}},
};

// Chord of each bar: root midi (bass octave) and whether it is minor.
struct Chord { int root; bool minor; };
static const Chord AM = {45,true}, C = {48,false}, G = {43,false};
static const std::vector<Chord> CHORDS = {
    AM, AM,
    AM, C, G, AM, AM, C, G, AM,
    AM, AM, C, G, AM, C, G, AM,
};

static double midiHz(int m) { return 440.0*pow(2.0, (m-69)/12.0); }

static std::vector<double> mix;

// Pulse wave with the given duty cycle; ADSR-ish envelope; optional delayed vibrato.
static void pulse(double t0, double dur, int midi, double duty, double amp, double decay, double vibrato)
{
    if (midi <= 0) return;
    double hz = midiHz(midi), phase = 0;
    int n0 = (int)(t0*SR), n = (int)((dur+0.03)*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR;
        double vib = (t > 0.15) ? vibrato*sin(2*M_PI*5.5*t) : 0;
        phase += hz*(1+vib)/SR;
        phase -= floor(phase);
        double env = std::min(1.0, t/0.008) * exp(-t*decay);
        if (t > dur) env *= std::max(0.0, 1 - (t-dur)/0.03);   // Release.
        mix[n0+i] += amp*env*(phase < duty ? 1.0 : -1.0);
    }
}

// NES-like triangle: 16 steps per period.
static void triangle(double t0, double dur, int midi, double amp)
{
    double hz = midiHz(midi), phase = 0;
    int n0 = (int)(t0*SR), n = (int)(dur*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        phase += hz/SR; phase -= floor(phase);
        double tri = (phase < 0.5) ? 4*phase-1 : 3-4*phase;
        tri = round(tri*7.5)/7.5;                               // 4-bit steps.
        double env = std::min(1.0, i/(0.004*SR)) * std::min(1.0, (n-i)/(0.01*SR));
        mix[n0+i] += amp*env*tri;
    }
}

// Bombo: sine with a falling pitch.
static void kick(double t0, double amp)
{
    int n0 = (int)(t0*SR), n = (int)(0.14*SR); double phase = 0;
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR;
        phase += (45 + 70*exp(-t*30))/SR;
        mix[n0+i] += amp*exp(-t*22)*sin(2*M_PI*phase);
    }
}

// Shaker: NES 15-bit LFSR noise, short.
static void shaker(double t0, double amp)
{
    static uint16_t lfsr = 1;
    int n0 = (int)(t0*SR), n = (int)(0.045*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        if (i % 4 == 0) { uint16_t bit = (lfsr ^ (lfsr >> 1)) & 1; lfsr = (lfsr >> 1) | (bit << 14); }
        mix[n0+i] += amp*exp(-i/(0.012*SR))*((lfsr & 1) ? 1.0 : -1.0);
    }
}

int main(int argc, char** argv)
{
    assert(argc == 2);
    assert(MELODY.size() == CHORDS.size());
    const int bars = (int)MELODY.size();
    const double barLen = STEPS_PER_BAR*SIXTEENTH;
    mix.assign((size_t)((bars*barLen + TAIL)*SR), 0.0);

    for (int b=0; b<bars; b++)
    {
        double t = b*barLen;
        Chord ch = CHORDS[b];
        bool last = (b == bars-1);

        // Lead.
        int step = 0;
        for (const Note& nt : MELODY[b])
        {
            double len = nt.len*SIXTEENTH;
            if (last) len += TAIL*0.8;                          // The final note rings.
            pulse(t + step*SIXTEENTH, len*0.92, nt.midi, 0.25, 0.30, last ? 0.9 : 0.6, 0.012);
            step += nt.len;
        }
        assert(step == STEPS_PER_BAR);

        // Charango: root, fifth, third, fifth arpeggio two octaves above the bass.
        int third = ch.minor ? 3 : 4;
        int arp[4] = {0, 7, third+12, 7};
        for (int s=0; s<STEPS_PER_BAR; s++)
        {
            double accent = (s == 0 || s == 3 || s == 4) ? 1.0 : 0.65;
            pulse(t + s*SIXTEENTH, SIXTEENTH*0.9, ch.root + 24 + arp[s%4], 0.125, 0.10*accent, 9.0, 0);
        }

        // Bass: root on beat one, fifth on beat two; the last bar holds the root.
        if (last)
            triangle(t, barLen + TAIL*0.7, ch.root, 0.28);
        else
        {
            triangle(t, 4*SIXTEENTH*0.95, ch.root, 0.28);
            triangle(t + 4*SIXTEENTH, 4*SIXTEENTH*0.95, ch.root + 7, 0.28);
        }

        // Drums: huayno bombo on 1 and the "a" of 1 (step 3), shaker on the off-eighths.
        kick(t, 0.45);
        if (!last) { kick(t + 3*SIXTEENTH, 0.32); kick(t + 4*SIXTEENTH, 0.36); }
        if (b >= 1 && !last)
            for (int s : {2, 6}) shaker(t + s*SIXTEENTH, 0.10);
    }

    // One-pole low-pass, then normalize to the target RMS and soft-limit peaks.
    double a = 1 - exp(-2*M_PI*LOWPASS_HZ/SR), y = 0;
    for (double& v : mix) { y += a*(v - y); v = y; }

    double e = 0; for (double v : mix) e += v*v;
    double gain = pow(10.0, TARGET_RMS_DB/20.0) / sqrt(e/mix.size());
    std::vector<int16_t> pcm(mix.size());
    for (size_t i=0; i<mix.size(); i++)
        pcm[i] = (int16_t)lround(32767.0*0.98*tanh(mix[i]*gain));

    FILE* f = fopen(argv[1], "wb");
    assert(f);
    uint32_t dataBytes = (uint32_t)(pcm.size()*2), riff = 36 + dataBytes, sr = SR, br = SR*2, fmtLen = 16;
    uint16_t fmt = 1, chans = 1, align = 2, bits = 16;
    fwrite("RIFF",1,4,f); fwrite(&riff,4,1,f); fwrite("WAVE",1,4,f);
    fwrite("fmt ",1,4,f); fwrite(&fmtLen,4,1,f); fwrite(&fmt,2,1,f); fwrite(&chans,2,1,f);
    fwrite(&sr,4,1,f); fwrite(&br,4,1,f); fwrite(&align,2,1,f); fwrite(&bits,2,1,f);
    fwrite("data",1,4,f); fwrite(&dataBytes,4,1,f); fwrite(pcm.data(),2,pcm.size(),f);
    fclose(f);
    printf("%s: %.1f s, %d bars\n", argv[1], mix.size()/(double)SR, bars);
    return 0;
}
