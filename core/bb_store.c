/* SPDX-License-Identifier: GPL-3.0-only */
#include "bb_store.h"
#include "bb_patterns.h"
#include "bb_pattern_compact.h"
#include "bb_crc.h"
#if BB1
#include "bb_bassgen.h"
#endif
#include <string.h>

/* VIBE can keep a larger compact set. Fixed-size legacy images and FM-1
 * journals retain their original lengths, checksums and fallback behavior. */
#ifdef BB_STORE_HOST_LIMIT
#define BB_STORE_COMPACT_LIMIT BB_STORE_HOST_LIMIT
#else
#define BB_STORE_COMPACT_LIMIT BB_STORE_MAX
#endif
#define put32 bb_put32
#if BB1
#define BB1_COMPACT 1
#else
#define BB1_COMPACT 0
#endif
#define get32 bb_get32
/* the set's CRC covers everything but itself and the rest of the header after it */
static uint32_t checksum(const uint8_t *image, unsigned bytes) { return bb_crc32_but(image, bytes, 16, BB_STORE_HEAD); }

/* The wire stays eight bytes per pad even though live engine indices are sixteen bits. Steps remain four bytes.
 * Deliberately exclude lane padding and serialize the multi-byte pattern seed explicitly. */
_Static_assert(sizeof(bb_step)==4,"revise wire format when a step changes");
/* ---- the compact set (version 15, Build 121) ---- */
static int step_empty(const bb_step *s) { return !s->flags && !s->nudge && !s->cond && !s->lock; }
static int lock_used(const bb_pattern *p,unsigned i) { return p->lock_used[i>>3]>>(i&7u)&1u; }
/* what a step keeps beside its four bytes: its exact velocity, and (Build 124, the top bit) that it slides */
static unsigned beside(const bb_lane *l,unsigned s) { return (l->step[s].flags&BB_STEP_ON)?l->velocity[s]:0u; }
static unsigned velocities(const bb_inst *m)
{
    unsigned n=0;
    for (unsigned i=0;i<BB_LANES;i++) for (unsigned s=0;s<BB_STEPS;s++) n+=beside(&m->pattern.lane[i],s)!=0;
    return n;
}
static unsigned slides(const bb_inst *m)
{
    for (unsigned i=0;i<BB_LANES;i++) for (unsigned s=0;s<BB_STEPS;s++) if (bb_lane_slide(&m->pattern.lane[i],s)) return 1;
    return 0;
}
static unsigned follows(const bb_inst *m)
{
    unsigned n=0;
    for (unsigned i=0;i<BB_PADS;i++) n+=m->pad[i].follow_amount || m->pad[i].follow_to;   /* a destination chosen and no amount yet is kept too, as the LFO's is */
    return n;
}
/* Build 128: the set's other patterns (not the one being played: that is the body). How many places hold one; and
 * how many of them, from the first place on, fit after a body of `body` bytes. */
static unsigned others(const bb_inst *m)
{
    unsigned n=0;
    for (unsigned i=0;i<BB_PATTERNS;i++) n+=i!=m->pat_now && bb_bank_has(i);
    return n;
}
static unsigned others_fit(const bb_inst *m,unsigned body,unsigned *bytes)
{
    unsigned n=0, at=body+2u;
    for (unsigned i=0;i<BB_PATTERNS;i++) if (i!=m->pat_now && bb_bank_has(i)) {
        if (at+4u+bb_bank_bytes(i)>BB_STORE_COMPACT_LIMIT) break;
        at+=4u+bb_bank_bytes(i); n++;
    }
    if (bytes) *bytes=at-body;
    return n;
}
static unsigned own_size(const bb_inst *m);
/* Build 131: what a set's PUMP takes (0: it has none, and nothing is written for it) */
/* Build 132: the lanes of the pattern being played that have a Euclid figure; and whether the set has one anywhere
 * (another pattern's is inside its own image, 0xA5, which a build before 132 does not read: so the set says 20). */
static unsigned figures(const bb_inst *m)
{
    unsigned n=0;
    for (unsigned i=0;i<BB_LANES;i++) n+=m->pattern.euclid[i][BB_EUCLID_HITS]!=0;
    return n;
}
static unsigned figured(const bb_inst *m)
{
    if (figures(m)) return 1;
    for (unsigned i=0;i<BB_PATTERNS;i++) if (i!=m->pat_now && bb_bank_has(i) && bb_bank_data(i,0)[0]==BB_PATTERN_PACK_SPARSE_EUCLID) return 1;
    return 0;
}
/* High slots require a format an eight-slot instrument cannot silently reinterpret. */
static unsigned wide(const bb_inst *m)
{
    if (m->pat_now >= BB_PANEL_PATTERNS) return 1;
    for (unsigned i=BB_PANEL_PATTERNS;i<BB_PATTERNS;i++) if (bb_bank_has(i)) return 1;
    return 0;
}
/* what the figures take after the pump (0: the set has none, and nothing is written) */
static unsigned figures_size(const bb_inst *m) { return (figured(m)||wide(m)||m->swing_grid||m->usb_rec||m->glow!=3u?1u+4u*figures(m):0u)+(m->glow!=3u); }   /* (22: the eighths' swing brings the whole trailer) */
static unsigned pumps(const bb_inst *m)
{
    unsigned n=0;
    for (unsigned i=0;i<BB_PADS;i++) n+=m->pump_it[i]!=127u;
    return m->pump[0] || m->pump[1]!=64u || m->pump[2] || n || figured(m) || wide(m) || m->swing_grid || m->usb_rec || m->glow!=3u ? 4u+2u*n+figures_size(m) : 0u;   /* 20: the pump always, then the figures */
}
/* Keep the complete PUMP/figure trailer and slide bits even in dense sets.
 * Return UINT_MAX when the complete set cannot be represented safely. */
