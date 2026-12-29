/* religionsongs.cpp -- synthesizes the songs of the seven religions, 8-bit chiptunes, into WAV files.
 *
 * Played when a religion is founded (src/religion.cpp). All the melodies are ORIGINAL, written for
 * bunmei: none quotes a hymn, a prayer or any existing song. What each one takes from its tradition:
 *   dingir        "Ziggurat"    D phrygian. A lyre (as those of Ur) and double reed pipes, one of them
 *                               a drone, over the frame drum of a procession.
 *   hinduism      "Arati"       Raga Yaman mode on D. A sitar that bends into its notes over a tanpura;
 *                               tabla in teental (16 beats, no bass on the third four); ends in a tihai.
 *   buddhism      "Bodhi"       Pentatonic on G. A temple bell, singing bowls, a wooden fish keeping
 *                               the pulse, low horns, and a flute with a lot of silence.
 *   judaism       "Simcha"      Ahava Rabbah mode on D. The call of a shofar, then a klezmer clarinet
 *                               over an oom-pah that gets faster and faster.
 *   christianity  "Cathedral"   D dorian organum (chant in parallel fifths), then a gothic organ in D
 *                               minor with running sixteenths, that ends in D major with bells.
 *   islam         "Alhambra"    Maqam Bayati on D, with its quarter tone, that visits Hijaz on G. A ney,
 *                               an oud, and a darbuka playing maqsum.
 *   confucianism  "Rites"       Pentatonic on F. Court ritual music: three strokes on the wooden box
 *                               start it, one bronze bell per beat, a guqin, and the scraped tiger ends it.
 * About 20 s each. Deterministic. Mono 16-bit 44.1 kHz, about -16 LUFS like the faction songs.
 *
 * Usage: g++ -O2 -std=c++17 tools/religionsongs.cpp -o tmp/religionsongs && ./tmp/religionsongs sounds
 */
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cassert>
#include <string>
#include <vector>
#include <functional>

static const int    SR = 44100;
static const double LENGTH = 20.0;              // Seconds of each song.
static const double LOWPASS_HZ = 6000.0;        // Smooths the raw pulses, as the other songs sound.

struct Note { double midi; double beats; };     // midi 0 = rest; x.5 = a quarter tone up.
typedef std::vector<Note> Tune;

static std::vector<double> mix;
static uint16_t lfsr = 1;
static double noiseBit()
{
    uint16_t bit = (lfsr ^ (lfsr >> 1)) & 1; lfsr = (lfsr >> 1) | (bit << 14);
    return (lfsr & 1) ? 1.0 : -1.0;
}

static double midiHz(double m) { return 440.0*pow(2.0, (m-69)/12.0); }
static double chip(double v) { return round(v*7.5)/7.5; }      // 4-bit steps.

// ---- Instruments ------------------------------------------------------------------------

// Pulse wave. `decay`: 0 = held, high = plucked. `bend`: starts that many semitones flat and
// slides up in `bendtime`. `breath`: LFSR noise, strongest at the attack.
struct Pulse { double duty, amp, attack, decay, vibrato, vibratohz, bend, bendtime, breath; };
static void pulse(double t0, double dur, double midi, const Pulse& p)
{
    if (midi <= 0) return;
    const double dc = 2*p.duty - 1;                              // A narrow pulse is off centre.
    double phase = 0, nz = 0;
    int n0 = (int)(t0*SR), n = (int)((dur+0.05)*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR;
        double cents = (t < p.bendtime) ? -p.bend*(1 - t/p.bendtime) : 0;
        if (t > 0.2) cents += p.vibrato*sin(2*M_PI*p.vibratohz*t);
        phase += midiHz(midi + cents)/SR; phase -= floor(phase);
        double env = std::min(1.0, t/p.attack) * exp(-t*p.decay);
        if (t > dur) env *= std::max(0.0, 1 - (t-dur)/0.05);
        if (i % 3 == 0) nz = noiseBit();
        mix[n0+i] += p.amp*env*((phase < p.duty ? 1.0 : -1.0) - dc + p.breath*(0.2 + 0.8*exp(-t*18))*nz);
    }
}

