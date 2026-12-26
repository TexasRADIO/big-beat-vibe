/* SPDX-License-Identifier: GPL-3.0-only */
/* What a DAW sees of The Big Beat: every sound's four values and four effect amounts, the kit's envelope, LFO and
 * effects, and the mixer under the SDK's fixed names (mix_<n>_level, mix_<n>_mute, mix_select) so any controller's
 * faders work. Each is one byte of the instrument. A change from the DAW goes through the ring to the audio flow; a
 * change at the panel is told to the DAW from the draw. Included by main.c only. */
enum { P_BYTE, P_LEVEL, P_MUTE, P_SELECT };
typedef struct { uint8_t how, max; uint8_t *at; } param_at;
enum { PARAMS_MAX = 200 };
static vibe_param param_list[PARAMS_MAX]; static param_at param_of[PARAMS_MAX]; static const char *param_group[PARAMS_MAX];
static char param_ids[PARAMS_MAX][16], param_names[PARAMS_MAX][20], param_tabs[BB_SOUNDS][3][16];
static float param_told[PARAMS_MAX]; static uint8_t param_wait[PARAMS_MAX]; static int param_count;
static const char *const SHAPE_NAMES[4] = { "Triangle", "Square", "Ramp", "Random" };

static void join(char *to, int room, const char *a, const char *b)
{
    int i = 0;
    for (; *a && i < room - 1; a++) to[i++] = *a;
    for (; *b && i < room - 1; b++) to[i++] = *b;
    to[i] = 0;
}
static void param_add(const char *id, const char *name, const char *group, unsigned how, uint8_t *at, unsigned max, float def)
{
    int i = param_count;
    if (i >= PARAMS_MAX) return;
    join(param_ids[i], 16, id, ""); join(param_names[i], 20, name, "");
    param_list[i] = (vibe_param){ param_ids[i], param_names[i], how == P_SELECT ? 1.0f : 0.0f,
        how == P_BYTE ? (float)max : how == P_SELECT ? (float)BB_SOUNDS : 1.0f, def, "", how == P_MUTE ? 2 : how == P_SELECT ? BB_SOUNDS : 0, 0 };
    param_of[i] = (param_at){ (uint8_t)how, (uint8_t)max, at }; param_group[i] = group; param_count = i + 1;
}
static float param_now(int i)
{
    const param_at *p = &param_of[i];
    if (p->how == P_BYTE) return (float)*p->at;
    if (p->how == P_LEVEL) return (float)*p->at * (1.0f / 127.0f);
    if (p->how == P_MUTE) return *p->at ? 1.0f : 0.0f;
    { int s = bb_pad_sound(machine.selected); return (float)((s < 0 ? 0 : s) + 1); }
}
/* the audio flow: a value from the DAW */
static void param_take(int i, int v)
{
    const param_at *p = &param_of[i];
    if (i < 0 || i >= param_count) return;
    if (p->how == P_BYTE) *p->at = (uint8_t)(v < 0 ? 0 : v > p->max ? p->max : v);
    else if (p->how == P_LEVEL) *p->at = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
    else if (p->how == P_MUTE) *p->at = v != 0;
    else if (v >= 1 && v <= (int)BB_SOUNDS) bb_inst_select(&machine, bb_sound_pad((unsigned)v - 1));
}
static uint8_t layer_body[BB_SOUNDS],layer_wire[BB_SOUNDS],space_mix_level,space_decay,space_workers,early_level;
static void params_declare(void)
{
    static const char *const FOUR[4] = { "pitch", "decay", "tone", "random" }, *const FOUR_N[4] = { " Pitch", " Decay", " Tone", " Random" };
    static const char *const SEND[4] = { "delay", "spring", "dist", "phaser" }, *const SEND_N[4] = { " Delay", " Spring", " Dist", " Phaser" };
    static const char *const NUM[BB_SOUNDS] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11" };
    bb_inst *m = &machine; char id[16], name[20];
    param_count = 0;
    for (unsigned s = 0; s < BB_SOUNDS; s++) {
        unsigned pad = bb_sound_pad(s);
        join(param_tabs[s][0], 16, NUM[s], " \xC2\xB7 SOUND"); join(param_tabs[s][1], 16, NUM[s], " \xC2\xB7 SENDS");
        for (unsigned k = 0; k < 4; k++) {
            join(id, 16, "s", NUM[s]); join(id, 16, id, "_"); join(id, 16, id, FOUR[k]); join(name, 20, NUM[s], FOUR_N[k]);
            param_add(id, name, param_tabs[s][0], P_BYTE, &m->pad[pad].param[k], 127, k == 3 ? 0.0f : 64.0f);
        }
        for (unsigned k = 0; k < 4; k++) {
            join(id, 16, "s", NUM[s]); join(id, 16, id, "_"); join(id, 16, id, SEND[k]); join(name, 20, NUM[s], SEND_N[k]);
            param_add(id, name, param_tabs[s][1], P_BYTE, &m->fx[pad][k], 127, 0.0f);
        }
    }
    static const char *const ENV[4] = { "Attack", "Decay", "Random", "Release" }, *const ENV_ID[4] = { "env_attack", "env_decay", "env_random", "env_release" };
    for (unsigned k = 0; k < 4; k++) param_add(ENV_ID[k], ENV[k], "KIT \xC2\xB7 ENVELOPE", P_BYTE, &m->env[k], 127, 0.0f);
    param_add("lfo_rate", "LFO Rate", "KIT \xC2\xB7 LFO", P_BYTE, &m->lfo_rate, 127, 64.0f);
    param_add("lfo_shape", "LFO Shape", "KIT \xC2\xB7 LFO", P_BYTE, &m->lfo_shape, 3, 0.0f);
    param_list[param_count - 1].steps = 4; param_list[param_count - 1].choices = SHAPE_NAMES;
    param_add("swing", "Swing", "KIT \xC2\xB7 FEEL", P_BYTE, &m->swing, 127, 0.0f);
    param_add("drive", "Drive", "KIT \xC2\xB7 OUTPUT", P_BYTE, &m->drive, 127, 64.0f);
    param_add("punch", "Punch", "KIT \xC2\xB7 OUTPUT", P_BYTE, &m->punch, 127, 64.0f);
    param_add("volume", "Volume", "KIT \xC2\xB7 OUTPUT", P_BYTE, &m->volume, 127, 100.0f);
    static const struct { const char *id, *name, *group; uint8_t set, i; } FX[] = {
        { "delay_time", "Delay Time", "FX \xC2\xB7 DELAY", 1, BB_FX_DELAY }, { "delay_length", "Delay Feedback", "FX \xC2\xB7 DELAY", 1, BB_FX_SPRING },
        { "delay_age", "Delay Length", "FX \xC2\xB7 DELAY", 0, BB_FXM_DELAY_AGE },
        { "spring_size", "Spring Size", "FX \xC2\xB7 SPRING", 1, BB_FX_DIST }, { "spring_depth", "Spring Depth", "FX \xC2\xB7 SPRING", 0, BB_FXM_SPRING_DEPTH },
        { "spring_space", "Spring Space", "FX \xC2\xB7 SPRING", 0, BB_FXM_SPRING_SPACE },
        { "dist_clip", "Dist Clip", "FX \xC2\xB7 DISTORTION", 0, BB_FXM_DIST_CLIP }, { "dist_sat", "Dist Sat", "FX \xC2\xB7 DISTORTION", 0, BB_FXM_DIST_SAT },
        { "dist_age", "Dist Age", "FX \xC2\xB7 DISTORTION", 0, BB_FXM_DIST_AGE },
        { "phaser_rate", "Phaser Rate", "FX \xC2\xB7 PHASER", 1, BB_FX_PHASE }, { "phaser_depth", "Phaser Depth", "FX \xC2\xB7 PHASER", 0, BB_FXM_PHASE_DEPTH },
        { "phaser_fbk", "Phaser Feedback", "FX \xC2\xB7 PHASER", 0, BB_FXM_PHASE_FBK } };
    for (unsigned k = 0; k < sizeof FX / sizeof FX[0]; k++)
        param_add(FX[k].id, FX[k].name, FX[k].group, P_BYTE, FX[k].set ? &m->fx_set[FX[k].i] : &m->fx_more[FX[k].i], 127, 64.0f);
    static const char *const PUMP[3] = { "Pump", "Pump Real", "Pump Good" }, *const PUMP_ID[3] = { "pump", "pump_real", "pump_good" };
    for (unsigned k = 0; k < 3; k++) param_add(PUMP_ID[k], PUMP[k], "FX \xC2\xB7 PUMP", P_BYTE, &m->pump[k], 127, 0.0f);
    for (unsigned s = 0; s < BB_SOUNDS; s++) {              /* the mixer, last, under the SDK's fixed names */
        unsigned pad = bb_sound_pad(s);
        join(id, 16, "mix_", NUM[s]); join(id, 16, id, "_level"); join(name, 20, NUM[s], " Level");
        param_add(id, name, "MIX \xC2\xB7 LEVELS", P_LEVEL, &m->pad[pad].volume, 127, 0.8f);
        join(id, 16, "mix_", NUM[s]); join(id, 16, id, "_mute"); join(name, 20, NUM[s], " Mute");
        param_add(id, name, "MIX \xC2\xB7 MUTES", P_MUTE, &m->pattern.lane[pad].mute, 1, 0.0f);
    }
    param_add("mix_select", "Sound", "MIX \xC2\xB7 LEVELS", P_SELECT, 0, BB_SOUNDS, 1.0f);
    for (unsigned s=0;s<BB_SOUNDS;s++){
        join(param_tabs[s][2],16,NUM[s]," LAYERS");
        join(id,16,"body_",NUM[s]); join(name,20,NUM[s]," Body");
        param_add(id,name,param_tabs[s][2],P_BYTE,&layer_body[s],127,0);
        join(id,16,"wire_",NUM[s]); join(name,20,NUM[s]," Wire");
        param_add(id,name,param_tabs[s][2],P_BYTE,&layer_wire[s],127,0);
    }
    param_add("space_mix","Space mix","SPACE",P_BYTE,&space_mix_level,127,0);
    param_add("space_decay","Space tail","SPACE",P_BYTE,&space_decay,127,0);
    param_add("space_jobs","Space workers","SPACE",P_MUTE,&space_workers,1,0);
    param_add("early","Early room","SPACE",P_BYTE,&early_level,127,0);
    for (int i = 0; i < param_count; i++) param_told[i] = param_list[i].def = param_now(i);
    vibe_params(param_list, param_count); vibe_param_groups(param_group);
}
/* the control flow, once a frame: what the panel changed is told to the DAW */
static void params_tell(void)
{
    for (int i = 0; i < param_count; i++) {
        float v = param_now(i);
        if (param_wait[i]) { param_wait[i]--; continue; }  /* just set from outside: the audio flow may not have it yet */
        if (v != param_told[i]) { param_told[i] = v; vibe_param_set(i, v); }
    }
}