static unsigned pump_trim(const bb_inst *m)
{
    unsigned trailer=pumps(m);
    if (!trailer) return 0;
    unsigned need=own_size(m)+(follows(m)?0u:1u)+2u+trailer;
    if (need<=BB_STORE_COMPACT_LIMIT) return 0;
    unsigned omit=need-BB_STORE_COMPACT_LIMIT, available=0;
    for (unsigned i=0;i<BB_LANES;i++) for (unsigned s=0;s<BB_STEPS;s++) {
        unsigned v=beside(&m->pattern.lane[i],s);
        available+=v && !(v&BB_VEL_SLIDE);
    }
    return omit<=available?omit:~0u;
}
/* how many of the other patterns a save keeps (0: none, and the set is written as before); the body's length before them */
static unsigned kept(const bb_inst *m,unsigned *body)
{
    unsigned at=own_size(m)+(follows(m)?0u:1u)+pumps(m);         /* version 18: FOLLOW's count always; 19: the pump is written after the patterns, counted before them */
    if (body) *body=at;
    return others(m) && at<=BB_STORE_COMPACT_LIMIT?others_fit(m,at,0):0u;
}
unsigned bb_store_patterns_kept(const bb_inst *m,unsigned *all) { if (all) *all=others(m); return kept(m,0); }
unsigned bb_store_compact_size(const bb_inst *m)
{
    unsigned trim=pump_trim(m);
    if (trim==~0u) return 0;
    if (trim) return own_size(m)+(follows(m)?0u:1u)+2u+pumps(m)-trim;
    unsigned body, more;
    if (!kept(m,&body)) return pumps(m) && body+2u<=BB_STORE_COMPACT_LIMIT ? body+2u : own_size(m);   /* a pump and no other pattern: "none" takes two */
    others_fit(m,body,&more);
    return body+more;
}
static unsigned own_size(const bb_inst *m)
{
    unsigned n=BB_STORE_C_FIXED+(follows(m)?1u+3u*follows(m):0u);
    for (unsigned i=0;i<BB_LANES;i++) for (unsigned s=0;s<BB_STEPS;s++) {
        const bb_lane *l=&m->pattern.lane[i];
        if (!step_empty(&l->step[s])) n+=4u+(beside(l,s)!=0);
    }
    for (unsigned i=0;i<BB_LOCKS;i++) if (lock_used(&m->pattern,i)) n+=1u+BB_LOCK_PARAMS;
    return n;
}
int bb_store_exact(const bb_inst *m) { return !pump_trim(m) && ((!velocities(m) && !follows(m)) || (own_size(m)<=BB_STORE_COMPACT_LIMIT)); }
static unsigned pack_compact(const bb_inst *m,uint32_t count,uint8_t *image,unsigned size)
{
    memcpy(image,"BB27",4);
    const unsigned pats=kept(m,0);
    const unsigned pump=pumps(m), trim0=pump_trim(m);
    unsigned trim=trim0;
    put32(image+4,pump&&m->glow!=3u?BB_STORE_VERSION:pump&&m->usb_rec?BB_STORE_USBREC:pump&&m->swing_grid?BB_STORE_SWING8:wide(m)?BB_STORE_SLOTS:pump&&figured(m)?BB_STORE_EUCLID:pump?BB_STORE_PUMPS:pats?BB_STORE_PATTERNS:follows(m)?BB_STORE_FOLLOWS:slides(m)?BB_STORE_SLIDES:BB_STORE_COMPACT); put32(image+8,count); put32(image+12,size-BB_STORE_HEAD);
    uint8_t globals[BB_STORE_GLOBAL]={m->tempo,m->volume,m->polyphony,m->drive,m->punch,m->lfo_rate,
        m->lfo_shape,m->midi_notes_out,m->bars,m->env[0],m->env[1],m->env[2],m->env[3]};
    uint8_t *p=image+BB_STORE_HEAD;
    memcpy(p,globals,sizeof globals); p+=sizeof globals;
    for (unsigned i=0;i<BB_PADS;i++) {
        const bb_pad *pad=&m->pad[i];
        *p++=(uint8_t)pad->engine; *p++=pad->volume;
        memcpy(p,pad->param,sizeof pad->param); p+=sizeof pad->param;
        *p++=pad->lfo_amount; *p++=(uint8_t)((pad->lfo_to&7u)|((pad->engine&0x100u)?0x80u:0u));
    }
    *p++=m->kit; *p++=(uint8_t)m->groove; *p++=(uint8_t)(m->groove>>8);
    memcpy(p,m->fx[m->selected<BB_PADS?m->selected:0],BB_FX); p+=BB_FX;
    memcpy(p,m->fx_set,sizeof m->fx_set); p+=sizeof m->fx_set;
    memcpy(p,m->fx_more,sizeof m->fx_more); p+=sizeof m->fx_more;
    *p++=m->swing; *p++=m->quantize;
    for (unsigned i=0;i<BB_PADS;i++) { memcpy(p,m->pad[i].more,BB_MORE); p+=BB_MORE; }
    *p++=(uint8_t)m->pattern.seed; *p++=(uint8_t)(m->pattern.seed>>8);
    for (unsigned i=0;i<BB_LANES;i++) { const bb_lane *l=&m->pattern.lane[i]; *p++=l->length; *p++=l->rate; *p++=l->mute; }
    uint8_t *map=p; memset(map,0,BB_LANES*BB_STEPS/8); p+=BB_LANES*BB_STEPS/8;
    for (unsigned i=0;i<BB_LANES;i++) for (unsigned s=0;s<BB_STEPS;s++) {
        const bb_lane *l=&m->pattern.lane[i]; const bb_step *x=&l->step[s];
        if (step_empty(x)) continue;
        unsigned at=i*BB_STEPS+s, v=beside(l,s);
        if (trim && v && !(v&BB_VEL_SLIDE)) { v=0; trim--; }
        map[at>>3]|=(uint8_t)(1u<<(at&7u));
        *p++=x->flags; *p++=(uint8_t)((unsigned)(x->nudge+BB_NUDGE)|(v?0x80u:0u)); *p++=x->cond; *p++=x->lock;
        if (v) *p++=(uint8_t)v;
    }
    uint8_t *locks=p++; *locks=0;
    for (unsigned i=0;i<BB_LOCKS;i++) if (lock_used(&m->pattern,i)) { (*locks)++; *p++=(uint8_t)i; memcpy(p,m->pattern.lock[i],BB_LOCK_PARAMS); p+=BB_LOCK_PARAMS; }
    if (follows(m) || pats || pump) {                                     /* version 17: the sounds that FOLLOW (18: the count even if none) */
        *p++=(uint8_t)follows(m);
        for (unsigned i=0;i<BB_PADS;i++) if (m->pad[i].follow_amount || m->pad[i].follow_to) { *p++=(uint8_t)i; *p++=m->pad[i].follow_to; *p++=(uint8_t)(m->pad[i].follow_amount+64); }
    }
    if (pats || pump) {                                           /* version 18: the set's other patterns, as many as fit */
        unsigned keep=pats;
        *p++=m->pat_now; *p++=(uint8_t)keep;
        for (unsigned i=0;i<BB_PATTERNS && keep;i++) if (i!=m->pat_now && bb_bank_has(i)) {
            unsigned loop=0, len=bb_bank_bytes(i); const uint8_t *d=bb_bank_data(i,&loop);
            *p++=(uint8_t)i; *p++=(uint8_t)loop; *p++=(uint8_t)len; *p++=(uint8_t)(len>>8);
            memcpy(p,d,len); p+=len; keep--;
        }
    }
    if (pump) {                                                   /* version 19: PUMP, REAL, GOOD; the sounds with an IT of their own */
        memcpy(p,m->pump,3); p+=3;
        uint8_t *n=p++; *n=0;
        for (unsigned i=0;i<BB_PADS;i++) if (m->pump_it[i]!=127u) { (*n)++; *p++=(uint8_t)i; *p++=m->pump_it[i]; }
        if (m->swing_grid) *n|=0x80u;                               /* version 22: the top bit of the count: the eighths swing */
        if (figured(m) || wide(m) || m->swing_grid || m->usb_rec || m->glow!=3u) {                              /* version 20: the played pattern's figures: lane, hits, steps, turn */
            *p++=(uint8_t)figures(m);
            for (unsigned i=0;i<BB_LANES;i++) if (m->pattern.euclid[i][BB_EUCLID_HITS]) { *p++=(uint8_t)i; memcpy(p,m->pattern.euclid[i],BB_EUCLID); p+=BB_EUCLID; }
        }
        if (m->glow!=3u) *p++=(uint8_t)((m->glow&3u)|(m->usb_rec?4u:0u));   /* version 24: the unit's own byte */
    }
    if ((unsigned)(p-image)!=size) return 0;
    put32(image+16,checksum(image,size));
    return size;
}
/* A compact body, checked whole (m null) or taken (m an instrument just initialized). `bytes` is the body's length:
 * it must end exactly where the last of the steps' values ends. */
