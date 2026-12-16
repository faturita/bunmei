/* vikingsong.cpp -- synthesizes the Viking faction song, an 8-bit chiptune, into a WAV file.
 *
 * "Longship": an ORIGINAL melody, not a transcription.  It keeps the character measured in the
 * previous sounds/vikings.wav (a recording of unknown origin, still in git): ~103 bpm, a war drum
 * on every beat, centred on C with a dark flat second (D-flat), and a low call answered from above.
 * Form, 4/4: horn call (2 bars), A (the rowers' chant, 8), B (the raid, 8), A again with
 * everybody (8), the last bar held.  Voices:
 *   - chant (lead): 25% pulse with a quieter echo, vibrato on long notes;
 *   - crew (last A): 50% pulse under the lead, only roots and fifths, as old parallel singing;
 *   - answer: 12.5% pulse, high, while the chant holds its long notes;
 *   - war horn: 50% pulse that slides up into its note;
 *   - bass: 4-bit stepped triangle, a galloping root; open fifths behind (no thirds);
 *   - drums: a kick on every beat, LFSR noise oar strokes, an anvil during the raid.
 * About 62 s.  Deterministic: same binary, same file.  Mono 16-bit 44.1 kHz like the other
 * faction songs, normalized to about -16 LUFS as they are.
 *
 * Usage: g++ -O2 -std=c++17 tools/vikingsong.cpp -o tmp/vikingsong && ./tmp/vikingsong sounds/vikings.wav
 */
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <vector>

static const int    SR = 44100;
static const double BPM = 103.4;
static const double SIXTEENTH = 60.0/BPM/4.0;
static const int    STEPS_PER_BAR = 16;         // 4/4: sixteen sixteenths a bar.
static const double TAIL = 2.5;                 // Ring after the last bar.
static const double TARGET_RMS_DB = -15.0;      // Lands at about -16 LUFS (ffmpeg ebur128).
static const double LOWPASS_HZ = 6000.0;        // Smooths the raw pulses, as the other songs sound.

struct Note { int midi; int len; };             // midi 0 = rest; len in sixteenths.
typedef std::vector<std::vector<Note>> Section;

// Theme A, the rowers' chant: each phrase pulls up a fifth and falls back, as an oar stroke.
static const Section A = {
    {{60,4},{67,6},{65,2},{67,4}},
    {{63,4},{65,2},{63,2},{60,8}},
    {{60,4},{68,6},{67,2},{65,4}},
    {{67,4},{65,4},{62,8}},
    {{60,4},{67,6},{70,2},{67,4}},
    {{72,6},{70,2},{67,4},{65,4}},
    {{68,4},{65,4},{61,4},{65,4}},
    {{60,16}},
};

// The answer from above, only where the chant holds a long note.
static const Section ANSWER = {
    {{0,16}},
    {{0,8},{79,2},{77,2},{75,2},{72,2}},
    {{0,16}},
    {{0,8},{77,2},{74,2},{70,4}},
    {{0,16}},
    {{0,16}},
    {{0,16}},
    {{0,4},{72,2},{75,2},{73,4},{72,4}},
};

// Theme B, the raid: galloping repeated notes that climb to the D-flat chord.
static const Section B = {
    {{72,2},{72,1},{72,1},{75,4},{74,2},{72,2},{68,4}},
    {{74,2},{74,1},{74,1},{77,4},{74,4},{70,4}},
    {{75,6},{74,2},{72,8}},
    {{67,4},{70,4},{72,8}},
    {{72,2},{72,1},{72,1},{75,4},{77,2},{75,2},{72,4}},
    {{77,2},{77,1},{77,1},{79,4},{77,4},{74,4}},
    {{80,6},{77,2},{73,4},{77,4}},
    {{79,8},{74,8}},
};

// Root of the open fifth of each bar.
static const int C = 48, DB = 49, EB = 51, G = 43, AB = 44, BB = 46;
static const std::vector<int> CHORDS_A = {C, C, AB, BB, C, EB, DB, C};
static const std::vector<int> CHORDS_B = {AB, BB, C, C, AB, BB, DB, G};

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
        mix[n0+i] += amp*env*((phase < duty ? 1.0 : -1.0) - (2*duty - 1));   // Centred: a narrow pulse has an offset that would thump.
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

