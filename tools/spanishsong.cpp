/* spanishsong.cpp -- synthesizes the Spanish faction song, an 8-bit chiptune, into a WAV file.
 *
 * The Marcha Real (Spain's anthem, 18th century, public domain) arranged as an NES-like march.
 * The melody was transcribed from the previous sounds/spanish.wav (a recording, B-flat major):
 * per-frame harmonic salience, quantized to eighths at ~140 bpm.  Form as in that recording:
 * A A' B B', 8 bars each, 4/4, the last B ends on a held B-flat.  Voices:
 *   - trumpet (lead): 25% pulse, light vibrato on long notes;
 *   - horns (second time through A and B): 50% pulse, a chord tone under the melody;
 *   - accompaniment: 12.5% pulse chord stabs on beats 2 and 4;
 *   - bass: 4-bit stepped triangle, root and fifth (oom-pah);
 *   - drums: pitch-dropping kick on 1 and 3, LFSR noise snare on 2 and 4, rolls on bridges.
 * About 57 s.  Deterministic: same binary, same file.  Mono 16-bit 44.1 kHz like the other
 * faction songs, normalized to about -16 LUFS as they are.
 *
 * Usage: g++ -O2 -std=c++17 tools/spanishsong.cpp -o tmp/spanishsong && ./tmp/spanishsong sounds/spanish.wav
 */
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <vector>

static const int    SR = 44100;
static const double BPM = 140.0;
static const double SIXTEENTH = 60.0/BPM/4.0;
static const int    STEPS_PER_BAR = 16;         // 4/4: sixteen sixteenths a bar.
static const double TAIL = 1.8;                 // Ring after the last bar.
static const double TARGET_RMS_DB = -14.5;     // Lands at about -16 LUFS (ffmpeg ebur128).
static const double LOWPASS_HZ = 6000.0;       // Smooths the raw pulses, as the other songs sound.

struct Note { int midi; int len; };             // midi 0 = rest; len in sixteenths.
typedef std::vector<std::vector<Note>> Section;

// Theme A (bar 8 is the bridge fanfare back to the theme).
static const Section A = {
    {{70,8},{65,8}},
    {{74,8},{70,4},{77,4}},
    {{75,4},{74,4},{72,4},{70,4}},
    {{70,4},{69,4},{67,4},{65,4}},
    {{70,8},{72,8}},
    {{74,12},{77,3},{75,1}},
    {{74,4},{72,4},{70,8}},
    {{60,2},{65,2},{60,2},{65,2},{60,2},{65,2},{69,2},{72,2}},
};

// Theme B: starts with a B-flat pickup eighth, ends on a held B-flat.
static const Section B = {
    {{70,2},{77,6},{74,6},{77,2}},
    {{75,8},{72,6},{75,2}},
    {{74,8},{70,6},{74,2}},
    {{72,4},{65,4},{67,4},{69,4}},
    {{70,8},{72,8}},
    {{74,6},{75,2},{70,4},{75,2},{70,2}},
    {{74,8},{72,8}},
    {{70,16}},
};

// Major chord of each bar, root in the bass octave.
static const int BB = 46, EB = 51, F = 41;
static const std::vector<int> CHORDS_A = {BB, BB, EB, F, BB, BB, F, F};
static const std::vector<int> CHORDS_B = {BB, F, BB, F, BB, EB, F, BB};

static double midiHz(int m) { return 440.0*pow(2.0, (m-69)/12.0); }

static std::vector<double> mix;