static int walk_compact(const uint8_t *p,unsigned bytes,unsigned engines,bb_inst *m,unsigned version)
{
    const int slide_ok=version>=BB_STORE_SLIDES;
    if (bytes<BB_STORE_C_FIXED-BB_STORE_HEAD) return 0;
    const uint8_t *end=p+bytes;
    if (p[0]<BB_TEMPO_MIN || p[0]>BB_TEMPO_MAX || !p[2] || p[2]>BB_PADS || p[6]>=BB_SHAPES || p[7]>1 || !p[8] || p[8]>BB_BARS) return 0;
    for (unsigned i=1;i<BB_STORE_GLOBAL;i++) if (p[i]>127) return 0;
    if (m) {
        m->tempo=p[0]; m->volume=p[1]; m->polyphony=p[2]; m->drive=p[3]; m->punch=p[4];
        m->lfo_rate=p[5]; m->lfo_shape=p[6]; m->midi_notes_out=p[7]; m->bars=m->want_bars=p[8]; m->loop=0;
        m->swing_grid=0; m->usb_rec=0; m->glow=3; m->pump[0]=0; m->pump[1]=64; m->pump[2]=0; memset(m->pump_it,127,sizeof m->pump_it);   /* a set without a pump has none */
        memcpy(m->env,p+9,sizeof m->env);
    }
    p+=BB_STORE_GLOBAL;
    for (unsigned i=0;i<BB_PADS;i++,p+=8) {
        unsigned engine=(unsigned)p[0]|((p[7]&0x80u)?0x100u:0u);
        if (engine>=engines || (p[7]&0x78u)) return 0;
        for (unsigned k=1;k<7;k++) if (p[k]>127) return 0;
        if (m) { bb_pad *pad=&m->pad[i]; pad->engine=(uint16_t)engine; pad->volume=p[1]; memcpy(pad->param,p+2,sizeof pad->param); pad->lfo_amount=p[6]; pad->lfo_to=(uint8_t)(p[7]&7u); }
    }
    const unsigned tail=BB_FX+BB_FX+BB_FXM+2+BB_PADS*BB_MORE;
    for (unsigned k=3;k<3+tail;k++) if (p[k]>127) return 0;       /* the effects, swing, QUANTIZE and MORE: 0..127 */
    if (m) {
        const uint8_t *q=p;
        m->kit=q[0]; m->groove=(uint16_t)(q[1]|(unsigned)q[2]<<8); q+=3;
        if (m->groove>bb_factory_count()) m->groove=0;
        for (unsigned i=0;i<BB_PADS;i++) memcpy(m->fx[i],q,BB_FX);
        q+=BB_FX;
        memcpy(m->fx_set,q,sizeof m->fx_set); q+=sizeof m->fx_set;
        memcpy(m->fx_more,q,sizeof m->fx_more); q+=sizeof m->fx_more;
        m->swing=*q++; m->quantize=*q++;
        for (unsigned i=0;i<BB_PADS;i++) { memcpy(m->pad[i].more,q,BB_MORE); q+=BB_MORE; }
    }
    p+=3+tail;
    if (m) m->pattern.seed=(uint16_t)(p[0]|p[1]<<8);
    p+=2;
    for (unsigned i=0;i<BB_LANES;i++,p+=3) {
        unsigned r=p[1];
        if (!p[0] || p[0]>BB_STEPS || p[2]>1 ||
            (r!=BB_RATE_X2 && r!=BB_RATE_TRIPLET && r!=BB_RATE_X1 && r!=BB_RATE_DOTTED && r!=BB_RATE_HALF)) return 0;
        if (m) { bb_lane *l=&m->pattern.lane[i]; l->length=p[0]; l->rate=p[1]; l->mute=p[2]; }
    }
    const uint8_t *map=p; p+=BB_LANES*BB_STEPS/8;
    /* the values in use come after the steps: find them first, so each step's place can be checked against them */
    const uint8_t *q=p;
    for (unsigned at=0;at<BB_LANES*BB_STEPS;at++) if (map[at>>3]>>(at&7u)&1u) {
        if (end-q<5) return 0;                                    /* four, and at least the count of values after */
        q+=4+((q[1]&0x80u)?1:0);
    }
    if (end-q<1) return 0;
    unsigned locks=q[0];
    if (locks>BB_LOCKS || (unsigned)(end-q)<1u+locks*(1u+BB_LOCK_PARAMS)) return 0;
    {                                                             /* version 17: after the values, the sounds that FOLLOW; before it, nothing */
        const uint8_t *f=q+1u+locks*(1u+BB_LOCK_PARAMS);
        if (version<BB_STORE_FOLLOWS) { if (f!=end) return 0; }
        else {
            if (end-f<1 || (!f[0] && version<BB_STORE_PATTERNS) || f[0]>BB_PADS || (unsigned)(end-f)<1u+3u*f[0] ||
                (version<BB_STORE_PATTERNS && (unsigned)(end-f)!=1u+3u*f[0])) return 0;
            for (unsigned k=0;k<f[0];k++) {
                const uint8_t *v=f+1+3*k;
                if (v[0]>=BB_PADS || (k && v[0]<=v[-3]) || v[1]>=BB_LFO_ALL || !v[2] || v[2]>127 || (v[2]==64 && !v[1])) return 0;
                if (m) { m->pad[v[0]].follow_to=v[1]; m->pad[v[0]].follow_amount=(int8_t)((int)v[2]-64); }
            }
            if (version>=BB_STORE_PATTERNS) {                     /* version 18: the set's other patterns */
                const uint8_t *g=f+1u+3u*f[0];
                unsigned slots=version>=BB_STORE_SLOTS?BB_PATTERNS:BB_PANEL_PATTERNS;
                if (end-g<2 || g[0]>=slots || (!g[1] && version<BB_STORE_PUMPS) || g[1]>=slots) return 0;
                unsigned count=g[1], now=g[0], last=0;
                if (m) m->pat_now=(uint8_t)now;
                g+=2;
                for (unsigned k=0;k<count;k++) {
                    if (end-g<4) return 0;
                    unsigned place=g[0], loop=g[1], len=(unsigned)g[2]|(unsigned)g[3]<<8;
                    if (place>=slots || place==now || (k && place<=last) || loop>BB_STEPS || (unsigned)(end-g)<4u+len) return 0;
                    if (m ? !bb_bank_put_bytes(place,g+4,len,loop) : !bb_bank_valid(g+4,len)) return 0;
                    last=place; g+=4u+len;
                }
                if (version>=BB_STORE_PUMPS) {                    /* version 19: the pump */
                    const int figs=version>=BB_STORE_EUCLID;
                    const unsigned its=version>=BB_STORE_SWING8?g[3]&0x7Fu:g[3];   /* version 22: the count's top bit is the eighths' swing, and is set (a set without it says 21 or less) */
                    if (end-g<4 || g[0]>127 || g[1]>127 || g[2]>127 || its>BB_PADS || (version==BB_STORE_SWING8 && !(g[3]&0x80u)) || (unsigned)(end-g)<4u+2u*its || (!figs && (unsigned)(end-g)!=4u+2u*its)) return 0;
                    for (unsigned k=0;k<its;k++) { const uint8_t *v=g+4+2*k; if (v[0]>=BB_PADS || (k && v[0]<=v[-2]) || v[1]>=127) return 0; }
                    if (m) { memcpy(m->pump,g,3); for (unsigned k=0;k<its;k++) m->pump_it[g[4+2*k]]=g[5+2*k]; m->swing_grid=(uint8_t)(version>=BB_STORE_SWING8 && g[3]>>7); m->usb_rec=(uint8_t)(version==BB_STORE_USBREC); }   /* 23: the recording kept; its swing bit may be clear */
                    g+=4u+2u*its;
                    if (figs) {                                   /* version 20: the played pattern's Euclid figures */
                        const unsigned unit=version>=BB_STORE_VERSION;   /* version 24: the unit's own byte, last */
                        if (end-g<1 || g[0]>BB_LANES || (unsigned)(end-g)!=1u+4u*g[0]+unit) return 0;
                        if (unit) { if (end[-1]>7u || (end[-1]&3u)==3u) return 0; if (m) { m->glow=(uint8_t)(end[-1]&3u); m->usb_rec=(uint8_t)(end[-1]>>2); } }
                        for (unsigned k=0;k<g[0];k++) {
                            const uint8_t *v=g+1+4*k;
                            if (v[0]>=BB_LANES || (k && v[0]<=v[-4]) || !v[1] || v[1]>16 || !v[2] || v[2]>16 || v[3]>=v[2]) return 0;
                            if (m) memcpy(m->pattern.euclid[v[0]],v+1,BB_EUCLID);
                        }
                        g=end;
                    }
                }
                if (g!=end) return 0;
            }
        }
    }
    uint8_t used[BB_LOCKS/8]={0};
    for (unsigned k=0,last=0;k<locks;k++) {
        const uint8_t *v=q+1+k*(1u+BB_LOCK_PARAMS);
        if (v[0]>=BB_LOCKS || (k && v[0]<=last)) return 0;      /* in order, each once */
        last=v[0]; used[v[0]>>3]|=(uint8_t)(1u<<(v[0]&7u));
        for (unsigned j=0;j<BB_LOCK_FX_LO;j++) if (v[1+j]>127 && v[1+j]!=BB_LOCK_KEEP) return 0;
        if (m) { memcpy(m->pattern.lock[v[0]],v+1,BB_LOCK_PARAMS); m->pattern.lock_used[v[0]>>3]|=(uint8_t)(1u<<(v[0]&7u)); }
    }
    for (unsigned at=0;at<BB_LANES*BB_STEPS;at++) if (map[at>>3]>>(at&7u)&1u) {
        unsigned n=p[1]&0x7Fu, lock=p[3], v=(p[1]&0x80u)?p[4]:0u;
        if (n>2u*BB_NUDGE || lock>BB_LOCKS || (lock && !(used[(lock-1)>>3]>>((lock-1)&7u)&1u)) ||
            (!p[0] && n==BB_NUDGE && !p[2] && !lock) ||
            ((p[1]&0x80u) && (!v || (v>127u && !slide_ok) || !(p[0]&BB_STEP_ON)))) return 0;
        if (m) {
            bb_lane *l=&m->pattern.lane[at/BB_STEPS];
            l->step[at%BB_STEPS]=(bb_step){.flags=p[0],.nudge=(int8_t)((int)n-BB_NUDGE),.cond=p[2],.lock=(uint8_t)lock};
            l->velocity[at%BB_STEPS]=(uint8_t)v;
        }
        p+=4+((p[1]&0x80u)?1:0);
    }
    return 1;
}

