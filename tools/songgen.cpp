/* songgen.cpp -- synthesizes Bunmei's intro song into a WAV file.
 *
 * "Safari ya Bunmei" (The journey of Bunmei): an ORIGINAL piece written for the intro, in the
 * style of a Swahili choral anthem (solo call, choir response, kalimba, djembe, strings, a key
 * change for the climax).  It does not quote any existing song.  Everything is synthesized here:
 * formant-filtered choir voices, a plucked kalimba, detuned-saw strings, membrane drums and a
 * Freeverb-style reverb.  Deterministic: same binary, same file.
 *
 * Lyrics (Swahili):  Jua linachomoza (the sun is rising) / Eeya, mwanga! (light!) /
 *   Dunia mpya inaamka (a new world awakens) / Tuende pamoja! (let's go together) /
 *   Safari yetu (our journey) / Safari ya wanadamu, jua linatuongoza (the journey of mankind,
 *   the sun guides us).
 *
 * Timeline (96 bpm, one bar = 2.5 s), matched to the intro's visuals:
 *   bars 1-4 dawn: kalimba + strings, choir hum from bar 2 (the title fades in);
 *   bars 5-16 verse: solo calls, choir answers, shaker then djembe;
 *   bars 17-24 chorus in D; bars 25-32 the same chorus in E with descant, drums and claps;
 *   bars 33-36 coda and reverb tail.  About 96 s.
 *
 * Usage: g++ -O2 -std=c++17 tools/songgen.cpp -o tmp/songgen && ./tmp/songgen sounds/bunmei.wav
 */
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cstdint>
#include <cassert>
#include <string>
#include <vector>
#include <random>
#include <sstream>
#include <algorithm>

static const int SR = 44100;
static const double BPM = 96.0;
static const double BEAT = 60.0/BPM;
static const int NBARS = 36;
static const double TAIL = 6.0;
static const int TOTAL = (int)((NBARS*4*BEAT + TAIL)*SR);
static const double TWOPI = 2.0*M_PI;

static std::mt19937 rng(20261123);
static double urand(double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng); }
static double noise() { return urand(-1.0, 1.0); }
static double mtof(double m) { return 440.0*pow(2.0, (m - 69.0)/12.0); }
static double beatTime(double beat) { return beat*BEAT; }

// One instrument group.  Stems are levelled separately (RMS while active) and then mixed.
struct Stem
{
    const char *name;
    double levelDb, send;
    std::vector<float> L, R;
    Stem(const char *n, double lv, double s) : name(n), levelDb(lv), send(s), L(TOTAL, 0.0f), R(TOTAL, 0.0f) {}
    void add(int i, double v, double pan)
    {
        if (i < 0 || i >= TOTAL) return;
        double a = (pan + 1.0)*M_PI/4.0;
        L[i] += (float)(v*cos(a));
        R[i] += (float)(v*sin(a));
    }
};

// RBJ biquad, transposed direct form II (tolerates coefficient changes while running).
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void set(double nb0, double nb1, double nb2, double a0, double na1, double na2)
    { b0 = nb0/a0; b1 = nb1/a0; b2 = nb2/a0; a1 = na1/a0; a2 = na2/a0; }
    void bandpass(double f, double q)   // Constant 0 dB peak.
    { double w = TWOPI*f/SR, al = sin(w)/(2*q); set(al, 0, -al, 1 + al, -2*cos(w), 1 - al); }
    void lowpass(double f, double q)
    { double w = TWOPI*f/SR, al = sin(w)/(2*q), c = cos(w); set((1 - c)/2, 1 - c, (1 - c)/2, 1 + al, -2*c, 1 - al); }
    void highpass(double f, double q)
    { double w = TWOPI*f/SR, al = sin(w)/(2*q), c = cos(w); set((1 + c)/2, -(1 + c), (1 + c)/2, 1 + al, -2*c, 1 - al); }
    double run(double x) { double y = b0*x + z1; z1 = b1*x - a1*y + z2; z2 = b2*x - a2*y; return y; }
};

// Removes the aliasing of a naive sawtooth at the wrap point.
static double polyblep(double t, double dt)
{
    if (t < dt) { t /= dt; return t + t - t*t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0)/dt; return t*t + t + t + 1.0; }
    return 0.0;
}

// --- Harmony ---

struct Chord { int root, third, fifth, bass; };     // Pitch classes.

