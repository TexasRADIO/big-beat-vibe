/* SPDX-License-Identifier: GPL-3.0-only */
/* Big Beat: ONE drum synthesiser for the early machines. The analogue rhythm machines were built from the same
 * few circuits: a ringing resonator struck by a pulse (the bridged-T: kicks, toms, congas, snare bodies, claves,
 * rim), a bank of square-wave oscillators through band-pass filters (hats, cymbal, cowbell), filtered noise
 * (snares, clap, maracas) and simple decaying envelopes. This engine has those blocks once. A MACHINE VOICE is a
 * table of numbers (bb_circuit_patch) saying which blocks sound and how; an 808, a 909 or a CR-78 is a set of
 * tables, not new code. Numbers marked MEASURED come from reference/808; the rest are first settings to be
 * measured the same way. */
#ifndef BB_CIRCUIT_H
#define BB_CIRCUIT_H
#include <stdint.h>

enum { BB_CIRCUIT_VOICES = 27, BB_MACHINE_VOICES = 11, BB_CIRCUIT_KNOBS = 8, BB_CIRCUIT_PANEL = 4, BB_METAL = 6 };
/* What a knob moves. Knobs 0-3 are the machine's REAL PANEL. Knobs 4-7 are the EXPANDED page: controls the
 * circuit always had inside but the panel never offered, in the manner of the TR-1000's analogue voices
 * (TUNE and DECAY on every voice; the kick's pitch SWEEP and ATTACK; tom COLOR; clap SIZE and TAIL; cowbell
 * DETUNE). At 64 every knob leaves the measured machine untouched. */
enum { BB_K_NONE, BB_K_LEVEL, BB_K_TUNE, BB_K_DECAY, BB_K_TONE, BB_K_SNAPPY,
       BB_K_SWEEP,    /* how far above its settled pitch a struck resonator starts */
       BB_K_ATTACK,   /* the trigger click */
       BB_K_COLOR,    /* the noise beside a tom */
       BB_K_DETUNE,   /* the second resonator, or every other bank oscillator, against the first */
       BB_K_SIZE,     /* the spacing of a clap's strikes */
       BB_K_TAIL,     /* the clap's reverberant tail against its strikes */
       BB_K_SOFT,     /* how long the strike takes to land: above 1 a softer, rounder front (voices with a pulse only) */
       BB_K_FM,       /* how hard the second resonator bends the first (voices with fm only) */
       BB_K_DRIVE,    /* how far the voice is pushed into its own soft clip (voices with drive only) */
       BB_K_FORCE,    /* how hard the resonators are struck, with the level brought back: what is not straight in a voice
                         (its bend, its pull) does more on a hard hit and less on a soft one */
       BB_K_COUNT };
enum { BB_RES = 4 };                              /* struck resonators a voice may have */
enum { BB_NOISE_LOW, BB_NOISE_BAND, BB_NOISE_HIGH };

typedef struct { float hz, start_ratio, settle_ms, ring_ms, level; } bb_circuit_res;
typedef struct { uint8_t moves; float low, high; const char *label; } bb_circuit_panel_knob;

