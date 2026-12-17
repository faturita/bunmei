/* discoverysound.cpp -- synthesizes the sound of a discovery, in 8-bit, into a WAV file.
 *
 * Transcribed from the previous sounds/discovery.wav (a recording, still in git), measuring its
 * notes over time.  It has no beat: it is one chord that swells for 1.9 s and dies away at 4.3 s.
 *   - from the start: C#4, G#4, D#5 and a high E6, over a dark bed (F#2, B2, G3);
 *   - 1.13 s: B5 and B6 burst in, then F#5 at 1.27 s: the discovery itself;
 *   - 2.26 s: A5, and F4 under it, while the rest fades;
 *   - sparkles: short high notes at 0.42, 3.35 and 3.82 s.
 * Voices: two pulses slightly out of tune for each note (the shimmer of the recording), a 4-bit
 * stepped triangle for the bed, a breath of LFSR noise.  Volumes move in 16 steps, as in the
 * old chips.  Deterministic: same binary, same file.  Mono 16-bit 44.1 kHz, and the length and
 * loudness of the recording (4.48 s, about -37 LUFS).
 *
 * Usage: g++ -O2 -std=c++17 tools/discoverysound.cpp -o tmp/discoverysound && ./tmp/discoverysound sounds/discovery.wav
 */
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <algorithm>
#include <vector>

static const int    SR = 44100;
static const double LENGTH = 4.48;
static const double TARGET_RMS_DB = -38.8;      // The recording's.
static const double LOWPASS_HZ = 3800.0;

// A note rises from `start` to its full level at `peak` and is silent again at `end`.  `burst` is the
// part of that level it has at once when it starts: 0 creeps in.
struct Voice { int midi; double start, peak, end, level, duty, burst; };

static const Voice CHORD[] = {
    {61, 0.05, 1.40, 4.30, 0.22, 0.50, 0},      // C#4
    {68, 0.05, 1.10, 3.00, 0.19, 0.50, 0},      // G#4
    {75, 0.05, 1.00, 2.80, 0.17, 0.50, 0},      // D#5
    {88, 0.05, 1.00, 3.80, 0.22, 0.50, 0},      // E6
    {83, 1.13, 1.85, 4.30, 0.25, 0.25, 0.55},   // B5
    {95, 1.13, 1.75, 4.35, 0.19, 0.50, 0.70},   // B6
    {78, 1.27, 1.80, 4.20, 0.20, 0.50, 0.50},   // F#5
    {81, 2.26, 2.35, 4.20, 0.08, 0.125, 0.5},   // A5
    {65, 2.10, 2.75, 4.35, 0.15, 0.50, 0},      // F4
    // The sparkles.
    {85, 0.42, 0.45, 0.62, 0.05, 0.125, 0},     // C#6
    {86, 3.35, 3.39, 3.65, 0.07, 0.125, 0},     // D6
    {89, 3.39, 3.43, 3.70, 0.07, 0.125, 0},     // F6
    {75, 3.82, 3.87, 4.25, 0.14, 0.50, 0},      // D#5
    {87, 3.86, 3.91, 4.20, 0.05, 0.125, 0},     // D#6
};
static const Voice BED[] = {
    {42, 0.05, 1.60, 3.30, 0.17, 0, 0},         // F#2
    {47, 0.60, 1.80, 3.60, 0.26, 0, 0},         // B2
    {55, 0.30, 1.80, 4.25, 0.34, 0, 0},         // G3
};

static std::vector<double> mix;

static double midiHz(double m) { return 440.0*pow(2.0, (m-69)/12.0); }

// 0..1 in 16 steps.
static double envelope(const Voice& v, double t)
{
    if (t < v.start || t >= v.end) return 0;
    double e = t < v.peak ? v.burst + (1 - v.burst)*(t - v.start)/(v.peak - v.start) : pow((v.end - t)/(v.end - v.peak), 1.3);
    return ceil(e*15)/15;
}

int main(int argc, char** argv)
{
    assert(argc == 2);
    mix.assign((size_t)(LENGTH*SR), 0.0);

    for (const Voice& v : CHORD)
        for (double cents : {-7.0, 7.0})
        {
            double phase = 0;
            for (size_t i=0; i<mix.size(); i++)
            {
                phase += midiHz(v.midi + cents/100)/SR; phase -= floor(phase);
                mix[i] += 0.5*v.level*envelope(v, i/(double)SR)*((phase < v.duty ? 1.0 : -1.0) - (2*v.duty - 1));
            }
        }

    for (const Voice& v : BED)
    {
        double phase = 0;
        for (size_t i=0; i<mix.size(); i++)
        {
            phase += midiHz(v.midi)/SR; phase -= floor(phase);
            double tri = (phase < 0.5) ? 4*phase-1 : 3-4*phase;
            mix[i] += v.level*envelope(v, i/(double)SR)*round(tri*7.5)/7.5;
        }
    }

    // The breath: noise that swells with the chord, dark.
    const Voice breath = {0, 0.05, 1.80, 4.30, 0.35, 0, 0};
    uint16_t lfsr = 1;
    double dark = 0;
    for (size_t i=0; i<mix.size(); i++)
    {
        if (i % 8 == 0) { uint16_t bit = (lfsr ^ (lfsr >> 1)) & 1; lfsr = (lfsr >> 1) | (bit << 14); }
        dark += 0.04*(((lfsr & 1) ? 1.0 : -1.0) - dark);
        mix[i] += breath.level*envelope(breath, i/(double)SR)*dark;
    }

    // Two low-pass poles, then the loudness of the recording.
    double a = 1 - exp(-2*M_PI*LOWPASS_HZ/SR), y = 0, z = 0, e = 0;
    for (double& v : mix) { y += a*(v - y); z += a*(y - z); v = z; e += v*v; }
    double gain = pow(10.0, TARGET_RMS_DB/20.0) / sqrt(e/mix.size());
    std::vector<int16_t> pcm(mix.size());
    for (size_t i=0; i<mix.size(); i++)
    {
        assert(fabs(mix[i]*gain) < 1.0);
        pcm[i] = (int16_t)lrint(mix[i]*gain*32767);
    }

    FILE* f = fopen(argv[1], "wb");
    assert(f);
    uint32_t dataBytes = pcm.size()*2, riff = 36 + dataBytes, fmtLen = 16, sr = SR, br = SR*2;
    uint16_t fmt = 1, chans = 1, align = 2, bits = 16;
    fwrite("RIFF",1,4,f); fwrite(&riff,4,1,f); fwrite("WAVE",1,4,f);
    fwrite("fmt ",1,4,f); fwrite(&fmtLen,4,1,f); fwrite(&fmt,2,1,f); fwrite(&chans,2,1,f);
    fwrite(&sr,4,1,f); fwrite(&br,4,1,f); fwrite(&align,2,1,f); fwrite(&bits,2,1,f);
    fwrite("data",1,4,f); fwrite(&dataBytes,4,1,f); fwrite(pcm.data(),2,pcm.size(),f);
    fclose(f);
    return 0;
}
