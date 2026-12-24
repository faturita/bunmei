/* japanesesong.cpp -- synthesizes the Japanese faction song, an 8-bit chiptune, into a WAV file.
 *
 * "Yamazakura" (mountain cherry): an ORIGINAL melody in the miyako-bushi scale on E
 * (E F A B C), 4/4 at 100 bpm, written for bunmei.  It does not quote any existing song.
 * Four NES-like voices:
 *   - shakuhachi (lead): 50% pulse, each note bending up into pitch, breath noise, slow vibrato;
 *   - koto: 12.5% pulse, plucked, a syncopated pattern over the scale tones of the bar;
 *   - bass: 4-bit stepped triangle drone, root and fifth;
 *   - taiko + kane: deep pitch-dropping drum, and a small bell (short high square) on the backbeat.
 * Form: 2 bars intro (koto, drone, taiko), theme A (4 bars), theme B higher with a busier taiko
 * (4 bars), a closing A (2 bars) ending on the held tonic.  About 30 s.  Deterministic.
 * Mono 16-bit 44.1 kHz like the other faction songs, normalized to about -16 LUFS as they are.
 *
 * Usage: g++ -O2 -std=c++17 tools/japanesesong.cpp -o tmp/japanesesong && ./tmp/japanesesong sounds/japanese.wav
 */
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <vector>

static const int    SR = 44100;
static const double BPM = 100.0;
static const double SIXTEENTH = 60.0/BPM/4.0;
static const int    STEPS_PER_BAR = 16;         // 4/4: sixteen sixteenths a bar.
static const double TAIL = 2.0;                 // Ring after the last bar.
static const double TARGET_RMS_DB = -14.5;     // Lands at about -16 LUFS (ffmpeg ebur128).
static const double LOWPASS_HZ = 6000.0;       // Smooths the raw pulses, as the other songs sound.

struct Note { int midi; int len; };             // midi 0 = rest; len in sixteenths.

// Miyako-bushi on E: E4=64 F4=65 A4=69 B4=71 C5=72 E5=76 F5=77 A5=81.
static const std::vector<std::vector<Note>> MELODY = {
    // Intro: no lead.
    {{0,16}}, {{0,16}},
    // Theme A.
    {{76,4},{72,2},{71,2},{69,4},{71,4}},
    {{72,2},{71,2},{69,4},{65,4},{64,4}},
    {{69,4},{71,2},{72,2},{76,6},{77,2}},
    {{76,4},{72,2},{76,2},{71,8}},
    // Theme B: up to the high A.
    {{81,4},{77,2},{76,2},{77,4},{76,4}},
    {{72,2},{76,2},{77,4},{76,4},{72,4}},
    {{71,4},{72,2},{71,2},{69,4},{65,4}},
    {{64,4},{65,4},{69,8}},
    // Closing A, down to the tonic.
    {{76,4},{72,2},{71,2},{69,4},{71,2},{72,2}},
    {{71,2},{69,2},{65,4},{64,8}},
};

// Root of each bar (bass octave) and the scale tones the koto plucks above it.
struct Chord { int root; int tones[4]; };
static const Chord E_ = {40, {0, 7, 8, 12}};    // E B C E
static const Chord A_ = {45, {0, 3, 7, 8}};     // A C E F
static const Chord F_ = {41, {0, 4, 7, 11}};    // F A C E
static const std::vector<Chord> CHORDS = {
    E_, E_,
    E_, E_, A_, E_,
    F_, A_, E_, A_,
    E_, E_,
};

static double midiHz(int m) { return 440.0*pow(2.0, (m-69)/12.0); }

static std::vector<double> mix;
static uint16_t lfsr = 1;
static double noiseBit()
{
    uint16_t bit = (lfsr ^ (lfsr >> 1)) & 1; lfsr = (lfsr >> 1) | (bit << 14);
    return (lfsr & 1) ? 1.0 : -1.0;
}