typedef struct {
    const char *name;
    /* up to four struck resonators: pitch it settles to, how far above that it starts and how fast it falls there,
     * ring time (ms to -40 dB), level. Four at the ratios of a drum skin or a bell make a struck body, not a beep. */
    const bb_circuit_res *res; uint8_t nres;      /* Build 147: nres of them (0..BB_RES), shared; never read past nres */
    /* Beyond the old machines, all 0 for them:
     *   pulse_ms  the strike lands over this long (a rounded pulse) instead of in one sample: a felt beater, not a click
     *   pull      a loud resonator runs sharp and falls to pitch as it dies, as a bridged-T does when driven
     *   fm        the second resonator bends the first one's pitch while it rings: knock, clang and zap from two sines
     *   quiet     resonators (bit n) that are struck but not heard: a modulator
     *   noise_rise_ms  the noise swells in over this long: a brush, not a strike */
    float pulse_ms, pull, fm, noise_rise_ms; uint8_t quiet;
    /* the oscillator bank: which of the machine's six squares, band-pass centre, high-pass, ring time, level */
    uint8_t metal; float metal_band_hz, metal_high_hz, metal_ring_ms, metal_level;
    /* noise: filter, its frequency, ring time, level; a clap strikes it `bursts` times `burst_ms` apart first */
    uint8_t noise_filter, bursts; float noise_hz, noise_ring_ms, noise_level, burst_ms;
    float click;                                  /* the trigger pulse heard directly */
    float bend;                                   /* the resonators' lopsidedness: adds the second harmonic the real circuit has */
    float tone_hz;                                /* one-pole low-pass on the voice at TONE's centre; 0 = none */
    float noise_tone_hz;                          /* Build 66: independent noise/wash output filter; 0 keeps the old shared filter path */
    float gain;
    float drive;                                  /* 0 = clean; above 1 the voice is pushed into a soft clip of its own */
    uint8_t choke;                                /* voices sharing a non-zero number cut each other (hats) */
    /* Build 47: other ways of making a sound, all 0 for every voice before it (so those are unchanged, sample for
     * sample). The audit of 25 November found 233 engines to be about 104 sounds, because each was a table for one
     * model. These are not tables:
     *   metal_ring    the six squares multiplied in pairs, not added: sum and difference tones, a denser clang
     *   wash_*        a second band of the noise with its own decay: a cymbal's shimmer and its wash apart
     *   grain_hz      the noise held between ticks of this clock: stepped, with a pitch of its own (TUNE moves it)
     *   rattle        the noise follows the first resonator's swing, as snare wires follow a head: 0 none, 1 wholly
     *   fold          the resonators pushed past full scale and folded back: harmonics that grow with the strike
     *   burst_jitter  a clap's bursts fall unevenly, by up to this part of the gap either way */
    uint8_t metal_ring; float wash_hz, wash_ring_ms, wash_level, grain_hz, rattle, fold, burst_jitter;
    /* Build 100, things shaken (after Perry Cook's PhISEM, as in STK's Shakers; Percolator 1.0): the noise is heard
     * only when beads collide, at random, `shake` beads' worth (SIZE moves it), each collision ringing noise_ring_ms;
     * the shaking itself dies over shake_ms (DECAY moves it). 0 for every voice before (those unchanged). */
    float shake, shake_ms;
    /* Build 107, exciter into body (Joe's Elixir audit, 4 December): the noise path, as struck, is fed into the
     * resonators as well as heard, `excite` of it a sample, each resonator by its level: a mallet or a hand (the noise's
     * band is its hardness, its ring its contact time) driving a body of modes, not an impulse ringing them. TONE moves
     * the band. 0 for every voice before (those unchanged, sample for sample). */
    float excite;
    /* Build 115, two more ways (the kit research's LFSR and WIRE), 0 for every voice before (those unchanged):
     *   lfsr      the held noise (grain_hz is its clock) is not white but a shift register's last bit, as in the sound
     *             chips of 1979 to 1985: 1 = fifteen bits (a hiss with a grain), 2 = its short loop of 93 (a buzzing tone
     *             at the clock over 93). No memory but the register.
     *   wire_*    a plucked string (Karplus and Strong, 1983): a line of the string's length, filled with noise by the
     *             strike, going round through a filter that takes off its top a little each time. wire_hz its pitch (TUNE
     *             moves it), wire_ring_ms how long it rings (DECAY), wire_damp how fast the top goes (0 none .. 1 most);
     *             TONE is how hard the pick is. The lines are few (BB_WIRES): a new pluck takes the one longest unstruck. */
    uint8_t lfsr; float wire_hz, wire_ring_ms, wire_damp;
    /* Build 138, two bodies joined (the 16 December audit's material percussion; after the idea of Crescent's coupled
     * resonators, none of its code): resonators 0 and 1 pull on each other, each by `couple` of where the other is, every
     * sample, so the strike on one passes into the other and back: two pitches where there was one, a beat between
     * them, and a ring that is not one straight fall when the second dies faster than the first. The FM knob moves it
     * (0 = two bodies apart). 0 for every voice before (those unchanged, sample for sample). */
    float couple;
    /* the real panel: what each of the four knobs does on this voice, and its range as a ratio either side.
     * Build 146: a pointer to BB_CIRCUIT_KNOBS of them, shared by the voices with the same panel; 0 = no knobs. */
    const bb_circuit_panel_knob *knob;
} bb_circuit_patch;