// NES-like triangle: the bass.
static void triangle(double t0, double dur, double midi, double amp)
{
    double phase = 0;
    int n0 = (int)(t0*SR), n = (int)(dur*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        phase += midiHz(midi)/SR; phase -= floor(phase);
        double env = std::min(1.0, i/(0.005*SR)) * std::min(1.0, (n-i)/(0.02*SR));
        mix[n0+i] += amp*env*chip(phase < 0.5 ? 4*phase-1 : 3-4*phase);
    }
}

// Skin drum: a sine falling from hz+drop to hz (a negative drop rises, as the tabla's left hand).
static void drum(double t0, double hz, double drop, double decay, double amp, double slap)
{
    double phase = 0;
    int n0 = (int)(t0*SR), n = (int)(5.0/decay*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR;
        phase += (hz + drop*exp(-t*22))/SR;
        double s = (t < 0.015) ? slap*noiseBit()*exp(-t*180) : 0;
        mix[n0+i] += amp*(exp(-t*decay)*chip(sin(2*M_PI*phase)) + s);
    }
}

// Noise hit: rattles, brushes and scrapes. `hold` keeps each noise bit that many samples (darker).
static void noise(double t0, double decay, int hold, double amp)
{
    double nz = 0;
    int n0 = (int)(t0*SR), n = (int)(5.0/decay*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        if (i % hold == 0) nz = noiseBit();
        mix[n0+i] += amp*exp(-i/(double)SR*decay)*nz;
    }
}

// Bell: inharmonic partials, the higher ones die first. `beat` detunes a twin of each partial, in
// Hz: the slow pulsing of a singing bowl or a large bell.
static void bell(double t0, double midi, double decay, double beat, double amp)
{
    static const double RATIO[] = {0.5, 1.0, 1.19, 1.5, 2.0, 2.74, 3.76};
    static const double LEVEL[] = {0.5, 1.0, 0.35, 0.3, 0.5, 0.3, 0.2};
    int n0 = (int)(t0*SR), n = (int)(6.0/decay*SR);
    for (int i=0; i<n && n0+i<(int)mix.size(); i++)
    {
        double t = i/(double)SR, v = 0;
        for (int k=0; k<7; k++)
        {
            double hz = midiHz(midi)*RATIO[k];
            v += LEVEL[k]*exp(-t*decay*(0.6 + 0.8*k))*0.5*(sin(2*M_PI*hz*t) + sin(2*M_PI*(hz+beat)*t));
        }
        mix[n0+i] += amp*std::min(1.0, t/0.002)*v;
    }
}

// The echo of a large room.
static void echo(double delay, double feedback)
{
    int d = (int)(delay*SR);
    for (size_t i=d; i<mix.size(); i++) mix[i] += feedback*mix[i-d];
}

// ---- Tunes ------------------------------------------------------------------------------

// Every tune is checked: its length, and that each note belongs to the scale (pitch classes).
static void check(const Tune& tune, double beats, const std::vector<double>& scale)
{
    double sum = 0;
    for (const Note& n : tune)
    {
        sum += n.beats;
        bool in = (n.midi == 0);
        for (double s : scale) in = in || fabs(fmod(n.midi, 12.0) - s) < 1e-9;
        assert(in);
    }
    assert(fabs(sum - beats) < 1e-9);
}

// Plays the tune from t0; the last note is held `ring` seconds more.
static void play(const Tune& tune, double t0, double beat, double ring, double legato, const Pulse& p, double transpose = 0)
{
    double t = t0;
    for (size_t i=0; i<tune.size(); i++)
    {
        double dur = tune[i].beats*beat*legato + (i+1 == tune.size() ? ring : 0);
        if (tune[i].midi > 0) pulse(t, dur, tune[i].midi + transpose, p);
        t += tune[i].beats*beat;
    }
}