static uint32_t sum_of(uint32_t h, const void *p, unsigned n)
{
    const uint8_t *b = p;
    for (unsigned i = 0; i < n; i++) { h ^= b[i]; h *= 16777619u; }
    return h;
}
uint32_t bb_store_sum(const bb_inst *m)
{
    uint32_t h = 2166136261u;
#define SUM(x) h = sum_of(h, &m->x, sizeof m->x)
    SUM(pattern); SUM(pad); SUM(fx); SUM(fx_set); SUM(fx_more); SUM(env); SUM(pump); SUM(pump_it);
    SUM(groove); SUM(kit); SUM(glow); SUM(usb_rec); SUM(swing); SUM(swing_grid); SUM(quantize); SUM(volume); SUM(tempo);
    SUM(drive); SUM(punch); SUM(polyphony); SUM(midi_notes_out); SUM(loop); SUM(lfo_shape); SUM(lfo_rate);
    SUM(bars); SUM(want_bars); SUM(pat_now);
#if BB1
    /* Only the companion's kept fields: step/fire describe the current stretch, not a set edit. */
    SUM(second.on); SUM(second.accent); SUM(second.mute); SUM(second.kit);
    SUM(second.level); SUM(second.swing); SUM(second.muted);
    SUM(bass_shape); SUM(bass_scale); SUM(bass_busy); SUM(bass_roll);
#endif
#undef SUM
    for (unsigned i = 0; i < BB_PATTERNS; i++) if (bb_bank_has(i)) {
        unsigned loop = 0, len = bb_bank_bytes(i); const uint8_t *d = bb_bank_data(i, &loop);
        uint8_t tag[2] = {(uint8_t)i, (uint8_t)loop};
        h = sum_of(h, tag, sizeof tag); h = sum_of(h, d, len);
    }
    return (h ^ h >> 28) & 0x0FFFFFFFu;
}
unsigned bb_store_pack(const bb_inst *m, uint32_t count, uint8_t *image, unsigned room)
{
    if (room<BB_STORE_MAX) return 0;
    for (unsigned i=0;i<BB_PADS;i++)
        if (m->pad[i].engine>511u || m->pad[i].engine>=m->engines || m->pad[i].lfo_to>=BB_LFO_ALL || m->pad[i].follow_to>=BB_LFO_ALL ||
            m->pad[i].follow_amount<-63 || m->pad[i].follow_amount>63) return 0;
    unsigned version=BB_STORE_PLAIN;
    for (unsigned i=0;i<BB_LANES && version==BB_STORE_PLAIN;i++)
        for (unsigned s=0;s<BB_STEPS;s++) if (m->pattern.lane[i].step[s].flags&(BB_STEP_SOFT|BB_STEP_GHOST)) { version=BB_STORE_STRIKES; break; }
    for (unsigned i=0;i<BB_PADS;i++) if (m->pad[i].lfo_to>=BB_LFO_MORE) version=BB_STORE_MORES;   /* version 14: an LFO to a MORE */
    bb_inst_service((bb_inst *)m);                                           /* Build 128: the pattern just left is kept before the set is written */
    if (velocities(m) || follows(m) || others(m) || pumps(m) || BB1_COMPACT) {            /* version 15: some step has its exact velocity (BB1: always, to leave room after the set) */
        unsigned size=bb_store_compact_size(m);
        if (!size) return 0;
#ifdef BB_STORE_HOST_LIMIT
        if (size>room || size>BB_STORE_COMPACT_LIMIT || kept(m,0)!=others(m) || pump_trim(m)) return 0;
        return pack_compact(m,count,image,size);
#else
        if (size<=BB_STORE_MAX) return pack_compact(m,count,image,size);
#endif
    }                                                               /* too full for that: the old way, at the nearest strength */
    memcpy(image,"BB27",4);
    put32(image+4,version); put32(image+8,count); put32(image+12,BB_STORE_MAX-BB_STORE_HEAD);
    uint8_t globals[BB_STORE_GLOBAL]={m->tempo,m->volume,m->polyphony,m->drive,m->punch,m->lfo_rate,
        m->lfo_shape,m->midi_notes_out,m->bars,m->env[0],m->env[1],m->env[2],m->env[3]};
    uint8_t *p=image+BB_STORE_HEAD;
    memcpy(p,globals,sizeof globals); p+=sizeof globals;
    for (unsigned i=0;i<BB_PADS;i++) {
        const bb_pad *pad=&m->pad[i];
        *p++=(uint8_t)pad->engine; *p++=pad->volume;
        memcpy(p,pad->param,sizeof pad->param); p+=sizeof pad->param;
        *p++=pad->lfo_amount; *p++=(uint8_t)((pad->lfo_to&7u)|((pad->engine&0x100u)?0x80u:0u));
    }
    *p++=(uint8_t)m->pattern.seed; *p++=(uint8_t)(m->pattern.seed>>8);
    for (unsigned i=0;i<BB_LANES;i++) {
        const bb_lane *l=&m->pattern.lane[i];
        *p++=l->length; *p++=l->rate; *p++=l->mute;
        memcpy(p,l->step,sizeof l->step); p+=sizeof l->step;
    }
    memcpy(p,m->pattern.lock,sizeof m->pattern.lock); p+=sizeof m->pattern.lock;
    memcpy(p,m->pattern.lock_used,sizeof m->pattern.lock_used); p+=sizeof m->pattern.lock_used;
    *p++=m->kit; *p++=(uint8_t)m->groove;                          /* the low byte; the high byte is last (version 10) */
    memcpy(p,m->fx[m->selected<BB_PADS?m->selected:0],BB_FX); p+=BB_FX;   /* version 12: the Mix once (every sound has the same) */
    memcpy(p,m->fx_set,sizeof m->fx_set); p+=sizeof m->fx_set;
    memcpy(p,m->fx_more,sizeof m->fx_more); p+=sizeof m->fx_more;
    *p++=m->swing;
    *p++=(uint8_t)(m->groove>>8);
    *p++=m->quantize;                                               /* version 11 */
    for (unsigned i=0;i<BB_PADS;i++) { memcpy(p,m->pad[i].more,BB_MORE); p+=BB_MORE; }   /* version 12 */
    put32(image+16,checksum(image,BB_STORE_MAX));
    return BB_STORE_MAX;
}
int bb_store_check(const uint8_t *image,unsigned bytes,uint32_t *count)
{
    if (bytes<BB_STORE_HEAD || memcmp(image,"BB27",4)) return 0;
    if (get32(image+4)>=BB_STORE_COMPACT && get32(image+4)<=BB_STORE_VERSION) {   /* the compact set: as long as it says, within what a set may be */
        unsigned body=get32(image+12);
        if (body<BB_STORE_C_FIXED-BB_STORE_HEAD || body>BB_STORE_COMPACT_LIMIT-BB_STORE_HEAD || bytes<BB_STORE_HEAD+body ||
            get32(image+16)!=checksum(image,BB_STORE_HEAD+body)) return 0;
        if (count) *count=get32(image+8);
        return 1;
    }
    if (bytes<BB_STORE_V1) return 0;
    unsigned version=get32(image+4), size=version==1?BB_STORE_V1:version==2?BB_STORE_V2:version==3?BB_STORE_V3:version==4?BB_STORE_V4:version<10?BB_STORE_V9:version==10?BB_STORE_V10:version==11?BB_STORE_V11:BB_STORE_MAX;
    if (version<1 || version>BB_STORE_VERSION || bytes<size || get32(image+12)!=size-BB_STORE_HEAD ||
        get32(image+16)!=checksum(image,size)) return 0;
    if (count) *count=get32(image+8);
    return 1;
}
int bb_store_newer(const uint8_t *image,unsigned bytes,uint32_t *count)
{
    if (bytes<BB_STORE_HEAD || memcmp(image,"BB27",4) || get32(image+4)<=BB_STORE_VERSION || get32(image+4)>0xFFFFu) return 0;
    if (count) *count=get32(image+8);
    return 1;
}
static int valid_body(const uint8_t *p,unsigned engines,unsigned version)
{
    if (p[0]<BB_TEMPO_MIN || p[0]>BB_TEMPO_MAX || !p[2] || p[2]>BB_PADS ||
        p[6]>=BB_SHAPES || p[7]>1 || !p[8] || p[8]>BB_BARS) return 0;
    for (unsigned i=1;i<BB_STORE_GLOBAL;i++) if (p[i]>127) return 0;
    p+=BB_STORE_GLOBAL;
    for (unsigned i=0;i<BB_PADS;i++,p+=8) {
        unsigned engine=(unsigned)p[0] | ((version>=9 && (p[7]&0x80u))?0x100u:0u);
        if (engine>=engines || (version>=14 ? (p[7]&0x78u)!=0u : version>=9 ? (p[7]&0x7cu)!=0u : p[7]>=BB_LFO_TARGETS)) return 0;
        for (unsigned k=1;k<7;k++) if (p[k]>127) return 0;
    }
    p+=2;
    const uint8_t *locks=p+BB_LANES*(3+BB_STEPS*4);
    const uint8_t *used=locks+BB_LOCKS*BB_LOCK_PARAMS;
    for (unsigned k=0;k<BB_LOCKS*BB_LOCK_PARAMS;k++)                 /* from version 7 the last two of each six are two levels of four bits: any byte */
        if (locks[k]>127 && locks[k]!=BB_LOCK_KEEP && !(version>=7 && k%BB_LOCK_PARAMS>=BB_LOCK_FX_LO)) return 0;
    for (unsigned i=0;i<BB_LANES;i++) {
        unsigned r=p[1];
        if (!p[0] || p[0]>BB_STEPS || p[2]>1 ||
            (r!=BB_RATE_X2 && r!=BB_RATE_TRIPLET && r!=BB_RATE_X1 && r!=BB_RATE_DOTTED && r!=BB_RATE_HALF)) return 0;
        p+=3;
        for (unsigned s=0;s<BB_STEPS;s++,p+=4) {
            int nudge=(int8_t)p[1];
            unsigned lock=p[3];
            if (p[0]>(version>=13?255u:version>=11?63u:15u) || nudge < -BB_NUDGE || nudge>BB_NUDGE || lock>BB_LOCKS ||
                (lock && !(used[(lock-1)/8] & (1u<<((lock-1)%8))))) return 0;
        }
    }
    return 1;
}
int bb_store_unpack(bb_inst *m,const uint8_t *image,unsigned bytes)
{
    if (m->running || !bb_store_check(image,bytes,0)) return 0;
    const uint8_t *p=image+BB_STORE_HEAD;
    unsigned version=get32(image+4);
    if (version>=BB_STORE_COMPACT) {
        unsigned body=get32(image+12);
        if (!walk_compact(p,body,m->engines,0,version)) return 0;
        bb_inst_init(m,m->engines,0); bb_bank_clear();            /* Build 128: the set read brings its own patterns, or none */
        walk_compact(p,body,m->engines,m,version);
        if (m->pattern.lane[0].length%16u && (m->pattern.lane[0].length+15u)/16u==m->bars) m->loop=m->pattern.lane[0].length;
        bb_inst_fx_global(m,m->selected<BB_PADS?m->selected:7);
        bb_inst_lfo_tidy(m);
        return 1;
    }
    if (!valid_body(p,m->engines,version)) return 0;
    bb_inst_init(m,m->engines,0); bb_bank_clear();
    m->tempo=*p++; m->volume=*p++; m->polyphony=*p++; m->drive=*p++; m->punch=*p++;
    m->lfo_rate=*p++; m->lfo_shape=*p++; m->midi_notes_out=*p++; m->bars=m->want_bars=*p++; m->loop=0;
    memcpy(m->env,p,sizeof m->env); p+=sizeof m->env;
    for (unsigned i=0;i<BB_PADS;i++,p+=8) {
        bb_pad *pad=&m->pad[i];
        pad->engine=(uint16_t)((unsigned)p[0] | ((version>=9 && (p[7]&0x80u))?0x100u:0u));
        pad->volume=p[1]; memcpy(pad->param,p+2,sizeof pad->param);
        pad->lfo_amount=p[6]; pad->lfo_to=(uint8_t)(version>=14?(p[7]&7u):version>=9?(p[7]&3u):p[7]);
    }
    m->pattern.seed=(uint16_t)(p[0]|p[1]<<8); p+=2;
    for (unsigned i=0;i<BB_LANES;i++) {
        bb_lane *l=&m->pattern.lane[i];
        l->length=*p++; l->rate=*p++; l->mute=*p++;
        memcpy(l->step,p,sizeof l->step); p+=sizeof l->step;
    }
    /* Build 83: a set saved from a groove with its own loop (24 triplet steps: not whole bars) keeps it, so the bar
     * line does not stretch it to whole bars (core/bb_inst.c loop_len); whole bars otherwise */
    if (m->pattern.lane[0].length%16u && (m->pattern.lane[0].length+15u)/16u==m->bars) m->loop=m->pattern.lane[0].length;
    memcpy(m->pattern.lock,p,sizeof m->pattern.lock); p+=sizeof m->pattern.lock;
    memcpy(m->pattern.lock_used,p,sizeof m->pattern.lock_used); p+=sizeof m->pattern.lock_used;
    if (get32(image+4)>=2) {                     /* the kit and groove last called up; anything out of range is none */
        m->kit=(uint8_t)(version<7?bb_inst_kit_was(p[0]):p[0]);                             /* kept as written: the kit table may not be registered yet at start-up; PRESETS folds a number past the end */ m->groove=p[1];   /* the low byte: version 10 adds the high byte after the swing, and the whole is checked below */
        p+=2;
    }
    m->swing=0; m->quantize=127;
    if (get32(image+4)>=3) {                     /* the effects; a value out of range is brought into it */
        if (version>=12) { for (unsigned i=0;i<BB_PADS;i++) memcpy(m->fx[i],p,BB_FX); p+=BB_FX; }   /* the Mix once */
        else { memcpy(m->fx,p,sizeof m->fx); p+=sizeof m->fx; }
        memcpy(m->fx_set,p,sizeof m->fx_set); p+=sizeof m->fx_set;
        if (get32(image+4)<6) m->fx_set[BB_FXSET_TIME]=(uint8_t)bb_fx_time_of_division(m->fx_set[BB_FXSET_TIME]);
        if (get32(image+4)>=4) { memcpy(m->fx_more,p,sizeof m->fx_more); for (unsigned k=0;k<BB_FXM;k++) if (m->fx_more[k]>127) m->fx_more[k]=127; p+=sizeof m->fx_more; }
        m->swing=get32(image+4)>=5 && *p<=127?*p:0;
        if (version>=10) m->groove=(uint16_t)(m->groove|((unsigned)p[1]<<8));
        m->quantize=version>=11 && p[2]<=127?p[2]:127;               /* before version 11 every step was on the grid */
        if (version>=12) for (unsigned i=0;i<BB_PADS;i++) for (unsigned k=0;k<BB_MORE;k++) m->pad[i].more[k]=p[3+i*BB_MORE+k]>127?127:p[3+i*BB_MORE+k];   /* before 12: all at 64 (bb_inst_init) */
        for (unsigned i=0;i<BB_PADS;i++) for (unsigned k=0;k<BB_FX;k++) if (m->fx[i][k]>127) m->fx[i][k]=127;
        for (unsigned k=0;k<BB_FX;k++) if (m->fx_set[k]>127) m->fx_set[k]=127;
    }
    if (m->groove>bb_factory_count()) m->groove=0;   /* a groove this firmware does not have is none */
    if (version<8) {                             /* before Build 48: DECAY and RELEASE in their old numbers; effect amounts per sound */
        for (unsigned i=0;i<BB_PADS;i++) m->pad[i].param[BB_PARAM_DECAY]=bb_decay_was(m->pad[i].param[BB_PARAM_DECAY]);
        for (unsigned k=0;k<BB_LOCKS;k++) if (m->pattern.lock[k][BB_LOCK_DECAY]!=BB_LOCK_KEEP) m->pattern.lock[k][BB_LOCK_DECAY]=bb_decay_was(m->pattern.lock[k][BB_LOCK_DECAY]);
        m->env[BB_ENV_RELEASE]=bb_release_was(m->env[BB_ENV_RELEASE]);
        for (unsigned k=0;k<BB_LOCKS;k++) m->pattern.lock[k][BB_LOCK_FX_LO]=m->pattern.lock[k][BB_LOCK_FX_HI]=BB_LOCK_KEEP;      /* no step has effects of its own now */
    }
    bb_inst_fx_global(m,m->selected<BB_PADS?m->selected:7);                                                                     /* the effects are the whole machine's */
    bb_inst_lfo_tidy(m);
    return 1;
}