typedef struct {
    const char *name;
    float metal_hz[BB_METAL];                     /* the machine's oscillator bank */
    /* Build 145: a machine holds only the voices it has (up to BB_MACHINE_VOICES). Each used to hold
       eleven, and 104 of the 352 were empty: 37 K of the program was zeros. Never index past voices. */
    uint8_t voices;
    bb_circuit_patch voice[];
} bb_circuit_machine;

typedef struct {
    const bb_circuit_patch *patch;                /* 0 = nothing on this voice */
    const float *metal_hz;                        /* the oscillator bank its machine had */
    float gate, gate_k, rise, rise_step;          /* being cut off; coming in */
    float x[BB_RES], y[BB_RES], turn[BB_RES], settle[BB_RES], settle_k[BB_RES], ring_k[BB_RES];      /* resonators */
    float strike[BB_RES], fm, noise_in, noise_in_step;                 /* what each is still owed of its strike; the bend; the noise's swell */
    uint16_t pulse_left, pulse_len;
    float metal_env, metal_k, band_lo, band_bp, high_z, band_f, high_g; /* bank path */
    float res_back;                               /* brings the resonators back to level after a hard or soft strike */
    float drive, drive_back;                      /* this hit's push into its soft clip, and what brings it back to level */
    float mod_turn, mod_gain;                     /* moved while it rings (the LFO): pitch ratio and level, 1 = as struck */
    uint32_t metal_live[BB_METAL];                /* the bank's steps with that pitch ratio applied */
    uint32_t metal_phase[BB_METAL], metal_step[BB_METAL];               /* its own six squares, so TUNE can move them */
    float noise_env, noise_k, n_lo, n_bp, noise_f, noise_gain, burst_k, tail; /* noise path */
    float click_env, tone_z, tone_k, noise_tone_z, noise_tone_k, level, pan_l, pan_r;
    float w_lo, w_bp, wash_env, wash_k, wash_f, hold; uint32_t hold_phase, hold_step;      /* Build 47: the wash; the held noise */
    float fx_delay, fx_spring, fx_phase;           /* how much of this voice goes to each effect, 0..1 */
    float dist_env, dist_z2;                       /* the distortion's compressor: how loud it has lately been; what leaves it */
    float dist_mix, dist_z;                        /* how much of it goes through the distortion (0 = none); its low-pass */
    uint32_t burst_left, burst_gap, burst_count;
    float shake_energy, shake_k; uint32_t shake_p, shake_rng;
    float excite_z, excite;                       /* Build 107: last sample's struck noise, into the resonators; how much */   /* Build 100: the shaking left, its decay, a collision's chance, the dice */
    uint16_t lfsr;                                /* Build 115: the shift register */
    float couple;                                 /* Build 138: this hit's pull between resonators 0 and 1 */
    float *wire; uint16_t wire_len, wire_pos; float wire_g, wire_d, wire_z, wire_env;   /* Build 115: its line (0 = none or taken), and where it is in it */
    uint8_t knob[BB_CIRCUIT_KNOBS];               /* 0..127, 64 = the patch as written */
    uint8_t active;
} bb_circuit_voice;
enum { BB_WIRES = 4, BB_WIRE_LEN = 740 };          /* four strings at once; the longest is 59.6 Hz at 44.1 kHz. 11.8 KB */