static void dingir()
{
    const double B = 60/72.0;                                   // 5 bars of 4, then it rings.
    const Tune pipes = {
        {69,1.5},{70,.5},{69,1},{67,1},   {65,1},{67,.5},{65,.5},{63,1},{62,1},
        {69,.5},{70,.5},{72,1},{74,1.5},{72,.5},   {70,1},{69,.5},{67,.5},{63,1},{62,1} };
    check(pipes, 16, {2,3,5,7,9,10,0});
    play(pipes, 4*B, B, 2.2, 0.96, {0.25, 0.20, 0.03, 0.15, 0.12, 5.5, 0.6, 0.08, 0.08});
    pulse(4*B, 16*B + 2.0, 50, {0.25, 0.09, 0.08, 0, 0.05, 4.0, 0.5, 0.2, 0.05});     // The drone pipe.

    const double LYRE[] = {50, 57, 62, 63, 65, 63, 62, 57};
    for (int e=0; e<40; e++)
        pulse(e*B/2, B, LYRE[e%8], {0.125, e%4 ? 0.13 : 0.19, 0.003, 4.5, 0, 0, 0, 0.01, 0});
    for (int k=0; k<3; k++) pulse(20*B + k*0.06, 2.8, 50 + (k==1 ? 7 : k==2 ? 12 : 0), {0.125, 0.2, 0.003, 1.4, 0, 0, 0, 0.01, 0});
    for (int bar=0; bar<5; bar++)
    {
        drum((bar*4 + 0.0)*B, 62, 70, 7, 0.55, 0.3);
        drum((bar*4 + 1.5)*B, 92, 60, 10, 0.30, 0.3);
        drum((bar*4 + 2.0)*B, 62, 70, 7, 0.45, 0.3);
        for (double b : {1.0, 3.0, 3.5}) noise((bar*4 + b)*B, 28, 2, 0.07);
    }
    drum(20*B, 55, 80, 4, 0.6, 0.3);
    echo(0.23, 0.22);
}

static void hinduism()
{
    const double B = 0.5, T0 = 4*B;                             // 4 beats of tanpura, then 2 x teental.
    const Tune sitar = {
        {61,1},{64,1},{66,2},   {68,.5},{66,.5},{64,1},{66,1},{64,1},
        {66,.5},{68,.5},{71,1},{73,.5},{71,.5},{69,1},   {68,.5},{69,.5},{68,.5},{66,.5},{64,1},{62,1},
        {66,.5},{68,.5},{71,.5},{73,.5},{74,2},   {73,.5},{74,.5},{76,.5},{74,.5},{73,.5},{71,.5},{69,1},
        {71,.25},{69,.25},{68,.25},{66,.25},{69,.25},{68,.25},{66,.25},{64,.25},
        {66,.25},{68,.25},{69,.25},{71,.25},{73,.25},{74,.25},{76,.25},{78,.25},
        {73,.25},{76,.25},{74,.5},{73,.25},{76,.25},{74,.5},{73,.25},{76,.25},{74,.5},{74,1} };   // Tihai.
    check(sitar, 32, {2,4,6,8,9,11,1});
    play(sitar, T0, B, 1.8, 1.1, {0.125, 0.24, 0.003, 2.0, 0.25, 6.0, 1.0, 0.09, 0.02});
    play(sitar, T0 + 0.012, B, 1.8, 1.1, {0.0625, 0.10, 0.003, 1.5, 0.25, 6.0, 1.0, 0.09, 0}, 12);    // Its buzz.

    // Tanpura: Pa sa sa Sa, over and over, detuned by the sympathetic strings.
    const double TANPURA[] = {57, 62, 62, 50};
    for (int k=0; k*0.6 < 18.2; k++)
        for (double detune : {-0.04, 0.04})
            pulse(k*0.6, 2.2, TANPURA[k%4] + detune, {0.0625, 0.075, 0.02, 1.1, 0, 0, 0, 0.01, 0});

    for (int b=0; b<32; b++)
    {
        double t = T0 + b*B;
        bool open = (b%16) < 9 || (b%16) > 12;                  // The khali: the left hand is silent.
        if (open) drum(t, 105, -35, 9, 0.38, 0.1);
        drum(t, 370, 60, 22, b%4 ? 0.16 : 0.24, 0.5);
        if (b >= 16 || b%4 == 3) drum(t + B/2, 370, 60, 30, 0.11, 0.4);
        if (b >= 24) { drum(t + B/4, 370, 60, 34, 0.07, 0.3); drum(t + 3*B/4, 370, 60, 34, 0.07, 0.3); }
    }
    for (double b : {0.0, 2.0, 20.0, 36.0}) bell(b*B, 86, 2.5, 3, 0.11);       // The temple bell.
    drum(36*B, 100, -30, 5, 0.4, 0.1);
}

