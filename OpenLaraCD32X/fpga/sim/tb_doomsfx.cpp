// tb_doomsfx.cpp - the core (rtl/doomsfx_core.sv) against the model (model/doomsfx.c), sample for sample.
// Usage: tb_doomsfx <SFXBANK.BIN> [seconds] [out.wav|-] [burst|x] [MUSnn.BIN] [low|stream]  (the bank: tools/make_sfxbank.py from the owner's SOUNDS.WAD; kit 3: a music file at word 0x100000, random MUSIC / MUSOFF / MUSVOL commands)
#include "Vdoomsfx_core.h"
#include "verilated.h"
#include <cstdio>
#include <cstdlib>
#include <vector>
extern "C" {
#include "../model/doomsfx.h"
}

static Vdoomsfx_core *t;
static std::vector<uint16_t> bank;
static std::vector<uint16_t> ring(0x40000, 0);
// the core's place in ring words since the last MUSIC, from SFXS_RING (the ring's word / 4, wrapping)
static long corew = 0; static uint16_t lastrp = 0;
static long fedbase_core(sfx_t *m, long) { uint16_t r = sfx_status(m, SFXS_RING); corew += (uint16_t)(r - lastrp) * 4L; lastrp = r; return corew; }       // kit 5: the SRAM chip, the music's stream
static uint64_t clocks;