static int pcOf(const std::string &s, size_t &k)
{
    static const int base[7] = {9, 11, 0, 2, 4, 5, 7};     // A B C D E F G
    int pc = base[s[k] - 'A']; k++;
    if (k < s.size() && s[k] == '#') { pc++; k++; }
    return (pc + 12) % 12;
}

static Chord parseChord(const std::string &s)
{
    size_t k = 0;
    Chord c;
    c.root = pcOf(s, k);
    int third = 4;
    if (s.compare(k, 3, "sus") == 0) { third = 5; k += 3; }
    else if (k < s.size() && s[k] == 'm') { third = 3; k++; }
    c.third = (c.root + third) % 12;
    c.fifth = (c.root + 7) % 12;
    c.bass = c.root;
    if (k < s.size() && s[k] == '/') { k++; c.bass = pcOf(s, k); }
    return c;
}

// One chord per bar.  The climax (bars 25-32) is the chorus a whole step up: the A chord that
// ends the D chorus is the IV of E, so the modulation pivots on it.
static const char *chordNames[NBARS] = {
    "D", "G/D", "D", "Asus",                                // 1-4 dawn
    "D", "Bm", "G", "A",  "D", "Bm", "G", "A",  "D", "Bm", "G", "A",    // 5-16 verse
    "G", "D/F#", "Em", "A", "G", "D/F#", "Bm", "A",         // 17-24 chorus in D
    "A", "E/G#", "F#m", "B", "A", "E/G#", "C#m", "B",       // 25-32 chorus in E
    "E", "E", "E", "E",                                     // 33-36 coda
};
static Chord chords[NBARS];

static Chord chordAt(double beat) { return chords[std::min(NBARS - 1, std::max(0, (int)(beat/4)))]; }
static bool inChord(int midi, const Chord &c) { int pc = midi % 12; return pc == c.root || pc == c.third || pc == c.fifth; }
static int chordToneBelow(int from, const Chord &c) { int p = from - 1; while (!inChord(p, c)) p--; return p; }
static int lowestFrom(int pc, int lo) { int p = lo; while (p % 12 != pc) p++; return p; }

// --- Score ---

struct Note { double beat, dur; int midi; std::string syl; double vel; };

static int noteNum(const std::string &s)
{
    size_t k = 0;
    int pc = pcOf(s, k);
    return 12*(atoi(s.c_str() + k) + 1) + pc;
}

// "syllable:NOTE:beats" tokens, "r:beats" rests, "|" bar lines (ignored).  bar is 1-based.
static std::vector<Note> phrase(const char *text, int bar, double vel, int transpose = 0)
{
    std::vector<Note> out;
    double beat = (bar - 1)*4.0;
    std::istringstream in(text);
    std::string tok;
    while (in >> tok)
    {
        if (tok == "|") continue;
        std::vector<std::string> f;
        std::stringstream ts(tok);
        std::string part;
        while (std::getline(ts, part, ':')) f.push_back(part);
        if (f[0] == "r") { beat += atof(f[1].c_str()); continue; }
        assert(f.size() == 3);
        Note n = {beat, atof(f[2].c_str()), noteNum(f[1]) + transpose, f[0], vel};
        beat += n.dur;
        out.push_back(n);
    }
    return out;
}

// --- Voices ---

enum Onset { NONE, PLOSIVE, AFFRICATE, SIBILANT, NASAL, GLIDE_U, GLIDE_I };

static char vowelOf(const std::string &syl)
{
    for (int i = (int)syl.size() - 1; i >= 0; i--)
        if (strchr("aeiou", tolower(syl[i]))) return (char)tolower(syl[i]);
    return 'm';     // No vowel: a hum.
}

static Onset onsetOf(const std::string &syl)
{
    char c = (char)tolower(syl[0]);
    if (strchr("aeiou", c)) return NONE;
    if (c == 's' || c == 'f') return SIBILANT;
    if (c == 'c' || c == 'j') return AFFRICATE;
    if (c == 'm' || c == 'n') return NASAL;
    if (c == 'w') return GLIDE_U;
    if (c == 'y') return GLIDE_I;
    return PLOSIVE;
}

struct Formant { double f[3], g[3]; };
static const double BW[3] = {90, 110, 160};