// Pulse wave with the given duty cycle; envelope with attack, exponential decay and release;
// vibrato (depth as a frequency ratio) after 0.2 s.
static void pulse(double t0, double dur, int midi, double duty, double amp, double decay, double vibrato)
{
    if (midi <= 0) return;
    double hz = midiHz(midi), phase = 0;
    int n0 = (int)(t0*SR), n = (int)((dur+0.03)*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR;
        double vib = (t > 0.2) ? vibrato*sin(2*M_PI*5.5*t) : 0;
        phase += hz*(1+vib)/SR;
        phase -= floor(phase);
        double env = std::min(1.0, t/0.006) * exp(-t*decay);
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

// Kick: sine with a falling pitch.
static void kick(double t0, double amp)
{
    int n0 = (int)(t0*SR), n = (int)(0.14*SR); double phase = 0;
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR;
        phase += (50 + 80*exp(-t*30))/SR;
        mix[n0+i] += amp*exp(-t*22)*sin(2*M_PI*phase);
    }
}

// Snare: NES 15-bit LFSR noise; `len` seconds of decay.
static void snare(double t0, double amp, double len)
{
    static uint16_t lfsr = 1;
    int n0 = (int)(t0*SR), n = (int)(len*4*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        if (i % 2 == 0) { uint16_t bit = (lfsr ^ (lfsr >> 1)) & 1; lfsr = (lfsr >> 1) | (bit << 14); }
        mix[n0+i] += amp*exp(-i/(len*SR))*((lfsr & 1) ? 1.0 : -1.0);
    }
}

// Highest tone of the major chord on `root` that sits at least a minor third under `midi`.
static int chordToneUnder(int root, int midi)
{
    for (int m = midi-3; m > midi-15; m--)
    {
        int pc = ((m - root) % 12 + 12) % 12;
        if (pc == 0 || pc == 4 || pc == 7) return m;
    }
    return 0;
}

// One section: melody, optional harmony, accompaniment, bass and drums.  Returns its end time.
static double playSection(double t, const Section& sec, const std::vector<int>& chords, bool horns, bool finale)
{
    assert(sec.size() == chords.size());
    const double barLen = STEPS_PER_BAR*SIXTEENTH;
    for (size_t b=0; b<sec.size(); b++, t += barLen)
    {
        int root = chords[b];
        bool last = finale && b == sec.size()-1;
        bool bridge = (&sec == &A) && b == sec.size()-1;

        // Lead (and horns under it).
        int step = 0;
        for (const Note& nt : sec[b])
        {
            double len = nt.len*SIXTEENTH;
            if (last) len += TAIL*0.8;                          // The final note rings.
            double vib = (nt.len >= 8) ? 0.008 : 0.0;
            pulse(t + step*SIXTEENTH, len*0.9, nt.midi, 0.25, 0.28, last ? 0.5 : 0.8, vib);
            if (horns && !bridge)
                pulse(t + step*SIXTEENTH, len*0.9, chordToneUnder(root, nt.midi), 0.5, 0.11, last ? 0.5 : 0.8, 0);
            step += nt.len;
        }
        assert(step == STEPS_PER_BAR);

        // Accompaniment stabs (third and fifth, octave 4) on beats 2 and 4.
        if (!last)
            for (int beat : {1, 3})
                for (int iv : {4, 7})
                    pulse(t + beat*4*SIXTEENTH, 2*SIXTEENTH, root + 12 + iv, 0.125, 0.07, 6.0, 0);

        // Bass: root on 1 and 3, fifth on 2 and 4 (staccato); the last bar holds the root.
        if (last)
            triangle(t, barLen + TAIL*0.7, root, 0.30);
        else
            for (int beat=0; beat<4; beat++)
                triangle(t + beat*4*SIXTEENTH, 3*SIXTEENTH, root + ((beat % 2) ? 7 : 0), 0.30);

        // Drums: kick on 1 and 3, snare on 2 and 4; a sixteenth roll on the bridge bars.
        kick(t, 0.40);
        if (last) { snare(t, 0.12, 0.25); continue; }
        kick(t + 8*SIXTEENTH, 0.34);
        if (bridge || (&sec == &B && b == sec.size()-1))
            for (int s=0; s<STEPS_PER_BAR; s++) snare(t + s*SIXTEENTH, 0.05 + 0.05*s/STEPS_PER_BAR, 0.02);
        else
            for (int beat : {1, 3}) snare(t + beat*4*SIXTEENTH, 0.09, 0.03);
    }
    return t;
}

int main(int argc, char** argv)
{
    assert(argc == 2);
    const double barLen = STEPS_PER_BAR*SIXTEENTH;
    const int bars = 2*(int)A.size() + 2*(int)B.size();
    mix.assign((size_t)((bars*barLen + TAIL)*SR), 0.0);

    double t = 0;
    t = playSection(t, A, CHORDS_A, false, false);
    t = playSection(t, A, CHORDS_A, true,  false);
    t = playSection(t, B, CHORDS_B, false, false);
    t = playSection(t, B, CHORDS_B, true,  true);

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