typedef struct {
    const bb_circuit_machine *machine;
    bb_circuit_voice voice[BB_CIRCUIT_VOICES];
    uint32_t noise;
    float rate;
    float dist_squash, dist_let_go;                /* AGE also squashes (Build 56) */
    float dist_gain, dist_lop, dist_back, dist_k;  /* the distortion's three settings, the same for every voice: bb_circuit_dist */
    /* A 64-sample render workspace, owned by this instance rather than shared between circuits. This keeps the
     * audio ISR stack small and lets separate circuit instances render on separate cores without scratch races.
     * Rendering the same instance concurrently is still invalid: its voices and noise state are mutable. */
    float render_white_at[64], render_acc[64], render_acc_l[64], render_acc_r[64];
    float wire_line[BB_WIRES][BB_WIRE_LEN]; uint8_t wire_owner[BB_WIRES], wire_turn;   /* Build 115: the strings; whose each is (voice + 1); which to take next */
} bb_circuit;

enum { BB_GM_RIDE, BB_GM_CHINA, BB_GM_BELL, BB_GM_TAMB, BB_GM_SPLASH, BB_GM_PATCHES };
extern const bb_circuit_patch bb_gm_percussion[BB_GM_PATCHES];
extern const bb_circuit_machine bb_machine_808;
extern const bb_circuit_machine bb_machine_909;
extern const bb_circuit_machine bb_machine_rhythm_king;
extern const bb_circuit_machine bb_machine_cr, bb_machine_hex, bb_machine_future;
extern const bb_circuit_machine bb_machine_606, bb_machine_110, bb_machine_syn;
extern const bb_circuit_machine bb_machine_latin, bb_machine_wreck;
/* What a recording is played through, by the kind of drum it is: level, TONE's centre, the hats' shared choke. */
extern const bb_circuit_machine bb_machine_rhythmicon, bb_machine_sideman, bb_machine_minipops, bb_machine_ace, bb_machine_77, bb_machine_kr,
    bb_machine_space, bb_machine_claptrap, bb_machine_55, bb_machine_synsonics,
    bb_machine_66, bb_machine_synare, bb_machine_vl, bb_machine_88, bb_machine_mr10, bb_machine_kpr;
/* Open hats of two machines whose tables were full or already numbered when the recordings showed them to be sounds of
 * their own (Build 31). */
extern const bb_circuit_patch bb_patch_77_open_hat, bb_patch_66_open_hat;
extern const bb_circuit_patch bb_patch_808_snare_wire, bb_patch_808_clap_room;
extern const bb_circuit_patch bb_patch_shake[6];          /* Build 100: MARACA, CABASA, SEKERE, TAMBOURINE, SLEIGH, BAMBOO */
extern const bb_circuit_patch bb_patch_chip[6];           /* Build 115, shift-register noise: KICK, SNARE, HAT, OPEN, CRASH, TIN */
extern const bb_circuit_patch bb_patch_wire[5];           /* Build 115, plucked strings: THRUM, SNARL, PLUCK, TWANG, HARP */
extern const bb_circuit_patch bb_patch_twin[5];           /* Build 138, two bodies joined: SLIT, HEADS, TANK, PLATE, UDU */
extern const bb_circuit_patch bb_patch_body[6];           /* Build 107, exciter into body: HAND, FRAME, WOOD, BARS, BOWL, TABLA (engine names) */
extern const bb_circuit_patch bb_patch_808_rim_soft, bb_patch_808_cowbell_ring, bb_patch_808_low_skin, bb_patch_808_mid_skin;   /* Build 70 */
extern const bb_circuit_machine bb_machine_bell;         /* Build 44: Alexander Graham Bell's, to stand against NIKOLA */
extern const bb_circuit_machine bb_machine_nikola;       /* Build 44: Tesla's apparatus as the drum machine he never built */
extern const bb_circuit_machine bb_machine_bench;        /* Build 41: what stood on a workbench before there were drum circuits */
extern const bb_circuit_machine bb_machine_north;        /* Build 40: one oscillator moved while it sounds, one band of noise, a drive */
extern const bb_circuit_machine bb_machine_big_beat;     /* not a copy of anything: the same circuits, pushed */