static Formant formantOf(char v)
{
    switch (v)
    {
        case 'a': return {{730, 1090, 2440}, {1.0, 0.50, 0.25}};
        case 'e': return {{530, 1840, 2480}, {1.0, 0.45, 0.30}};
        case 'i': return {{300, 2290, 3010}, {1.0, 0.35, 0.25}};
        case 'o': return {{570,  840, 2410}, {1.0, 0.60, 0.15}};
        case 'u': return {{320,  870, 2240}, {1.0, 0.40, 0.10}};
        default:  return {{260, 1000, 2200}, {1.0, 0.06, 0.03}};    // 'm' hum.
    }
}

struct Voice { double formantScale, pan, gain, detune, delay, vibRate, vibDepth, attack, release, breath; };

// One sung syllable: band-limited glottal saw through three vowel formants, with vibrato, a
// small pitch scoop at the start and a consonant (noise burst, hiss, nasal or glide).
static void sing(Stem &st, const Note &n, const Voice &v)
{
    double t0 = beatTime(n.beat) + v.delay + urand(-0.006, 0.006);
    double dur = beatTime(n.dur);
    int start = (int)(t0*SR), len = (int)((dur + v.release)*SR);
    double f0 = mtof(n.midi + v.detune/100.0);

    Onset on = onsetOf(n.syl);
    Formant to = formantOf(vowelOf(n.syl)), from = to;
    if (on == NASAL) from = formantOf('m');
    if (on == GLIDE_U) from = formantOf('u');
    if (on == GLIDE_I) from = formantOf('i');
    double vowelDelay = on == SIBILANT ? 0.06 : on == AFFRICATE ? 0.035 : on == PLOSIVE ? 0.015 : 0.0;

    Biquad bp[3], cons;
    if (on == SIBILANT || on == AFFRICATE) cons.highpass(5000, 0.8); else cons.bandpass(1800, 1.2);
    double phase = urand(0, 1), vibPhase = urand(0, TWOPI), lp = 0, g[3] = {0, 0, 0};

    for (int i = 0; i < len; i++)
    {
        double t = (double)i/SR, tv = std::max(0.0, t - vowelDelay);
        double env = t > vowelDelay ? std::min(1.0, tv/v.attack) : 0.0;
        if (t > dur) env *= std::max(0.0, 1.0 - (t - dur)/v.release);

        double vd = v.vibDepth*std::min(1.0, std::max(0.0, (t - 0.25)/0.5));
        double scoop = -0.4*exp(-tv/0.05);
        double f = f0*pow(2.0, (vd*sin(TWOPI*v.vibRate*t + vibPhase) + scoop)/12.0);
        double dt = f/SR;
        phase += dt;
        if (phase >= 1.0) phase -= 1.0;
        lp += (2.0*phase - 1.0 - polyblep(phase, dt) - lp)*0.3;
        double src = lp + v.breath*noise();

        if ((i & 15) == 0)
        {
            double k = std::min(1.0, tv/0.08);
            for (int j = 0; j < 3; j++)
            {
                double ff = (from.f[j] + (to.f[j] - from.f[j])*k)*v.formantScale;
                if (j == 0) ff = std::max(ff, f*1.1);      // Singers raise F1 above the pitch.
                ff = std::min(ff, SR*0.45);
                bp[j].bandpass(ff, ff/BW[j]);
                g[j] = from.g[j] + (to.g[j] - from.g[j])*k;
            }
        }
        double out = 0;
        for (int j = 0; j < 3; j++) out += g[j]*bp[j].run(src);
        out *= env;

        if (on == PLOSIVE) out += 0.3*cons.run(noise())*exp(-t/0.01);
        if (on == AFFRICATE) out += 0.2*cons.run(noise())*exp(-t/0.02);
        if (on == SIBILANT && t < 0.07) out += 0.15*cons.run(noise())*sin(M_PI*t/0.07);

        st.add(start + i, out*n.vel*v.gain, v.pan);
    }
}

// Four-part choir from a soprano line: alto and tenor take the next chord tones below, the bass
// sings the chord's bass note.  Each part is several slightly detuned, late or early singers.
static void choir(Stem &st, const std::vector<Note> &soprano, int singers, double attack)
{
    for (const Note &s : soprano)
    {
        Chord c = chordAt(s.beat);
        int alto = chordToneBelow(s.midi - 2, c);
        int tenor = chordToneBelow(alto - 2, c);
        while (tenor > 67) tenor = chordToneBelow(tenor, c);
        int bass = lowestFrom(c.bass, 40);

        struct Part { int midi; double scale, pan, gain; } parts[4] = {
            {s.midi, 1.18, -0.35, 1.0}, {alto, 1.10, 0.35, 0.8}, {tenor, 1.0, -0.15, 0.8}, {bass, 0.95, 0.15, 0.9}};
        for (const Part &p : parts)
            for (int k = 0; k < singers; k++)
            {
                Voice v = {p.scale, p.pan + urand(-0.25, 0.25), p.gain, urand(-10, 10), urand(0, 0.03),
                           urand(4.6, 5.8), 0.18, attack, 0.3, 0.05};
                Note n = s;
                n.midi = p.midi;
                sing(st, n, v);
            }
    }
}