static void buddhism()
{
    const double B = 1.0;                                       // One beat, one breath.
    const Tune flute = {
        {0,2},{74,1.5},{76,.5},   {74,1},{71,1},{69,2},
        {67,1},{69,.5},{71,.5},{74,1},{71,1},   {69,1.5},{64,.5},{67,2} };
    check(flute, 16, {7,9,11,2,4});
    play(flute, 0, B, 1.5, 0.97, {0.5, 0.17, 0.07, 0.12, 0.18, 4.2, 1.0, 0.12, 0.09});

    bell(0, 43, 0.45, 0.7, 0.42);                                // Bonsho.
    bell(8, 43, 0.45, 0.7, 0.36);
    bell(4, 67, 0.6, 1.3, 0.16);                                 // Bowls: G, D, G.
    bell(12, 74, 0.6, 1.6, 0.13);
    bell(16, 67, 0.6, 1.3, 0.18);
    bell(16, 43, 0.55, 0.7, 0.36);
    for (double t : {1.0, 9.0})                                  // The low horns, a fifth apart.
        for (double m : {43.0, 43.06, 50.0})
            pulse(t, 6.5, m, {0.25, 0.055, 0.9, 0.12, 0.06, 3.0, 0.7, 0.8, 0.04});
    for (int k=0; k<24; k++)                                     // The wooden fish.
        drum(4 + k*0.5, 410, 160, 32, k%2 ? 0.13 : 0.24, 0.2);
    echo(0.37, 0.25);
}

static void judaism()
{
    // The shofar: a grace note, the leap of a fifth, and a last push upwards.
    const Pulse SHOFAR = {0.3, 0.26, 0.05, 0.05, 0.10, 5.0, 1.5, 0.12, 0.16};
    pulse(0.10, 0.45, 62, SHOFAR);
    pulse(0.55, 1.95, 69, SHOFAR);
    pulse(2.50, 0.55, 74, SHOFAR);

    const std::vector<Tune> bars = {
        {{62,.5},{63,.5},{66,.5},{67,.5},{69,1},{69,1}},
        {{70,.5},{69,.5},{67,.5},{66,.5},{67,1},{70,1}},
        {{66,.5},{67,.5},{69,.5},{70,.5},{72,.5},{70,.5},{69,1}},
        {{67,.5},{66,.5},{63,.5},{66,.5},{62,2}},
        {{74,1},{74,.5},{75,.5},{74,.5},{72,.5},{70,1}},
        {{72,1},{72,.5},{74,.5},{72,.5},{70,.5},{67,1}},
        {{70,.5},{69,.25},{70,.25},{69,.5},{67,.5},{66,.5},{67,.25},{66,.25},{63,.5},{66,.5}},
        {{62,.5},{69,.5},{66,.5},{63,.5},{62,1},{74,1}} };
    struct Chord { double root; double pah[3]; };
    const Chord D = {38, {54,57,62}}, G = {43, {55,58,62}}, C = {36, {55,60,63}};
    const Chord chords[] = {D, G, D, D, G, C, D, D};

    double t = 3.4;
    for (int b=0; b<8; b++)
    {
        const double B = 60/(112 + 5.4*b);                      // Faster every bar: 112 to 150 bpm.
        check(bars[b], 4, {2,3,6,7,9,10,0});
        play(bars[b], t, B, b==7 ? 0.5 : 0, 0.86, {0.5, 0.21, 0.008, 0.8, 0.25, 6.5, 0.8, 0.05, 0.03});
        if (b >= 4) play(bars[b], t, B, b==7 ? 0.5 : 0, 0.7, {0.25, 0.08, 0.005, 2.0, 0, 0, 0, 0.01, 0}, 12);  // The fiddle joins.
        for (int k=0; k<4; k++)
        {
            triangle(t + k*B, B*0.45, chords[b].root + (k%2 ? 7 : 0) + 12, 0.34);
            if (b == 7 && k == 3) break;
            for (double m : chords[b].pah) pulse(t + (k+0.5)*B, B*0.22, m, {0.25, 0.075, 0.004, 3, 0, 0, 0, 0.01, 0});
            drum(t + k*B, 65, 60, 14, 0.34, 0.2);
            noise(t + (k+0.5)*B, 40, 1, 0.11);
        }
        t += 4*B;
    }
    const double last = t - 60/150.0*1.0;                       // Everybody on the last beat.
    for (double m : {50.0, 57.0, 62.0, 66.0}) pulse(last, 0.6, m, {0.25, 0.10, 0.004, 2, 0, 0, 0, 0.01, 0});
    noise(last, 5, 1, 0.13);
    echo(0.11, 0.12);
}