static void clk1()
{
    t->clk = 0; t->eval();
    // the PSRAM: the word at r_addr while r_oe
    uint32_t wi = t->r_addr >> 1;
    t->rom1_do = (t->r_oe && wi < bank.size()) ? bank[wi] : 0xDEAD;
    t->sram_do = (t->s_oe && !t->s_busy) ? ring[t->s_addr & 0x3FFFF] : 0xBAD1;   // (the MCU has the chip: not the core's data)
    t->clk = 1; t->eval();
    clocks++;
}
static void cmd_read(uint8_t b)          // a console read of cart 0x3FFC00 + 2b: 140 ns up, 100 ns down
{
    t->addr = 0x3FFC00 + 2 * b; t->ce_lo_n = 0; t->oe_n = 0;
    for (int i = 0; i < 7; i++) clk1();
    t->oe_n = 1; t->ce_lo_n = 1;
    for (int i = 0; i < 5; i++) clk1();
}
static uint16_t status(int k)
{
    t->addr = 0x3FFE00 + 2 * k; t->ce_lo_n = 0; t->oe_n = 0;
    for (int i = 0; i < 7; i++) clk1();
    uint16_t q = t->area_rd ? t->q : 0xFFFF;
    t->oe_n = 1; t->ce_lo_n = 1;
    for (int i = 0; i < 5; i++) clk1();
    return q;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: tb_doomsfx SFXBANK.BIN [seconds] [out.wav]\n"); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    for (int c; (c = fgetc(f)) != EOF;) { int d = fgetc(f); bank.push_back((uint16_t)(c << 8 | d)); }
    fclose(f);
    // (kit 3) a music file at the chip's word 0x100000: argv[5]
    int low = 0;
    // (kit 5) argv[6] = stream: the file fed into the SRAM ring as the game would (pieces ahead of the core, the chip
    // busy for 330 samples a piece), MUSIC's flags bit 2; the file's samples again at each loop
    std::vector<uint16_t> sfile; bool stream = false;
    const bool more = getenv("MUSMORE") != nullptr;
    const int busy_n = getenv("BUSY") ? atoi(getenv("BUSY")) : 330;   // the samples the MCU has the chip, a piece (80: 1.8 ms)
    const bool starve = getenv("STARVE") != nullptr;      // more music commands
    if (argc > 5) {
        FILE *mf = fopen(argv[5], "rb");
        if (!mf) { perror(argv[5]); return 2; }
        // (kit 4) argv[6] = low: the file at the chip's start instead (no bank), MUSIC's flags bit 1
        if (argc > 6 && argv[6][0] == 's') {
            stream = true; low = 4;
            for (int c; (c = fgetc(mf)) != EOF;) { int d = fgetc(mf); sfile.push_back((uint16_t)(c << 8 | d)); }
        }
        else if (argc > 6 && argv[6][0] == 'l') { low = 2; bank.clear(); }
        else { if (bank.size() < 0x100000) bank.resize(0x100000, 0); bank.resize(0x100000); }
        for (int c; (c = fgetc(mf)) != EOF;) { int d = fgetc(mf); bank.push_back((uint16_t)(c << 8 | d)); }
        fclose(mf);
    }
    double secs = argc > 2 ? atof(argv[2]) : 2.0;
    FILE *wav = argc > 3 && argv[3][0] != '-' ? fopen(argv[3], "wb") : nullptr;
    const bool burst = argc > 4 && argv[4][0] == 'b';
    if (wav) { static char h[44] = {0}; fwrite(h, 1, 44, wav); }

    t = new Vdoomsfx_core;
    static sfx_t m; m.ring = ring.data(); sfx_reset(&m);
    // the feeder: fed = ring words written since the last MUSIC; the file's data words, round and round
    long fed = 0, fpos = 0, busy_left = 0, feeds = 0; uint32_t datw = 0; bool feeding = false;
    if (stream) { uint32_t len = (uint32_t)sfile[2] << 16 | sfile[3]; uint32_t per = (sfile[1] & 1) ? 2 : 4; if (sfile[1] & 4) per >>= 1; datw = (len + per - 1) / per; }
    t->rst = 1; t->tick = 0; t->ce_lo_n = 1; t->oe_n = 1; t->addr = 0;
    for (int i = 0; i < 10; i++) clk1();
    t->rst = 0;

    const int count = low ? 8 : bank[1];     // (low: no bank - the sounds asked for are not there)
    const int ticks = (int)(secs * 44100);
    uint32_t rng = 12345;
    auto rnd = [&](int n) { rng = rng * 1103515245u + 12345u; return (int)((rng >> 16) % n); };
    long bad = 0, played = 0, musics = 0;
    for (int k = 0; k < ticks; k++) {
        // the tick, then 1,133 clocks (50 MHz / 44,100); commands half way, as the model takes them between ticks
        if (stream) {
            if (busy_left > 0) busy_left--;
            // the game: when 16 KB of the ring are free behind the core, the next 8 KB piece (the chip busy meanwhile)
            if (feeding && busy_left == 0 && !(starve && k > 150000 && k < 200000)) {      // (STARVE: the game late for a second)
                long core = fedbase_core(&m, fed);
                if (fed - core < 0x40000 - 0x2000 - 0x1000) {
                    for (int i = 0; i < 0x1000; i++) {
                        uint16_t w;
                        if (fpos < 4) w = sfile[fpos];
                        else w = sfile[4 + ((fpos - 4) % datw)];
                        ring[(fed + i) & 0x3FFFF] = w; fpos++;
                    }
                    fed += 0x1000; busy_left = busy_n; feeds++;
                }
            }
            t->s_busy = busy_left > 0; m.ring_busy = busy_left > 0;
            for (int i = 0; i < 4; i++) clk1();
        }
        t->tick = 1; clk1(); t->tick = 0;
        int16_t ml, mr;
        sfx_tick(&m, bank.data(), (uint32_t)bank.size(), &ml, &mr);
        int used = 1;
        for (; used < 700; used++) clk1();
        if (burst && k % 4410 == 0) {               // (burst: six sounds started between two ticks)
            for (int v = 0; v < 6; v++) {
                uint8_t seq[8] = {(uint8_t)(0x80 | v), (uint8_t)(1 + rnd(count - 1)), 100, 100, 8, 0, 0, 60};
                for (int i = 0; i < 8; i++) { cmd_read(seq[i]); sfx_byte(&m, seq[i]); used += 12; }
            }
        } else if (stream && k == 100) {            // (stream) the music from the start, looping
            uint8_t seq[3] = {0xD0, 100, (uint8_t)(1 | low)};
            for (int i = 0; i < 3; i++) { cmd_read(seq[i]); sfx_byte(&m, seq[i]); used += 12; }
            musics++; fed = 0; fpos = 0; feeding = true; corew = 0; lastrp = 0;
        } else if (k % 2205 == 0) {                  // 20 times a second: something to do
            uint8_t seq[16]; int n = 0;
            int what = rnd(10), v = rnd(6);
            if (more && rnd(3) == 0) what = 8;
            if (what < 5) {
                seq[n++] = 0x80 | v; seq[n++] = 1 + rnd(count - 1); seq[n++] = rnd(128); seq[n++] = rnd(128);
                int p = 900 + rnd(250); seq[n++] = p >> 7; seq[n++] = p & 127; seq[n++] = rnd(3) ? 0 : rnd(100);
                seq[n++] = rnd(128); played++;
            } else if (what < 7) {
                seq[n++] = 0x90 | v; seq[n++] = rnd(128); seq[n++] = rnd(128); int p = 700 + rnd(700);
                seq[n++] = p >> 7; seq[n++] = p & 127; seq[n++] = rnd(128); seq[n++] = rnd(128);
            } else if (what == 7) seq[n++] = 0xA0 | v;
            else if (what == 8) {
                int m = rnd(4);
                if (more) m = 1 + rnd(3);
                if (m == 0) { seq[n++] = 0xB0; seq[n++] = rnd(128); seq[n++] = rnd(128); }
                else if (m == 1) { musics++; seq[n++] = 0xD0; seq[n++] = rnd(128); seq[n++] = rnd(2) | low;
                                   if (stream) { fed = 0; fpos = 0; feeding = true; corew = 0; lastrp = 0; } }
                else if (m == 2) { seq[n++] = 0xE0; }
                else { seq[n++] = 0xF0; seq[n++] = rnd(128); }
            }
            else { seq[n++] = rnd(2) ? 0xC0 : 0x86; seq[n++] = 0x05; }       // all off / a bad voice + a stray byte
            for (int i = 0; i < n; i++) { cmd_read(seq[i]); sfx_byte(&m, seq[i]); used += 12; }
        }
        for (; used < 1133; used++) clk1();
        if ((int16_t)t->snd_l != ml || (int16_t)t->snd_r != mr) {
            if (bad < 10) printf("tick %d: core %d %d, model %d %d\n", k, (int16_t)t->snd_l, (int16_t)t->snd_r, ml, mr);
            bad++;
        }
        if (wav) { int16_t s2[2] = {ml, mr}; fwrite(s2, 2, 2, wav); }
    }
    if (stream) printf("%ld pieces fed, %u samples held; ", feeds, sfx_status(&m, SFXS_HELD));
    for (int k = 0; k < SFXS_N; k++) {
        uint16_t c = status(k), mm = sfx_status(&m, k);
        if (k != SFXS_TICKS && c != mm) { printf("status %d: core %04x model %04x\n", k, c, mm); bad++; }
    }
    printf("%ld music starts; ", musics); printf("%d ticks, %ld sounds started, %ld samples different; status: cmds %u bad %u count %u\n",
           ticks, played, bad, status(SFXS_CMDS), status(SFXS_BAD), status(SFXS_COUNT));
    if (wav) {
        long n = ftell(wav) - 44; fseek(wav, 0, SEEK_SET);
        uint32_t riff = (uint32_t)(n + 36), fmt = 16, rate = 44100, br = 44100 * 4, dn = (uint32_t)n;
        uint16_t pcm = 1, ch = 2, al = 4, bits = 16;
        fwrite("RIFF", 1, 4, wav); fwrite(&riff, 4, 1, wav); fwrite("WAVEfmt ", 1, 8, wav); fwrite(&fmt, 4, 1, wav);
        fwrite(&pcm, 2, 1, wav); fwrite(&ch, 2, 1, wav); fwrite(&rate, 4, 1, wav); fwrite(&br, 4, 1, wav);
        fwrite(&al, 2, 1, wav); fwrite(&bits, 2, 1, wav); fwrite("data", 1, 4, wav); fwrite(&dn, 4, 1, wav);
        fclose(wav);
    }
    delete t;
    return bad ? 1 : 0;
}