// --- Instruments ---

// Kalimba tine: the fundamental plus the two inharmonic partials that make it sound metallic.
static void kalimba(Stem &st, double beat, int midi, double vel, double pan)
{
    int start = (int)((beatTime(beat) + urand(-0.005, 0.005))*SR), len = (int)(1.8*SR);
    double f = mtof(midi);
    for (int i = 0; i < len; i++)
    {
        double t = (double)i/SR, a = std::min(1.0, t/0.002);
        double out = a*(sin(TWOPI*f*t)*exp(-t/0.6) + 0.3*sin(TWOPI*f*5.93*t)*exp(-t/0.07)
                      + 0.1*sin(TWOPI*f*13.2*t)*exp(-t/0.025)) + 0.15*noise()*exp(-t/0.0015);
        st.add(start + i, out*vel, pan);
    }
}

// Strings: three detuned saws, low-passed, slow bow attack.
static void padNote(Stem &st, double beatStart, double beatEnd, int midi, double vel, double cutoff)
{
    int start = (int)(beatTime(beatStart)*SR);
    double dur = beatTime(beatEnd - beatStart), rel = 1.5, f = mtof(midi), pan = urand(-0.5, 0.5);
    int len = (int)((dur + rel)*SR);
    double ph[3] = {urand(0, 1), urand(0, 1), urand(0, 1)}, det[3] = {-0.09, 0.0, 0.08};
    Biquad lp;
    lp.lowpass(cutoff, 0.6);
    for (int i = 0; i < len; i++)
    {
        double t = (double)i/SR, env = std::min(1.0, t/1.2);
        if (t > dur) env *= std::max(0.0, 1.0 - (t - dur)/rel);
        double s = 0;
        for (int k = 0; k < 3; k++)
        {
            double dt = f*pow(2.0, det[k]/12.0)/SR;
            ph[k] += dt;
            if (ph[k] >= 1.0) ph[k] -= 1.0;
            s += 2.0*ph[k] - 1.0 - polyblep(ph[k], dt);
        }
        st.add(start + i, lp.run(s/3.0)*env*vel*(1.0 + 0.1*sin(TWOPI*0.3*t)), pan);
    }
}

static void bassNote(Stem &st, double beat, double durBeats, int midi, double vel)
{
    int start = (int)(beatTime(beat)*SR);
    double dur = beatTime(durBeats), f = mtof(midi), ph = 0;
    int len = (int)((dur + 0.15)*SR);
    Biquad lp;
    lp.lowpass(500, 0.7);
    for (int i = 0; i < len; i++)
    {
        double t = (double)i/SR, env = std::min(1.0, t/0.005)*(0.6 + 0.4*exp(-t/0.15));
        if (t > dur) env *= std::max(0.0, 1.0 - (t - dur)/0.15);
        ph += f/SR;
        if (ph >= 1.0) ph -= 1.0;
        st.add(start + i, lp.run(sin(TWOPI*ph) + 0.3*(2.0*ph - 1.0))*env*vel, 0.0);
    }
}