static void christianity()
{
    const double B = 60/90.0;                                    // 2 bars of chant, 4 of organ.
    const Pulse MONKS = {0.5, 0.15, 0.09, 0, 0.08, 4.5, 0.3, 0.1, 0.03};
    const Pulse ORGAN = {0.5, 0.055, 0.02, 0, 0, 0, 0, 0.01, 0};
    const Tune chant = { {62,1},{65,1},{64,.5},{62,.5},{67,1},   {69,1},{67,.5},{65,.5},{64,1},{62,1} };
    check(chant, 8, {2,4,5,7,9,11,0});
    play(chant, 0, B, 0, 1.0, MONKS);
    play(chant, 0, B, 0, 1.0, MONKS, -5);                        // Organum: the fourth below...
    play(chant, 0, B, 0, 1.0, MONKS, -12);                       // ...and the octave.

    const Tune soprano = {
        {77,1.5},{76,.5},{74,2},   {74,1},{72,1},{70,2},
        {73,1},{76,1},{74,.5},{73,1.5},   {74,4} };
    check(soprano, 16, {2,4,5,7,9,10,0,1});
    for (double octave : {0.0, 12.0})                            // Two ranks of pipes.
        play(soprano, 8*B, B, 1.9, 0.99, {0.25, octave ? 0.06 : 0.18, 0.015, 0, 0, 0, 0, 0.01, 0}, octave);

    struct Chord { double pedal; double pad[3]; double run[4]; };
    const Chord chords[] = {
        {38, {57,62,65}, {62,65,69,74}},                         // D minor
        {43, {58,62,67}, {62,67,70,74}},                         // G minor
        {45, {57,61,64}, {61,64,69,73}},                         // A major
        {38, {57,62,66}, {62,66,69,74}} };                       // D major: the light through the windows.
    const int RUN[] = {0,1,2,1,3,2,1,2};
    for (int b=0; b<4; b++)
    {
        const double t = (8 + 4*b)*B, len = 4*B + (b == 3 ? 1.9 : 0);
        triangle(t, len*0.99, chords[b].pedal + 12, 0.20);
        triangle(t, len*0.99, chords[b].pedal, 0.16);
        for (double m : chords[b].pad) pulse(t, len*0.98, m, ORGAN);
        for (int s=0; s<(b == 3 ? 8 : 16); s++)
            pulse(t + s*B/4, B/4*0.9, chords[b].run[RUN[s%8]], {0.125, 0.12, 0.004, 2, 0, 0, 0, 0.01, 0});
    }
    bell(0, 50, 0.7, 0.8, 0.22);
    bell(8*B, 50, 0.7, 0.8, 0.22);
    const double PEAL[] = {74, 69, 66, 62, 74, 69, 66, 62};
    for (int k=0; k<8; k++) bell((20 + k*0.75)*B, PEAL[k] + 12, 1.3, 1.5, 0.20);
    echo(0.31, 0.30);                                            // A very large nave.
}