// War horn: a 50% pulse that slides up into its note and swells.
static void horn(double t0, double dur, int midi, double amp)
{
    double phase = 0;
    int n0 = (int)(t0*SR), n = (int)(dur*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR;
        phase += midiHz(midi)*pow(2.0, -3.0*exp(-t*14)/12.0)/SR; phase -= floor(phase);
        double env = std::min(1.0, t/0.15) * std::min(1.0, (dur-t)/0.25);
        mix[n0+i] += amp*env*(phase < 0.5 ? 1.0 : -1.0);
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

// Noise: NES 15-bit LFSR, `len` seconds of decay after `attack` seconds of rise (a drum skin or an oar).
static void noise(double t0, double amp, double len, double attack)
{
    static uint16_t lfsr = 1;
    int n0 = (int)(t0*SR), n = (int)(len*4*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        if (i % 2 == 0) { uint16_t bit = (lfsr ^ (lfsr >> 1)) & 1; lfsr = (lfsr >> 1) | (bit << 14); }
        mix[n0+i] += amp*std::min(1.0, i/(attack*SR))*exp(-i/(len*SR))*((lfsr & 1) ? 1.0 : -1.0);
    }
}

// Anvil: two pulses out of tune with each other, very short.
static void anvil(double t0, double amp)
{
    pulse(t0, 0.15, 92, 0.5, amp, 22, 0);
    pulse(t0, 0.15, 98, 0.5, amp*0.7, 30, 0);
}

// Highest root or fifth of the bar at least a minor third under `midi`.
static int openToneUnder(int root, int midi)
{
    for (int m = midi-3; m > midi-15; m--)
    {
        int pc = ((m - root) % 12 + 12) % 12;
        if (pc == 0 || pc == 7) return m;
    }
    return 0;
}

// The war drum: every beat, the first one the strongest, with a pickup into the next bar.
static void warDrum(double t)
{
    for (int beat=0; beat<4; beat++)
    {
        kick(t + beat*4*SIXTEENTH, beat == 0 ? 0.48 : 0.36);
        noise(t + beat*4*SIXTEENTH, beat == 0 ? 0.08 : 0.05, 0.02, 0.001);
    }
    kick(t + 14*SIXTEENTH, 0.22);
}

// One section: lead with its echo, optional crew and answer, bass, fifths and drums.  Returns its end time.
static double playSection(double t, const Section& sec, const std::vector<int>& chords, bool crew, bool raid, bool finale)
{
    assert(sec.size() == chords.size());
    const double barLen = STEPS_PER_BAR*SIXTEENTH;
    for (size_t b=0; b<sec.size(); b++, t += barLen)
    {
        int root = chords[b];
        bool last = finale && b == sec.size()-1;

        // Lead, its echo three sixteenths later, and the crew under it.
        int step = 0;
        for (const Note& nt : sec[b])
        {
            double at = t + step*SIXTEENTH, len = nt.len*SIXTEENTH;
            if (last) len += TAIL*0.7;                          // The final note rings.
            double vib = (nt.len >= 6) ? 0.007 : 0.0, decay = last ? 0.5 : 0.9;
            pulse(at, len*0.92, nt.midi, 0.25, 0.27, decay, vib);
            pulse(at + 3*SIXTEENTH, len*0.92, nt.midi, 0.25, 0.06, decay, 0);
            if (crew)
                pulse(at, len*0.92, openToneUnder(root, nt.midi), 0.5, 0.11, decay, 0);
            step += nt.len;
        }
        assert(step == STEPS_PER_BAR);

        // The answer belongs to the chant; the raid leaves no room for it.
        if (!raid && !last)
        {
            step = 0;
            for (const Note& nt : ANSWER[b])
            {
                pulse(t + step*SIXTEENTH, nt.len*SIXTEENTH*0.85, nt.midi, 0.125, 0.11, 3.0, 0);
                step += nt.len;
            }
            assert(step == STEPS_PER_BAR);
        }

        if (last)
        {
            triangle(t, barLen + TAIL*0.6, root, 0.30);
            horn(t, barLen + TAIL*0.6, root + 7, 0.08);
            kick(t, 0.5);
            noise(t, 0.12, 0.3, 0.001);
            continue;
        }

        // Bass gallop on every beat: an eighth and two sixteenths, the last one an octave up.
        for (int beat=0; beat<4; beat++)
        {
            double at = t + beat*4*SIXTEENTH;
            triangle(at, 1.7*SIXTEENTH, root, 0.30);
            triangle(at + 2*SIXTEENTH, 0.8*SIXTEENTH, root, 0.26);
            triangle(at + 3*SIXTEENTH, 0.8*SIXTEENTH, root + 12, 0.22);
        }

        // Open fifths: held under the chant, chopped in eighths during the raid.
        for (int iv : {12, 19})
            if (raid)
                for (int e=0; e<8; e++)
                    pulse(t + e*2*SIXTEENTH, 1.4*SIXTEENTH, root + iv, 0.125, 0.06, 7.0, 0);
            else
                pulse(t, barLen*0.95, root + iv, 0.125, 0.05, 0.4, 0);

        // Drums: the war drum, oar strokes while rowing, the anvil while raiding.
        warDrum(t);
        for (int beat : {1, 3})
            if (raid) { anvil(t + beat*4*SIXTEENTH, 0.06); noise(t + beat*4*SIXTEENTH, 0.08, 0.03, 0.001); }
            else      noise(t + (beat*4 - 1)*SIXTEENTH, 0.06, 0.08, 0.12);

        // The raid's last bar rolls back into the chant.
        if (raid && b == sec.size()-1)
            for (int s=8; s<STEPS_PER_BAR; s++) noise(t + s*SIXTEENTH, 0.03 + 0.008*(s-8), 0.02, 0.001);
    }
    return t;
}

// Two bars: the horn calls C and G over the drone, and the drum starts.
static double playIntro(double t)
{
    const double barLen = STEPS_PER_BAR*SIXTEENTH;
    triangle(t, 2*barLen*0.98, C, 0.26);
    horn(t, 8*SIXTEENTH, 48, 0.20);
    horn(t + 8*SIXTEENTH, 24*SIXTEENTH, 55, 0.20);
    horn(t + barLen + 8*SIXTEENTH, 8*SIXTEENTH, 60, 0.12);
    warDrum(t);
    warDrum(t + barLen);
    return t + 2*barLen;
}

int main(int argc, char** argv)
{
    assert(argc == 2);
    const double barLen = STEPS_PER_BAR*SIXTEENTH;
    const int bars = 2 + 2*(int)A.size() + (int)B.size();
    mix.assign((size_t)((bars*barLen + TAIL)*SR), 0.0);

    double t = playIntro(0);
    t = playSection(t, A, CHORDS_A, false, false, false);
    t = playSection(t, B, CHORDS_B, false, true,  false);
    t = playSection(t, A, CHORDS_A, true,  false, true);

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