// Drums: a pitch-swept sine (the membrane) plus filtered noise (the hand or the stick).
//   B djembe bass, T djembe tone, S djembe slap, L low ngoma drum, K shaker, C hand clap.
static void drum(Stem &st, char type, double beat, double vel, double pan)
{
    struct Spec { double f0, f1, tau, toneAmp, toneDecay, noiseAmp, noiseDecay; };
    Spec s;
    Biquad nf;
    switch (type)
    {
        case 'B': s = {130, 72, 0.03, 1.0, 0.25, 0.2, 0.02};  nf.lowpass(300, 0.7); break;
        case 'T': s = {280, 220, 0.015, 1.0, 0.12, 0.35, 0.025}; nf.bandpass(1000, 1.0); break;
        case 'S': s = {450, 420, 0.01, 0.4, 0.04, 1.0, 0.05}; nf.bandpass(3200, 0.8); break;
        case 'L': s = {100, 48, 0.08, 1.0, 0.8, 0.3, 0.06};   nf.lowpass(200, 0.7); break;
        case 'K': s = {0, 0, 1, 0.0, 1, 1.0, 0.05};           nf.highpass(6500, 0.7); break;
        default:  s = {0, 0, 1, 0.0, 1, 1.0, 0.08};           nf.bandpass(1300, 1.2); break;    // 'C'
    }
    int start = (int)((beatTime(beat) + urand(-0.004, 0.004))*SR);
    int len = (int)(6.0*std::max(s.toneAmp > 0 ? s.toneDecay : 0.0, s.noiseDecay)*SR);
    double ph = 0;
    for (int i = 0; i < len; i++)
    {
        double t = (double)i/SR;
        double f = s.f1 + (s.f0 - s.f1)*exp(-t/s.tau);
        ph += f/SR;
        double out = s.toneAmp*sin(TWOPI*ph)*exp(-t/s.toneDecay);
        double nenv = exp(-t/s.noiseDecay);
        if (type == 'K') nenv *= std::min(1.0, t/0.01);
        if (type == 'C')    // Three quick hand slaps, then the room.
            nenv = (t < 0.03 ? exp(-fmod(t, 0.01)/0.003) : 0.0) + 0.5*exp(-std::max(0.0, t - 0.02)/0.08);
        out += s.noiseAmp*nf.run(noise())*nenv;
        st.add(start + i, out*vel, pan);
    }
}

// Wind over the sea for the dawn: two independent low-passed noises, gone by bar 7.
static void air(Stem &st)
{
    Biquad l, r;
    for (int i = 0; i < (int)(18.0*SR); i++)
    {
        double t = (double)i/SR;
        if ((i & 63) == 0) { double c = 500 + 350*sin(TWOPI*0.07*t); l.lowpass(c, 0.8); r.lowpass(c*1.1, 0.8); }
        double env = std::min(1.0, t/4.0)*std::min(1.0, std::max(0.0, (18.0 - t)/8.0));
        st.L[i] += (float)(l.run(noise())*env);
        st.R[i] += (float)(r.run(noise())*env);
    }
}

// --- Reverb (Freeverb tunings) ---

struct Comb
{
    std::vector<float> buf; size_t idx = 0; float store = 0, fb, damp;
    Comb(int n, float f, float d) : buf(n, 0.0f), fb(f), damp(d) {}
    float run(float x) { float y = buf[idx]; store = y*(1 - damp) + store*damp; buf[idx] = x + store*fb; if (++idx >= buf.size()) idx = 0; return y; }
};

struct Allpass
{
    std::vector<float> buf; size_t idx = 0;
    Allpass(int n) : buf(n, 0.0f) {}
    float run(float x) { float b = buf[idx]; buf[idx] = x + b*0.5f; if (++idx >= buf.size()) idx = 0; return b - x; }
};

static void reverb(const std::vector<float> &in, std::vector<float> &outL, std::vector<float> &outR)
{
    static const int combT[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
    static const int apT[4] = {556, 441, 341, 225};
    std::vector<Comb> cl, cr;
    std::vector<Allpass> al, ar;
    for (int k = 0; k < 8; k++) { cl.emplace_back(combT[k], 0.92f, 0.25f); cr.emplace_back(combT[k] + 23, 0.92f, 0.25f); }
    for (int k = 0; k < 4; k++) { al.emplace_back(apT[k]); ar.emplace_back(apT[k] + 23); }
    Biquad hp;
    hp.highpass(200, 0.7);
    int predelay = (int)(0.025*SR);
    for (int i = 0; i < TOTAL; i++)
    {
        float x = i >= predelay ? (float)hp.run(in[i - predelay])*0.015f : 0.0f;
        float l = 0, r = 0;
        for (int k = 0; k < 8; k++) { l += cl[k].run(x); r += cr[k].run(x); }
        for (int k = 0; k < 4; k++) { l = al[k].run(l); r = ar[k].run(r); }
        outL[i] = l;
        outR[i] = r;
    }
}

static double rms(const std::vector<float> &a, const std::vector<float> &b)
{
    double sum = 0;
    for (int i = 0; i < TOTAL; i++) sum += a[i]*a[i] + b[i]*b[i];
    return sqrt(sum/(2.0*TOTAL));
}

static void writeWav(const char *path, const std::vector<float> &L, const std::vector<float> &R)
{
    FILE *f = fopen(path, "wb");
    if (!f) { printf("Cannot write %s\n", path); exit(1); }
    uint32_t dataSize = (uint32_t)TOTAL*4, u32;
    uint16_t u16;
    fwrite("RIFF", 1, 4, f); u32 = 36 + dataSize; fwrite(&u32, 4, 1, f); fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f); u32 = 16; fwrite(&u32, 4, 1, f);
    u16 = 1; fwrite(&u16, 2, 1, f); u16 = 2; fwrite(&u16, 2, 1, f);        // PCM, stereo
    u32 = SR; fwrite(&u32, 4, 1, f); u32 = SR*4; fwrite(&u32, 4, 1, f);
    u16 = 4; fwrite(&u16, 2, 1, f); u16 = 16; fwrite(&u16, 2, 1, f);       // block align, bits
    fwrite("data", 1, 4, f); fwrite(&dataSize, 4, 1, f);
    for (int i = 0; i < TOTAL; i++)
    {
        int16_t s[2];
        for (int c = 0; c < 2; c++)
        {
            double v = (c ? R[i] : L[i])*32767.0 + (urand(0, 1) - urand(0, 1));    // TPDF dither.
            s[c] = (int16_t)std::max(-32768.0, std::min(32767.0, round(v)));
        }
        fwrite(s, 2, 2, f);
    }
    fclose(f);
}