static void islam()
{
    const double B = 0.6;                                        // Bar 1 is the ney alone; 7 bars.
    const Tune ney = { {67,1.5},{65,.5},{63.5,1},{62,1} };
    const Tune bayati = {
        {62,.5},{63.5,.5},{65,.5},{67,.5},{65,.5},{63.5,.5},{62,1},
        {65,.5},{67,.5},{69,.5},{70,.5},{69,.5},{67,.5},{65,.5},{67,.5},
        {69,.25},{70,.25},{69,.25},{67,.25},{65,.5},{63.5,.5},{65,.25},{63.5,.25},{62,.5},{62,1} };
    const Tune hijaz = {
        {67,.5},{68,.5},{71,1},{72,.5},{71,.5},{68,.5},{67,.5},
        {72,.5},{74,.5},{75,.5},{74,.5},{72,.5},{71,.25},{68,.25},{67,1} };
    const Tune home = { {69,.5},{67,.5},{65,.5},{63.5,.5},{62,2} };
    const std::vector<double> BAYATI = {2,3.5,5,7,9,10,0};
    check(ney, 4, BAYATI); check(bayati, 12.0, BAYATI); check(hijaz, 8, {7,8,11,0,2,3}); check(home, 4, BAYATI);

    const Pulse NEY = {0.5, 0.17, 0.05, 0.1, 0.30, 5.2, 1.0, 0.13, 0.14};
    const Pulse OUD = {0.25, 0.25, 0.003, 3.2, 0, 0, 0.4, 0.03, 0.03};
    play(ney, 0, B, 0, 1.0, NEY, 12);
    play(bayati, 4*B, B, 0, 1.0, OUD);
    play(hijaz, 16*B, B, 0, 1.0, OUD);
    play(hijaz, 16*B, B, 0, 1.0, NEY, 12);                       // The ney comes back for Hijaz.
    play(home, 24*B, B, 1.9, 1.0, OUD);
    play(home, 24*B, B, 1.6, 1.0, NEY, 12);
    for (int s=0; s<8; s++) pulse(26*B + s*0.09, 0.3, 50, {0.25, 0.10, 0.003, 6, 0, 0, 0, 0.01, 0});  // Tremolo.

    for (double m : {38.0, 50.0}) pulse(0, 28*B + 1.6, m, {0.125, 0.055, 0.5, 0, 0.03, 3, 0, 0.01, 0});  // Drone on D.
    for (int bar=1; bar<7; bar++)                                // Maqsum: dum tek - tek dum - tek -
    {
        const double t = bar*4*B;
        for (double e : {0.0, 4.0}) drum(t + e*B/2, 82, 60, 9, 0.48, 0.2);
        for (double e : {1.0, 3.0, 6.0}) { drum(t + e*B/2, 420, 120, 30, 0.20, 0.8); noise(t + e*B/2, 45, 1, 0.09); }
        for (double e : {2.5, 5.5, 7.0, 7.5}) noise(t + e*B/2, 60, 1, 0.05);
    }
    drum(28*B, 82, 60, 6, 0.55, 0.2);
    echo(0.27, 0.18);
}

