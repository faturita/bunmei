/* sinksound.cpp -- synthesizes the sound of a ship that sinks into a WAV file.
 *
 * The wet cousin of sounds/lose.wav (three falling pulse notes, 0.4 s, very quiet).  Voices:
 *   - splash: LFSR noise through a lowpass that closes, so it starts bright and gets darker;
 *   - hull: a 25% pulse that slides down, as lose.wav falls, the ship going under;
 *   - bubbles: short sines that slide UP while they fade, as real bubbles sound.
 * About 1 s.  Deterministic: same binary, same file.  Mono 16-bit 44.1 kHz, as quiet as lose.wav
 * and win.wav (about -35 dB RMS).
 *
 * Usage: g++ -O2 -std=c++17 tools/sinksound.cpp -o tmp/sinksound && ./tmp/sinksound sounds/sink.wav
 */
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <algorithm>
#include <vector>

static const int    SR = 44100;
static const double LENGTH = 1.0;
static const double TARGET_RMS_DB = -33.0;
static const double PI = 3.14159265358979;

struct Bubble { double start, length, hz, level; };
static const Bubble BUBBLES[] = {
    {0.36, 0.09, 260, 0.55}, {0.49, 0.07, 390, 0.50}, {0.58, 0.08, 310, 0.45},
    {0.69, 0.06, 520, 0.35}, {0.77, 0.06, 440, 0.28}, {0.87, 0.05, 640, 0.18},
};

int main(int argc, char** argv)
{
    assert(argc == 2);
    std::vector<double> out((int)(LENGTH*SR), 0.0);

    // The splash, two lowpass poles.
    uint16_t lfsr = 0xACE1;
    double noise = 0, y1 = 0, y2 = 0;
    for (size_t i = 0; i < out.size(); i++)
    {
        double t = (double)i/SR;
        if (i % 3 == 0)
        {
            uint16_t bit = (lfsr ^ (lfsr >> 1)) & 1;
            lfsr = (lfsr >> 1) | (bit << 14);
            noise = (lfsr & 1) ? 1.0 : -1.0;
        }
        double cutoff = 350 + 6500*exp(-t/0.10);
        double k = 1 - exp(-2*PI*cutoff/SR);
        y1 += k*(noise - y1);
        y2 += k*(y1 - y2);
        out[i] += y2 * std::min(1.0, t/0.006) * exp(-t/0.17);
    }

    // The hull going down, from 0.06 to 0.50 s.
    double phase = 0;
    for (int i = (int)(0.06*SR); i < (int)(0.50*SR); i++)
    {
        double u = ((double)i/SR - 0.06)/0.44;
        phase += 420*pow(90.0/420, u)/SR;
        double pulse = (phase - floor(phase) < 0.25) ? 0.75 : -0.25;
        out[i] += 0.35 * pulse * std::min(1.0, u/0.04) * (1 - u);
    }

    for (const Bubble& b : BUBBLES)
    {
        double ph = 0;
        for (int i = 0; i < (int)(b.length*SR); i++)
        {
            double u = i/(b.length*SR);
            ph += b.hz*(1 + 0.9*u*u)/SR;
            out[(int)(b.start*SR) + i] += b.level * sin(2*PI*ph) * std::min(1.0, u/0.08) * pow(1 - u, 1.5);
        }
    }

    double sum = 0;
    for (double v : out) sum += v*v;
    double gain = pow(10, TARGET_RMS_DB/20)/sqrt(sum/out.size());
    std::vector<int16_t> pcm;
    for (double v : out)
    {
        assert(fabs(v*gain) < 1.0);
        pcm.push_back((int16_t)lrint(v*gain*32767));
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