int main(int argc, char *argv[])
{
    const char *path = argc > 1 ? argv[1] : "sounds/bunmei.wav";
    for (int b = 0; b < NBARS; b++) chords[b] = parseChord(chordNames[b]);

    Stem choirSt("choir", -14, 0.35), solo("solo", -15, 0.25), descant("descant", -19, 0.4);
    Stem kal("kalimba", -21, 0.3), pad("strings", -23, 0.3), bass("bass", -21, 0.05);
    Stem djembe("djembe", -21, 0.12), shaker("shaker", -30, 0.1), low("lowdrum", -18, 0.2);
    Stem claps("claps", -25, 0.25), wind("air", -34, 0.2);

    // Solo calls (a tenor) and the choir's answers.
    Voice soloV = {1.0, 0.0, 1.0, 0.0, 0.0, 5.3, 0.35, 0.04, 0.2, 0.04};
    const char *calls[3] = {
        "r:1 Ju:A4:.5 a:F#4:.5 li:A4:1 na:B4:.5 cho:A4:.5 | mo:F#4:1 za:D4:3",
        "r:1 Du:A4:.5 ni:B4:.5 a:D5:1 m:C#5:.5 pya:B4:.5 | i:A4:.5 na:B4:.5 a:A4:.5 m:F#4:.5 ka:F#4:2",
        "r:1 Ju:A4:.5 a:F#4:.5 li:A4:1 na:D5:.5 cho:C#5:.5 | mo:B4:1 za:A4:3",
    };
    const char *answers[3] = {
        "E:B4:1.5 e:A4:.5 ya:B4:2 | mwa:C#5:1 nga:A4:3",
        "Tu:D5:1 e:B4:.5 nde:B4:1.5 pa:A4:1 | mo:B4:1 ja:A4:3",
        "Sa:B4:1 fa:A4:.5 ri:G4:.5 ye:B4:1 tu:D5:1 | tu:C#5:2 Ee:E5:2",
    };
    for (int k = 0; k < 3; k++)
    {
        for (const Note &n : phrase(calls[k], 5 + 4*k, 0.9)) sing(solo, n, soloV);
        choir(choirSt, phrase(answers[k], 7 + 4*k, 0.75), 4, 0.06);
    }

    // Dawn hum, chorus, the chorus again a step higher, coda.
    const char *chorus =
        "Sa:D5:1 fa:D5:.5 ri:E5:.5 ya:D5:1 wa:B4:1 | na:A4:1.5 da:F#4:.5 mu:A4:2 | "
        "ju:G4:1 a:B4:1 li:E5:1 na:D5:1 | tu:C#5:1.5 o:B4:.5 ngo:C#5:1 za:E5:1 | "
        "Sa:D5:1 fa:D5:.5 ri:E5:.5 ya:F#5:1 wa:E5:1 | na:D5:1.5 da:A4:.5 mu:D5:2 | "
        "Ee:F#5:2 ya:E5:1 e:D5:1 | ya:C#5:2 a:E5:2";
    choir(choirSt, phrase("u:B4:4 | u:A4:4 | u:A4:4", 2, 0.45), 4, 0.8);
    choir(choirSt, phrase(chorus, 17, 0.95), 4, 0.06);
    choir(choirSt, phrase(chorus, 25, 1.1, 2), 4, 0.06);
    choir(choirSt, phrase("Sa:E5:1 fa:E5:.5 ri:F#5:.5 ye:G#5:2 | tu:E5:4", 33, 1.2), 4, 0.06);
    choir(choirSt, phrase("u:G#4:8", 35, 0.5), 4, 0.5);

    // Soprano descant over the climax.
    for (const Note &n : phrase("a:A5:4 | a:G#5:4 | a:A5:4 | a:B5:4 | a:C#6:4 | a:B5:4 | a:G#5:4 | a:B5:4", 25, 0.9))
        for (int k = 0; k < 2; k++)
            sing(descant, n, {1.2, urand(-0.2, 0.2), 1.0, urand(-6, 6), urand(0, 0.02), 5.5, 0.3, 0.3, 0.4, 0.03});

    // Kalimba ostinato on the chord tones, softer under the choruses, slowing to a stop at the end.
    static const int pattern[8] = {0, 2, 1, 2, 3, 2, 1, 2};
    for (int b = 1; b <= NBARS; b++)
    {
        Chord c = chords[b - 1];
        int base = lowestFrom(c.root, 62);
        int tones[4] = {base, lowestFrom(c.third, base), lowestFrom(c.fifth, base), base + 12};
        double vel = (b <= 16 || b >= 33) ? 0.8 : 0.35;
        if (b == 1) vel = 0.6;
        int steps = b == NBARS ? 4 : 8;
        for (int e = 0; e < steps; e++)
            kalimba(kal, (b - 1)*4 + e*0.5, tones[pattern[e]], vel*(e % 2 ? 0.75 : 1.0), e % 2 ? 0.3 : -0.3);
    }

    // Strings: notes held across bars while the chord keeps them.
    std::vector<int> prev;
    std::vector<double> startOf(128, 0.0);
    auto sectionCutoff = [](int b) { return b <= 4 ? 900.0 : b <= 16 ? 1300.0 : b <= 24 ? 2200.0 : b <= 32 ? 3000.0 : 1800.0; };
    auto sectionVel = [](int b) { return b <= 4 ? 0.6 : b <= 16 ? 0.7 : b <= 24 ? 0.9 : b <= 32 ? 1.0 : 0.8; };
    for (int b = 1; b <= NBARS + 1; b++)
    {
        std::vector<int> cur;
        if (b <= NBARS)
        {
            Chord c = chords[b - 1];
            int r = lowestFrom(c.root, 50);
            cur = {r, r + 7, lowestFrom(c.third, r + 12), r + 12};
        }
        for (int p : prev)
            if (std::find(cur.begin(), cur.end(), p) == cur.end())
            {
                int sb = (int)(startOf[p]/4) + 1;
                padNote(pad, startOf[p], (b - 1)*4.0, p, sectionVel(sb), sectionCutoff(sb));
            }
        for (int p : cur)
            if (std::find(prev.begin(), prev.end(), p) == prev.end()) startOf[p] = (b - 1)*4.0;
        prev = cur;
    }

    // Bass from bar 9, with a syncopated figure.
    for (int b = 9; b <= 34; b++)
    {
        Chord c = chords[b - 1];
        int root = lowestFrom(c.bass, 38);
        int fifth = c.bass == c.root ? root + 7 : root;
        double o = (b - 1)*4.0, vel = b >= 25 ? 1.0 : 0.85;
        if (b >= 33) { bassNote(bass, o, 4, root, vel); continue; }
        bassNote(bass, o, 1.5, root, vel);
        bassNote(bass, o + 1.5, 0.5, root, vel*0.8);
        bassNote(bass, o + 2.0, 1.5, fifth, vel*0.9);
        bassNote(bass, o + 3.5, 0.5, root + 12, vel*0.7);
    }

    // Percussion.
    const char *groove = "B..TS.T.B.TTS.T.";
    const char *fill   = "T.T.TTS.SSSSSSSS";
    for (int b = 9; b <= 32; b++)
    {
        const char *pat = b == 16 ? fill : groove;
        for (int s = 0; s < 16; s++)
        {
            if (pat[s] == '.') continue;
            double vel = (pat[s] == 'B' ? 1.0 : pat[s] == 'S' ? 0.9 : 0.8)*urand(0.9, 1.1);
            if (b == 16) vel *= 0.6 + 0.6*s/15.0;
            drum(djembe, pat[s], (b - 1)*4 + s*0.25, vel, 0.25);
        }
    }
    drum(djembe, 'B', 32*4, 1.2, 0.25);

    for (int b = 5; b <= 32; b++)
    {
        double level = b <= 8 ? 0.5 : b <= 16 ? 0.7 : 1.0;
        for (int s = 0; s < 16; s++)
            drum(shaker, 'K', (b - 1)*4 + s*0.25, level*(s % 2 ? 1.0 : 0.6)*(s % 4 == 2 ? 1.2 : 1.0)*urand(0.85, 1.1), -0.35);
    }

    drum(low, 'L', 15*4 + 3.0, 0.8, 0.0);
    drum(low, 'L', 15*4 + 3.5, 1.0, 0.0);
    for (int b = 17; b <= 32; b++)
    {
        drum(low, 'L', (b - 1)*4, 1.0, 0.0);
        if (b >= 25) drum(low, 'L', (b - 1)*4 + 2, 0.8, 0.0);
    }
    drum(low, 'L', 23*4 + 3.5, 0.9, 0.0);
    drum(low, 'L', 32*4, 1.4, 0.0);
    drum(low, 'L', 33*4, 0.9, 0.0);

    for (int b = 25; b <= 32; b++)
    {
        drum(claps, 'C', (b - 1)*4 + 1, 1.0, -0.1);
        drum(claps, 'C', (b - 1)*4 + 3, 1.0, 0.1);
    }

    air(wind);

    // Mix: level every stem by its RMS while it plays, then send part of it to the reverb.
    Stem *stems[] = {&choirSt, &solo, &descant, &kal, &pad, &bass, &djembe, &shaker, &low, &claps, &wind};
    std::vector<float> L(TOTAL, 0.0f), R(TOTAL, 0.0f), send(TOTAL, 0.0f), wl(TOTAL), wr(TOTAL);
    for (Stem *st : stems)
    {
        double sum = 0;
        long n = 0;
        for (int i = 0; i < TOTAL; i++)
            if (fabs(st->L[i]) + fabs(st->R[i]) > 2e-4) { sum += st->L[i]*st->L[i] + st->R[i]*st->R[i]; n += 2; }
        assert(n > 0);
        double scale = pow(10.0, st->levelDb/20.0)/sqrt(sum/n);
        for (int i = 0; i < TOTAL; i++)
        {
            L[i] += (float)(st->L[i]*scale);
            R[i] += (float)(st->R[i]*scale);
            send[i] += (float)((st->L[i] + st->R[i])*0.5*scale*st->send);
        }
        printf("%-8s level %5.1f dB, reverb send %.2f\n", st->name, st->levelDb, st->send);
    }

    reverb(send, wl, wr);
    double wetGain = 0.35*rms(L, R)/rms(wl, wr);
    for (int i = 0; i < TOTAL; i++) { L[i] += (float)(wl[i]*wetGain); R[i] += (float)(wr[i]*wetGain); }

    // Master: soft saturation, -1 dBFS peak, fade out the tail.
    double peak = 0;
    for (int i = 0; i < TOTAL; i++) peak = std::max(peak, (double)std::max(fabs(L[i]), fabs(R[i])));
    double drive = 1.4, outPeak = 0;
    for (int i = 0; i < TOTAL; i++)
    {
        L[i] = (float)(tanh(drive*L[i]/peak)/tanh(drive));
        R[i] = (float)(tanh(drive*R[i]/peak)/tanh(drive));
        double t = (double)i/SR, end = (double)TOTAL/SR;
        double fade = std::min(1.0, t/0.005)*std::min(1.0, (end - t)/4.0);
        L[i] *= (float)fade;
        R[i] *= (float)fade;
        outPeak = std::max(outPeak, (double)std::max(fabs(L[i]), fabs(R[i])));
    }
    double target = pow(10.0, -1.0/20.0)/outPeak;
    for (int i = 0; i < TOTAL; i++) { L[i] *= (float)target; R[i] *= (float)target; }

    writeWav(path, L, R);
    printf("Wrote %s: %.1f s, %d Hz stereo 16-bit\n", path, (double)TOTAL/SR, SR);
    return 0;
}