void bb_circuit_init(bb_circuit *c, const bb_circuit_machine *machine, float sample_rate);
/* 0..127. A knob is read when the drum is struck, so a turn is heard on the next hit (and a per-step lock holds for its hit). */
void bb_circuit_knob(bb_circuit *c, unsigned voice, unsigned knob, unsigned value);
void bb_circuit_hit(bb_circuit *c, unsigned voice, float velocity);                  /* accent = 1.0 */
/* Any voice can hold any machine's sound. */
void bb_circuit_assign(bb_circuit *c, unsigned voice, const bb_circuit_patch *patch, const float *metal_hz);
/* A hit with every ratio given by the caller (k[BB_K_...], 1.0 = the patch as written) instead of the panel knobs.
 * rise_ms brings the sound in over that time (0 = at once). */
void bb_circuit_hit_with(bb_circuit *c, unsigned voice, float velocity, const float k[BB_K_COUNT], float rise_ms);
/* Lets a voice go over fade_ms (0 = at once): a stolen or choked sound. */
void bb_circuit_cut(bb_circuit *c, unsigned voice, float fade_ms);
/* Moves a voice while it rings: pitch as a ratio, level as a gain. The next hit starts from 1, 1 again. */
void bb_circuit_mod(bb_circuit *c, unsigned voice, float pitch_ratio, float gain);
int bb_circuit_sounding(const bb_circuit *c, unsigned voice);
/* Where a voice sits, 0 left .. 64 centre .. 127 right. Heard from its next sample. */
void bb_circuit_pan(bb_circuit *c, unsigned voice, unsigned pan);
/* Adds `frames` of mono sound to out. */
void bb_circuit_render(bb_circuit *c, float *out, unsigned frames);
/* Adds `frames` to a stereo pair, each voice at its pan (centre is -3 dB a side). */
void bb_circuit_render_stereo(bb_circuit *c, float *left, float *right, unsigned frames);
/* The distortion each voice has of its own, set for all of them at once (0..1 each):
 *   clip  how hard it is driven into the curve     sat  how lopsided the curve is (the octave it adds)
 *   age   how much top is lost afterwards, as through a worn-out speaker
 * How much of a voice goes through it is that voice's mix (bb_circuit_fx). */
void bb_circuit_dist(bb_circuit *c, float clip, float sat, float age);
/* The effects. A voice's amounts, 0..1: delay and spring are sends (the voice is still heard dry); dist is the
 * voice's own distortion; phase moves that share of the voice out of the dry pair and into the phaser's pair.
 * They hold until changed, across hits. */
void bb_circuit_fx(bb_circuit *c, unsigned voice, float delay, float spring, float dist, float phase);
typedef struct { float *phase_l, *phase_r, *delay, *spring; } bb_circuit_bus;
/* As bb_circuit_render_stereo, and adds each voice's share to the four effect inputs as well. */
#ifdef BB_STEMS
/* The stems bench build (board/build.py --stems): where each voice's own sound is also added, one channel, for this
 * call's frames; 0 for none. The sum the instrument plays is made in the same order and is the same to the bit. */
extern float *bb_circuit_stem[BB_CIRCUIT_VOICES];
#endif
void bb_circuit_render_buses(bb_circuit *c, float *left, float *right, const bb_circuit_bus *bus, unsigned frames);
/* The one soft clip: x(27+x^2)/(27+9x^2), straight near 0 and 1 at 3 (the caller keeps x within +-3). It was
 * written out in five places until 7 December 2026 (the firmware audit). */
static inline float bb_soft(float x) { return x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }
#endif