#if BB1
/* ---- BB1 3.0: what BB1 has that Big Beat has not, after the set ----
 * The set is Big Beat's, unchanged, and Big Beat reads it as it is (bytes after a set are not looked at). After it:
 *   "BB1S"  u16 the body's length  u16 1 (this form)  u32 the body's CRC
 *   body:   the bass's shape, scale, busy; flags (1: the main kit is a sampled machine, 2: the second machine has one)
 *           the main kit's machine, by the library's name (12); the second machine's (12)
 *           the second machine's level, swing, muted, its mutes (2)
 *           n, then n steps that are not empty: step, on (2), accent (2)
 * Machines go by name, not number: another library cannot put a different machine in their place. The moment's
 * state (which step fired) is never written. A rolled bass line is saved as its steps, like any line. */
/* Version 2 (build 27): the bass's own two sends, to the echo and to the spring. They are the Mix as it was last turned
 * by hand, which a kit does not change (a kit is the drums), so they are not the drums' Mix and were lost in a saved set:
 * a set read back, at power-on too, had the bass at the kit's Mix. Version 1 is no longer read (Joe, 18 December: old
 * BB1 saves do not matter). */
enum { BB1_HEAD = 12, BB1_FIXED = 4 + 12 + 12 + 5 + 1 + 2, BB1_VERSION = 2 };
unsigned bb_store_bb1_pack(const bb_inst *m, uint8_t *image, unsigned set_bytes, unsigned room, const char *main_name, const char *second_name)
{
    unsigned n = 0;
    for (unsigned s = 0; s < BB_STEPS; s++) n += m->second.on[s] != 0;
    unsigned body = BB1_FIXED + 5u * n;
    if (!set_bytes || set_bytes + BB1_HEAD + body > room) return set_bytes;
    uint8_t *h = image + set_bytes, *p = h + BB1_HEAD;
    memset(p, 0, body);
    p[0] = m->bass_shape; p[1] = m->bass_scale; p[2] = m->bass_busy;
    p[3] = (uint8_t)((main_name && main_name[0] ? 1u : 0u) | (second_name && second_name[0] ? 2u : 0u));
    if (main_name) for (unsigned i = 0; i < 11 && main_name[i]; i++) p[4 + i] = (uint8_t)main_name[i];
    if (second_name) for (unsigned i = 0; i < 11 && second_name[i]; i++) p[16 + i] = (uint8_t)second_name[i];
    p[28] = m->second.level; p[29] = m->second.swing; p[30] = m->second.muted; p[31] = (uint8_t)m->second.mute; p[32] = (uint8_t)(m->second.mute >> 8);
    p[33] = (uint8_t)n;
    p[34] = m->fx[BB_LANES - 1][BB_FX_DELAY]; p[35] = m->fx[BB_LANES - 1][BB_FX_SPRING];
    uint8_t *q = p + BB1_FIXED;
    for (unsigned s = 0; s < BB_STEPS; s++) if (m->second.on[s]) {
        *q++ = (uint8_t)s; *q++ = (uint8_t)m->second.on[s]; *q++ = (uint8_t)(m->second.on[s] >> 8);
        *q++ = (uint8_t)m->second.accent[s]; *q++ = (uint8_t)(m->second.accent[s] >> 8);
    }
    memcpy(h, "BB1S", 4); h[4] = (uint8_t)body; h[5] = (uint8_t)(body >> 8); h[6] = BB1_VERSION; h[7] = 0; put32(h + 8, bb_crc32(p, body));
    return set_bytes + BB1_HEAD + body;
}
static const uint8_t *bb1_body(const uint8_t *image, unsigned bytes, unsigned *total)
{
    if (!bb_store_check(image, bytes, 0)) return 0;
    unsigned set = BB_STORE_HEAD + get32(image + 12);
    if (bytes < set + BB1_HEAD + BB1_FIXED) return 0;
    const uint8_t *h = image + set, *p = h + BB1_HEAD;
    unsigned body = h[4] | (unsigned)h[5] << 8;
    if (memcmp(h, "BB1S", 4) || h[6] != BB1_VERSION || h[7] || body < BB1_FIXED || bytes < set + BB1_HEAD + body || get32(h + 8) != bb_crc32(p, body)) return 0;
    unsigned n = p[33];
    if (body != BB1_FIXED + 5u * n || n > BB_STEPS || p[0] >= BB_BASS_SHAPES || p[1] >= BB_BASS_SCALES || p[2] > 127u || p[28] > 127u || p[15] || p[27] || p[34] > 127u || p[35] > 127u) return 0;
    for (unsigned k = 0; k < n; k++) if (p[BB1_FIXED + 5u * k] >= BB_STEPS || (k && p[BB1_FIXED + 5u * k] <= p[BB1_FIXED + 5u * (k - 1u)])) return 0;
    if (total) *total = set + BB1_HEAD + body;
    return p;
}
int bb_store_bb1_check(const uint8_t *image, unsigned bytes)
{
    unsigned total;
    return bb1_body(image, bytes, &total) && total == bytes;
}
int bb_store_bb1_unpack(bb_inst *m, const uint8_t *image, unsigned bytes, char main_name[12], char second_name[12])
{
    main_name[0] = second_name[0] = 0;
    const uint8_t *p = bb1_body(image, bytes, 0);
    if (!p) return 0;
    unsigned n = p[33];
    m->bass_shape = p[0]; m->bass_scale = p[1]; m->bass_busy = p[2]; m->bass_roll = 0;
    if (p[3] & 1u) memcpy(main_name, p + 4, 12);
    if (p[3] & 2u) memcpy(second_name, p + 16, 12);
    memset(&m->second, 0, sizeof m->second);
    m->fx[BB_LANES - 1][BB_FX_DELAY] = p[34]; m->fx[BB_LANES - 1][BB_FX_SPRING] = p[35];
    m->second.level = p[28]; m->second.swing = p[29]; m->second.muted = (uint8_t)(p[30] != 0); m->second.mute = (uint16_t)(p[31] | (unsigned)p[32] << 8);
    for (unsigned k = 0; k < n; k++) {
        const uint8_t *q = p + BB1_FIXED + 5u * k;
        m->second.on[q[0]] = (uint16_t)(q[1] | (unsigned)q[2] << 8); m->second.accent[q[0]] = (uint16_t)(q[3] | (unsigned)q[4] << 8);
    }
    return 1;
}
#endif