// Pulse wave with the given duty cycle and envelope. `bend` starts the note that many semitones
// flat and slides up in 70 ms (the shakuhachi's attack); `breath` mixes in LFSR noise.
static void pulse(double t0, double dur, int midi, double duty, double amp, double decay,
                  double vibrato, double bend, double breath)
{
    if (midi <= 0) return;
    double hz = midiHz(midi), phase = 0, nz = 0;
    int n0 = (int)(t0*SR), n = (int)((dur+0.04)*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR;
        double vib = (t > 0.25) ? vibrato*sin(2*M_PI*4.8*t) : 0;
        double slide = (t < 0.07) ? -bend*(1 - t/0.07) : 0;
        phase += hz*pow(2.0, slide/12.0)*(1+vib)/SR;
        phase -= floor(phase);
        double env = std::min(1.0, t/0.012) * exp(-t*decay);
        if (t > dur) env *= std::max(0.0, 1 - (t-dur)/0.04);   // Release.
        if (i % 3 == 0) nz = noiseBit();
        double breathEnv = breath * (0.15 + 0.85*exp(-t*20));     // Breathier at the attack.
        mix[n0+i] += amp*env*((phase < duty ? 1.0 : -1.0) + breathEnv*nz);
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

// Taiko: a deep sine with a falling pitch and a longer body than a kick, plus a skin slap.
static void taiko(double t0, double amp)
{
    int n0 = (int)(t0*SR), n = (int)(0.45*SR); double phase = 0;
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR;
        phase += (55 + 90*exp(-t*18))/SR;
        double slap = (i < 0.012*SR) ? 0.35*noiseBit()*exp(-t*200) : 0;
        mix[n0+i] += amp*(exp(-t*7)*sin(2*M_PI*phase) + slap);
    }
}

// Kane: a small bell, two detuned high squares with a fast decay.
static void kane(double t0, double amp)
{
    int n0 = (int)(t0*SR), n = (int)(0.18*SR); double p1 = 0, p2 = 0;
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR;
        p1 += 2093.0/SR; p1 -= floor(p1);          // C7
        p2 += 2960.0/SR; p2 -= floor(p2);          // ~F#7: the clang
        mix[n0+i] += amp*exp(-t*28)*(0.6*(p1 < 0.5 ? 1 : -1) + 0.4*(p2 < 0.5 ? 1 : -1));
    }
}

int main(int argc, char** argv)
{
    assert(argc == 2);
    assert(MELODY.size() == CHORDS.size());
    const int bars = (int)MELODY.size();
    const double barLen = STEPS_PER_BAR*SIXTEENTH;
    mix.assign((size_t)((bars*barLen + TAIL)*SR), 0.0);

    // Koto plucks: a syncopated pattern (step -> index into the bar's tones, +4 = an octave up).
    const int KOTO_STEPS[] = {0, 2, 3, 6, 8, 10, 11, 14};
    const int KOTO_TONES[] = {0, 1, 2, 3, 0, 2, 1, 4};

    for (int b=0; b<bars; b++)
    {
        double t = b*barLen;
        const Chord& ch = CHORDS[b];
        bool last = (b == bars-1);
        bool themeB = (b >= 6 && b <= 9);

        // Shakuhachi.
        int step = 0;
        for (const Note& nt : MELODY[b])
        {
            double len = nt.len*SIXTEENTH;
            bool finalNote = last && step + nt.len == STEPS_PER_BAR;
            if (finalNote) len += TAIL*0.8;                     // The final note rings.
            pulse(t + step*SIXTEENTH, len*0.94, nt.midi, 0.5, 0.26, finalNote ? 0.5 : 0.35,
                  0.010, nt.len >= 4 ? 1.0 : 0.5, 0.05);
            step += nt.len;
        }
        assert(step == STEPS_PER_BAR);

        // Koto, two octaves above the bass; the last bar plucks only its first half, then rings.
        for (int k=0; k<8; k++)
        {
            int s = KOTO_STEPS[k];
            if (last && s >= 8) break;
            int ti = KOTO_TONES[k];
            int midi = ch.root + 24 + (ti < 4 ? ch.tones[ti] : ch.tones[0] + 12);
            double accent = (s == 0 || s == 8) ? 1.0 : 0.7;
            pulse(t + s*SIXTEENTH, SIXTEENTH*1.8, midi, 0.125, 0.11*accent, 7.0, 0, 0, 0);
        }

        // Bass drone: root, fifth on beat three; the last bar holds the root.
        if (last)
            triangle(t, barLen + TAIL*0.7, ch.root, 0.26);
        else
        {
            triangle(t, 8*SIXTEENTH*0.95, ch.root, 0.26);
            triangle(t + 8*SIXTEENTH, 8*SIXTEENTH*0.95, ch.root + 7, 0.26);
        }

        // Taiko on one and three; theme B adds the "don-doko" on the last beat.
        taiko(t, 0.50);
        if (!last)
        {
            taiko(t + 8*SIXTEENTH, 0.40);
            if (themeB) { taiko(t + 12*SIXTEENTH, 0.30); taiko(t + 14*SIXTEENTH, 0.34); }
        }
        // Kane on the backbeat, from theme A on.
        if (b >= 2 && !last)
            for (int s : {4, 12}) kane(t + s*SIXTEENTH, 0.05);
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