static void confucianism()
{
    const double B = 60/66.0;                                    // A bar of strokes, 4 of music.
    const Tune bells = {
        {65,1},{67,1},{69,1},{67,1},   {72,1},{74,1},{72,2},
        {69,1},{72,1},{69,1},{67,1},   {62,1},{67,1},{65,2} };
    check(bells, 16, {5,7,9,0,2});

    for (double b : {0.0, 1.0, 2.0})                             // The zhu, the wooden box: begin.
    {
        drum(b*B, 190, 110, 16, 0.50, 0.7);
        noise(b*B, 35, 5, 0.14);
    }
    double t = 4*B;
    for (const Note& n : bells)
    {
        bell(t, n.midi, 1.0, 1.0, 0.30);                         // Bianzhong...
        bell(t, n.midi + 12, 3.0, 2.0, 0.09);                    // ...and the stone chimes.
        t += n.beats*B;
    }
    // The guqin answers after each bell, sliding into its note.
    const Tune guqin = {
        {0,.5},{53,1},{55,1},{57,.5},{55,1},   {0,.5},{60,1},{62,.5},{60,.5},{57,1.5},
        {0,.5},{57,1},{60,1},{57,.5},{55,1},   {0,.5},{50,1},{55,.5},{53,2} };
    check(guqin, 16, {5,7,9,0,2});
    play(guqin, 4*B, B, 0.4, 1.0, {0.25, 0.17, 0.003, 1.6, 0.20, 4.5, 2.0, 0.16, 0.02});
    for (int bar=1; bar<5; bar++)
    {
        triangle(4*bar*B, 3.8*B, 41, 0.17);                      // Mouth organs, very low.
        drum(4*bar*B, 58, 60, 5, 0.42, 0.2);
        drum((4*bar + 3)*B, 58, 60, 7, 0.22, 0.2);
    }
    for (double s : {18.30, 18.75, 19.20})                       // The yu, the wooden tiger: end.
        for (int tooth=0; tooth<9; tooth++) noise(s + tooth*0.030, 70, 3, 0.20);
    echo(0.19, 0.18);
}

// ---- WAV --------------------------------------------------------------------------------

// Low-pass, fade the end, normalize to the RMS that lands at -16 LUFS, soft-limit, write.
static void render(const std::string& file, const std::function<void()>& song, double rmsdb)
{
    mix.assign((size_t)(LENGTH*SR), 0.0);
    lfsr = 1;
    song();

    double a = 1 - exp(-2*M_PI*LOWPASS_HZ/SR), y = 0, e = 0;
    for (double& v : mix) { y += a*(v - y); v = y; }
    const size_t fade = (size_t)(0.4*SR);
    for (size_t i=0; i<fade; i++) mix[mix.size()-1-i] *= i/(double)fade;
    for (double v : mix) e += v*v;
    const double gain = pow(10.0, rmsdb/20.0) / sqrt(e/mix.size());

    std::vector<int16_t> pcm(mix.size());
    for (size_t i=0; i<mix.size(); i++) pcm[i] = (int16_t)lround(32767.0*0.98*tanh(mix[i]*gain));

    FILE* f = fopen(file.c_str(), "wb");
    assert(f);
    uint32_t dataBytes = (uint32_t)(pcm.size()*2), riff = 36 + dataBytes, sr = SR, br = SR*2, fmtLen = 16;
    uint16_t fmt = 1, chans = 1, align = 2, bits = 16;
    fwrite("RIFF",1,4,f); fwrite(&riff,4,1,f); fwrite("WAVE",1,4,f);
    fwrite("fmt ",1,4,f); fwrite(&fmtLen,4,1,f); fwrite(&fmt,2,1,f); fwrite(&chans,2,1,f);
    fwrite(&sr,4,1,f); fwrite(&br,4,1,f); fwrite(&align,2,1,f); fwrite(&bits,2,1,f);
    fwrite("data",1,4,f); fwrite(&dataBytes,4,1,f); fwrite(pcm.data(),2,pcm.size(),f);
    fclose(f);
    printf("%s: %.1f s\n", file.c_str(), mix.size()/(double)SR);
}

int main(int argc, char** argv)
{
    assert(argc == 2);
    const std::string dir = std::string(argv[1]) + "/";
    // The RMS of each song is tuned by hand with ffmpeg ebur128.
    render(dir + "dingir.wav",       dingir,       -15.6);
    render(dir + "hinduism.wav",     hinduism,     -15.8);
    render(dir + "buddhism.wav",     buddhism,     -15.2);
    render(dir + "judaism.wav",      judaism,      -15.4);
    render(dir + "christianity.wav", christianity, -15.3);
    render(dir + "islam.wav",        islam,        -15.7);
    render(dir + "confucianism.wav", confucianism, -15.0);
    return 0;
}
