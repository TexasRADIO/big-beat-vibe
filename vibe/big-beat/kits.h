/* SPDX-License-Identifier: GPL-3.0-only */
/* The VIBE's own: sampled kits from outside. A folder named "Big Beat Kits" on the card, a USB stick or the
 * plugin's media folder holds one folder a kit; a kit folder holds WAV files, one a drum, each named with its
 * track: BD SD RS HC CH OH LT MT HT CC RC ("K01 BD RhythmAce.wav"). Choosing a kit reads each file into its
 * sound's sampler slot (sampler.h), where it is played, tuned, shortened, trimmed, sent to the effects and kept
 * exactly as a recording made on the unit is. A drum the kit has no file for is the synthesised drum again.
 * A WAV dropped on a pad goes into that pad's sound the same way. No audio is in the firmware.
 * The control flow alone reads; the audio flow takes a finished sound in one piece (Q_TAKE). Included by main.c. */
enum { KIT_LIST = 600, KIT_NAME = 40, KIT_FILE = 1 << 20, KIT_ROWS = 7 };
static const char *const KIT_TRACK[BB_SOUNDS] = { "BD", "SD", "RS", "HC", "CH", "OH", "LT", "MT", "HT", "CC", "RC" };
static const char KIT_HOME[] = "Big Beat Kits";
static char kit_root[VIBE_MEDIA_PATH], kit_name[KIT_LIST][KIT_NAME], kit_loaded[KIT_NAME], kit_job_path[BB_SOUNDS][VIBE_MEDIA_PATH];
static int kit_count, kit_at, kit_listed, kit_skip, kit_state, kit_wait;   /* state: 0 not looked, 1 looking for the folder, 2 listing, 3 ready, 4 no media here */
static int kit_loading, kit_job, kit_jobs, kit_done, kit_bad, kit_want = -1;
static uint8_t kit_job_sound[BB_SOUNDS];
static uint32_t kit_got, kit_ticket, kit_keep, kit_clear_pending;
enum { KIT_READING, KIT_DECODED, KIT_QUEUED, KIT_TARGET };
static int kit_phase;
/* the firmware stands alone: its own few string helpers */
static size_t k_len(const char *a) { size_t n = 0; while (a[n]) n++; return n; }
static char *k_cpy(char *to, const char *a) { char *t = to; while ((*t++ = *a++) != 0) { } return to; }
static char *k_cat(char *to, const char *a) { k_cpy(to + k_len(to), a); return to; }
static char *k_chr(char *a, char c) { for (; *a; a++) if (*a == c) return a; return 0; }
static const char *k_rchr(const char *a, char c) { const char *at = 0; for (; *a; a++) if (*a == c) at = a; return at; }
static int k_eq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static uint8_t kit_file[KIT_FILE];
static int16_t kit_pcm[SMP_MAX];
static uint32_t kit_pcm_len, kit_pcm_rate;
static _Atomic unsigned kit_taken, kit_applied;
/* Control only. A slow card must never undo a newer take or explicit erase. */
static uint32_t kit_versions[BB_SOUNDS];

/* the audio flow: a finished sound into its slot, whole. A recording in progress on that slot keeps it. */
static void kit_take(unsigned s, uint32_t expected)
{
    if (kit_slot_unchanged(s, expected) && kit_pcm_len && kit_pcm_len <= SMP_MAX) {
        smp_version[s]++;
        layer_reset(s);
        smp_v[s].on = 0; smp_len[s] = 0;
        memcpy(smp[s], kit_pcm, kit_pcm_len * sizeof(int16_t));
        trim_lo[s] = trim_hi[s] = 0; smp_rate[s] = kit_pcm_rate; smp_len[s] = kit_pcm_len;
        /* as recorded: its own pitch and its whole length. What the drum beneath had is kept for its return. */
        bb_pad *p = &machine.pad[bb_sound_pad(s)];
        uint32_t id = kit_drum_id(p);
        if ((kit_was[s] >> 14) != id)
            kit_was[s] = (id << 14) | ((uint32_t)p->param[BB_PARAM_DECAY] << 7) | p->param[BB_PARAM_PITCH];
        p->param[BB_PARAM_PITCH] = 64; p->param[BB_PARAM_DECAY] = 127;
        smp_version[s]++;   /* publish PCM and the settings it temporarily replaced together */
        kit_applied = 1;
    } else kit_applied = 0;
    kit_taken++;
}
/* the audio flow: a kit's sound let go, the drum beneath as it was */
static void kit_gone(unsigned s)
{
    if (s >= BB_SOUNDS) return;
    bb_pad *p = &machine.pad[bb_sound_pad(s)];
    uint32_t prior = kit_was[s];
    kit_was[s] = 0;
    if ((prior >> 14) != kit_drum_id(p)) return;
    p->param[BB_PARAM_PITCH] = prior & 127u;
    p->param[BB_PARAM_DECAY] = (prior >> 7) & 127u;
}
static int kit_same(char a, char b) { return (a >= 'a' && a <= 'z' ? a - 32 : a) == (b >= 'a' && b <= 'z' ? b - 32 : b); }
static int kit_alnum(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
/* the sound a file is for: its track, as a word of its own in the name; -1 none */
static int kit_track_of(const char *name)
{
    for (const char *p = name; *p; p++) {
        if (p != name && kit_alnum(p[-1])) continue;
        for (unsigned s = 0; s < BB_SOUNDS; s++)
            if (kit_same(p[0], KIT_TRACK[s][0]) && kit_same(p[1], KIT_TRACK[s][1]) && !kit_alnum(p[2])) return (int)s;
    }
    return -1;
}
static int kit_is_wav(const char *name)
{
    size_t n = k_len(name);
    return n > 4 && name[n - 4] == '.' && kit_same(name[n - 3], 'W') && kit_same(name[n - 2], 'A') && kit_same(name[n - 1], 'V');
}
/* K2 before K10: numbers inside names by their value */
static int kit_before(const char *a, const char *b)
{
    for (;;) {
        if (*a >= '0' && *a <= '9' && *b >= '0' && *b <= '9') {
            unsigned long x = 0, y = 0;
            while (*a >= '0' && *a <= '9') x = x * 10 + (unsigned long)(*a++ - '0');
            while (*b >= '0' && *b <= '9') y = y * 10 + (unsigned long)(*b++ - '0');
            if (x != y) return x < y;
            continue;
        }
        if (!*a || !*b || !kit_same(*a, *b)) return *b && (!*a || (*a | 32) < (*b | 32));
        a++; b++;
    }
}
static uint32_t kit_u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
/* a WAV's bytes into kit_pcm: one channel (the channels' mean), 16 bits, at its own rate, at most two seconds.
 * 1: a sound is ready; 0: not a WAV this reads (PCM 8, 16, 24 or 32 bits, or 32-bit float) */
static int kit_decode(const uint8_t *f, uint32_t n)
{
    if (n < 44 || memcmp(f, "RIFF", 4) || memcmp(f + 8, "WAVE", 4)) return 0;
    uint32_t at = 12, form = 0, chans = 0, hz = 0, bits = 0, data = 0, bytes = 0;
    while (at + 8 <= n) {
        uint32_t size = kit_u32(f + at + 4);
        if (!memcmp(f + at, "fmt ", 4) && size >= 16 && at + 24 <= n) {
            form = f[at + 8] | (uint32_t)f[at + 9] << 8; chans = f[at + 10] | (uint32_t)f[at + 11] << 8; hz = kit_u32(f + at + 12); bits = f[at + 22] | (uint32_t)f[at + 23] << 8;
            if (form == 0xFFFEu && size >= 40 && at + 34 <= n) form = f[at + 32] | (uint32_t)f[at + 33] << 8;
        } else if (!memcmp(f + at, "data", 4)) {
            data = at + 8;
            /* Only the deliberate import cap can shorten the data chunk.
             * A short file or an interrupted read must not replace a pad. */
            if (size > n - data && n < KIT_FILE) return 0;
            bytes = size > n - data ? n - data : size;
            break;
        }
        if (size > n - at - 8) break;
        at += 8 + size + (size & 1u);
    }
    uint32_t wide = bits / 8u;
    if (!data || !chans || chans > 8 || hz < 8000u || hz > 384000u || !(form == 1u || (form == 3u && bits == 32u)) || !(bits == 8u || bits == 16u || bits == 24u || bits == 32u)) return 0;
    uint32_t frames = bytes / (wide * chans), whole = frames;
    if (!frames) return 0;
    if (frames > SMP_MAX) frames = SMP_MAX;
    for (uint32_t i = 0; i < frames; i++) {
        float sum = 0;
        for (uint32_t c = 0; c < chans; c++) {
            const uint8_t *p = f + data + (i * chans + c) * wide;
            if (form == 3u) { float x; memcpy(&x, p, 4); sum += x == x ? x : 0.0f; }
            else if (bits == 8u) sum += ((float)p[0] - 128.0f) * (1.0f / 128.0f);
            else if (bits == 16u) sum += (float)(int16_t)(p[0] | p[1] << 8) * (1.0f / 32768.0f);
            else if (bits == 24u) sum += (float)((int32_t)((uint32_t)p[0] << 8 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 24) >> 8) * (1.0f / 8388608.0f);
            else sum += (float)(int32_t)kit_u32(p) * (1.0f / 2147483648.0f);
        }
        sum *= 32767.0f / (float)chans;
        kit_pcm[i] = (int16_t)(sum > 32767.0f ? 32767.0f : sum < -32767.0f ? -32767.0f : sum);
    }
    if (whole > frames) for (uint32_t i = 0; i < 2048u && i < frames; i++) kit_pcm[frames - 1u - i] = (int16_t)((int)kit_pcm[frames - 1u - i] * (int)i / 2048);   /* a longer sound is let go, not cut */
    kit_pcm_len = frames; kit_pcm_rate = hz;
    return 1;
}
static void kit_join(char *out, const char *a, const char *b) { size_t n = k_len(a); if (n + k_len(b) + 2 > VIBE_MEDIA_PATH) { out[0] = 0; return; } memcpy(out, a, n); out[n] = '/'; k_cpy(out + n + 1, b); }
/* the menu opened on kits: look again (a stick may have come or gone) */
/* A card can arrive while Kits is open. Keep the current job's paths until it finishes. */
static int kit_refresh, kit_source_at;
/* Loose files from the roots of folders the player mounts with SDK media.
 * Keep full paths separate from short labels. Never treat one file as a kit. */
static int wav_page, wav_used, wav_limit, wav_add;
static uint16_t wav_at[KIT_LIST];
static char wav_paths[32768];
/* The stock web host delivers loose files into firmware storage without
 * a pad number. Offer them explicitly before mounted folders. No auto-load.
 * Reuse the idle decoder scratch only when opening the WAV picker. */
static int wav_stored;
static void wav_project_list(void)
{
    char *names=(char *)kit_file;
    int n=vibe_store_list(names,sizeof wav_paths-1);
    if(n<=0 || (unsigned)n>=sizeof wav_paths)return;
    names[n]=0;
    for(char *entry=names;*entry;){
        char *end=k_chr(entry,'\n');
        if(!end)break;
        *end=0;
        if(kit_is_wav(entry)){
            char path[VIBE_MEDIA_PATH];
            kit_join(path,"Project",entry);
            unsigned bytes=(unsigned)k_len(path)+1;
            if(!*path || kit_count>=KIT_LIST || wav_used+bytes>sizeof wav_paths){
                wav_limit=1;break;
            }
            wav_at[kit_count++]=(uint16_t)wav_used;
            k_cpy(wav_paths+wav_used,path);wav_used+=(int)bytes;
        }
        entry=end+1;
    }
    wav_stored=kit_count;
}
static void kits_look(void)
{
    kit_refresh = 1;
    if (kit_loading) return;
    kit_refresh = kit_source_at = 0;
    wav_used = wav_limit = 0;
    if (wav_page) { kit_at=0; kit_bad=0; }
    kit_state = 1; kit_count = kit_listed = kit_skip = 0; kit_root[0] = 0; kit_wait = 0;
    wav_stored=0;
    if(wav_page)wav_project_list();
}
/* The host can reject metadata independently of the sample files. Keep
 * only the current name pending, and retry immediately on explicit SAVE. */
static unsigned kit_name_wait;
static void kit_name_save(void)
{
    int failed = kit_loaded[0]
        ? vibe_store_write("kit-name", kit_loaded, (int)k_len(kit_loaded) + 1)
        : (vibe_store_delete("kit-name") != 0 && vibe_store_size("kit-name") >= 0);
    kit_name_wait = failed ? 90u : 0u;
}
static void kits_choose(int i)
{
    if (kit_loading) return;
    if (wav_page) {
        if (i < 0) { if(wav_add>0)wav_add=vibe_media_add(1);else kits_look(); return; }
        if (kit_state!=3 || i>=kit_count || kit_refresh) return;
        /* Resolve on the audio queue after earlier drum choices, before later ones. */
        wav_target=0;
        if(!put(Q_WAV_TARGET,0,0)){kit_bad=1;kit_done=0;return;}
        kit_phase=KIT_TARGET;
        k_cpy(kit_job_path[0],wav_paths+wav_at[i]);
        kit_loading=i<wav_stored?3:2; kit_jobs=1; kit_want=-1;
        kit_job=kit_done=kit_bad=kit_wait=0; kit_got=0;
        return;
    }
    if (i < 0) {                                           /* the synthesised kit again: every sample let go */
        if (!put(Q_SYNTH,0,0)) return;
        kit_loaded[0] = 0; kit_name_save(); return;
    }
    if (i < kit_count) {
        for (unsigned s = 0; s < BB_SOUNDS; s++) kit_versions[s] = smp_version[s];
        kit_want = i; kit_loading = 1; kit_jobs = kit_job = kit_done = kit_bad = 0; kit_got = 0; kit_wait = 0;
    }
}
/* The SDK reports the total waiting, not a delta. Keep the fallback
 * drum at notification time even when another WAV owns the decoder.
 * Consume one entry per host file, including skipped pads and non-WAVs. */
enum { DROP_SLOTS=64 };
static unsigned drop_first, drop_count;
static uint8_t drop_drum[DROP_SLOTS];
/* A pad or filename may reveal the destination only at dequeue.
 * Remember how many files precede each drum's newest recording/erase.
 * A later notification extends the queue without extending that cutoff. */
static uint32_t drop_edit[BB_SOUNDS];
static unsigned drop_stale[BB_SOUNDS];
static void drops_sync(void)
{
    for(unsigned s=0;s<BB_SOUNDS;s++){
        uint32_t v=smp_edit[s];
        if(drop_edit[s]!=v || !drop_count){
            drop_edit[s]=v;
            drop_stale[s]=drop_count;
        }
    }
}
static void kits_dropped(float waiting)
{
    if(!(waiting>drop_count && waiting<=65535))return;
    unsigned drum=menu_target(), n=(unsigned)waiting;
    drops_sync();
    for(unsigned i=drop_count;i<n && i<DROP_SLOTS;i++){
        unsigned slot=(drop_first+i)%DROP_SLOTS;
        drop_drum[slot]=(uint8_t)drum;
    }
    drop_count=n;
}
/* The SDK registration call can already return a queued drop. Schedule it
 * exactly as on a draw, leaving media reads on the control path. */
static void kits_accept_drop(void)
{
    int pad = -1;
    char *path = kit_job_path[0];
    int taken=vibe_media_dropped(path,VIBE_MEDIA_PATH,&pad,0,0);
    /* Polling can see a file before its event. An empty host FIFO
     * invalidates any outstanding count from a late notification. */
    if(!taken)drop_count=0;
    if(taken!=1)return;
    int fallback=-1;
    unsigned stale=0;
    /* Capture the ordinary audio-side guards before checking for edits.
     * A newer take after the check will still fail kit_slot_unchanged. */
    for(unsigned i=0;i<BB_SOUNDS;i++)kit_versions[i]=smp_version[i];
    drops_sync();
    if(drop_count){
        for(unsigned i=0;i<BB_SOUNDS;i++)if(drop_stale[i]){
            stale|=1u<<i;
            drop_stale[i]--;
        }
        fallback=drop_drum[drop_first];
        /* An unnamed overflow file has no trustworthy destination. */
        drop_drum[drop_first]=BB_SOUNDS;
        drop_first=(drop_first+1)%DROP_SLOTS;
        drop_count--;
    }
    if(!kit_is_wav(path))return;
    /* The plugin advances a batch through all 16 pads. An unused pad is
     * never a window drop (-1) and must not replace another drum. */
    if (pad >= (int)BB_SOUNDS || pad < -1) return;
    const char *base = k_rchr(path, '/');
    int s = pad >= 0 ? pad : kit_track_of(base ? base + 1 : path);
    if(s<0 && fallback>=0){
        if(fallback>=BB_SOUNDS){kit_bad=1;kit_done=0;return;}
        s=fallback;
    }else{
        if(s<0)s=menu_target();  /* startup or polling without notification */
    }
    if(stale>>s&1u){kit_bad=1;kit_done=0;return;}
    kit_job_sound[0]=(uint8_t)s;
    kit_jobs = 1; kit_job = kit_done = kit_bad = 0;
    kit_got = 0; kit_loading = 2; kit_want = -1;
}
static void kit_submit(void)
{
    unsigned s = kit_job_sound[kit_job];
    kit_ticket = kit_taken;
    kit_phase = put(Q_TAKE, (int)s, (int32_t)kit_versions[s]) ? KIT_QUEUED : KIT_DECODED;
}
/* one step of the reading, a draw: nothing here waits */
static void kits_turn(void)
{
    if (kit_name_wait && !--kit_name_wait) kit_name_save();
    static char page[4096], sources[1024], path[VIBE_MEDIA_PATH];
    if (kit_refresh && !kit_loading) kits_look();
    if (kit_wait > 0) { kit_wait--; return; }
    if (!kit_loading) kits_accept_drop();
    if (kit_state == 1) {                                  /* which source holds the folder */
        int n = vibe_media_sources(sources, sizeof sources - 1);
        if (n < 0) { kit_state = wav_stored?3:4; kit_listed=1; return; }
        sources[n > 0 ? n : 0] = 0;
        int k = 0; char *line = sources;
        for (; *line; k++) {
            char *tab = k_chr(line, '\t'), *end = k_chr(line, '\n');
            if (!tab || !end) break;
            if (k == kit_source_at) {
                if (wav_page) {
                    *tab=0;
                    int got=vibe_media_list(line,kit_skip,page,sizeof page-1);
                    if (got==VIBE_MEDIA_PENDING) { kit_wait=1; return; }
                    if (got<=0) { kit_skip=0; kit_source_at++; return; }
                    page[got]=0;
                    for (char *item=page; *item;) {
                        char *next=k_chr(item,'\n'); if (!next) { kit_skip=0; kit_source_at++; break; }
                        *next=0; kit_skip++;
                        const char *name=k_rchr(item,'\t');
                        if (*item=='f' && name && kit_is_wav(name+1)) {
                            kit_join(path,line,name+1);
                            unsigned bytes=(unsigned)k_len(path)+1;
                            if (!*path || kit_count>=KIT_LIST || wav_used+bytes>sizeof wav_paths) {
                                wav_limit=1; kit_state=3; kit_listed=1; return;
                            }
                            wav_at[kit_count++]=(uint16_t)wav_used;
                            k_cpy(wav_paths+wav_used,path); wav_used+=(int)bytes;
                        }
                        item=next+1;
                    }
                    return;
                }
                *tab = 0; kit_join(path, line, KIT_HOME); *tab = '\t';
                int is = vibe_media_stat(path, 0, 0);
                if (is == VIBE_MEDIA_PENDING) { kit_wait = 2; return; }
                if (is == 2) { k_cpy(kit_root, path); kit_state = 2; kit_source_at = 0; return; }
                kit_source_at++; return;
            }
            line = end + 1;
        }
        kit_listed = 1; kit_at = kit_source_at = 0; kit_state = 3;                      /* looked everywhere: none (the list stays empty) */
        return;
    }
    if (kit_state == 2) {
        int n = vibe_media_list(kit_root, kit_skip, page, sizeof page - 1);
        if (n == VIBE_MEDIA_PENDING) { kit_wait = 2; return; }
        if (n <= 0) {                                      /* all of it: in order */
            for (int i = 1; i < kit_count; i++) {
                char one[KIT_NAME]; memcpy(one, kit_name[i], KIT_NAME); int j = i;
                for (; j > 0 && kit_before(one, kit_name[j - 1]); j--) memcpy(kit_name[j], kit_name[j - 1], KIT_NAME);
                memcpy(kit_name[j], one, KIT_NAME);
            }
            kit_listed = 1; kit_state = 3;
            if (kit_at > kit_count) kit_at = kit_count;
            return;
        }
        page[n] = 0;
        for (char *line = page; *line; ) {
            char *end = k_chr(line, '\n'); if (!end) break;
            *end = 0; kit_skip++;
            if (line[0] == 'd' && line[1] == '\t' && kit_count < KIT_LIST) {
                const char *name = k_rchr(line, '\t') + 1;
                if (k_len(name) < KIT_NAME) k_cpy(kit_name[kit_count++], name);
            }
            line = end + 1;
        }
        return;
    }
    if (!kit_loading) return;
    if (kit_loading == 1 && !kit_jobs && kit_want >= 0) {  /* the kit's files, each to its sound */
        kit_join(path, kit_root, kit_name[kit_want]);
        int n = vibe_media_list(path, 0, page, sizeof page - 1);
        if (n == VIBE_MEDIA_PENDING) { kit_wait = 2; return; }
        if (n <= 0) { kit_loading = 0; kit_bad = 1; return; }
        page[n] = 0; unsigned have = 0;
        for (char *line = page; *line; ) {
            char *end = k_chr(line, '\n'); if (!end) break;
            *end = 0;
            const char *name = k_rchr(line, '\t');
            if (line[0] == 'f' && name && kit_is_wav(name + 1)) {
                int s = kit_track_of(name + 1);
                if (s >= 0 && !(have >> s & 1u) && kit_jobs < (int)BB_SOUNDS) {
                    char folder[VIBE_MEDIA_PATH]; kit_join(folder, kit_root, kit_name[kit_want]); kit_join(kit_job_path[kit_jobs], folder, name + 1);
                    if (kit_job_path[kit_jobs][0]) { kit_job_sound[kit_jobs++] = (uint8_t)s; have |= 1u << s; }
                }
            }
            line = end + 1;
        }
        if (!kit_jobs) { kit_loading = 0; kit_bad = 1; return; }
        kit_keep = have;
        kit_job = 0; kit_got = 0;
        return;
    }
    /* Keep version-checked clears in order even under automation pressure. */
    while (kit_clear_pending) {
        unsigned s=__builtin_ctz(kit_clear_pending);
        if (!put(Q_KIT_CLEAR,(int)s,(int32_t)kit_versions[s])) return;
        kit_clear_pending &= ~(1u << s);
    }
    if (kit_job < kit_jobs) {
        if (kit_phase==KIT_TARGET) {
            int target=wav_target;
            if (!target) return;
            kit_phase=KIT_READING;
            if (target<0) { kit_bad=1; kit_loading=kit_jobs=0; return; }
            kit_job_sound[0]=(uint8_t)(target-1);
            kit_versions[target-1]=wav_version;
        }
        const char *file = kit_job_path[kit_job];
        /* The audio callback can be suspended while the UI keeps drawing.
         * Never recycle the one PCM buffer until the consumer acknowledges it. */
        if (kit_phase == KIT_DECODED) { kit_submit(); return; }
        if (kit_phase == KIT_QUEUED) {
            if (kit_taken == kit_ticket) return;
            if (!kit_applied) { kit_done--; kit_bad++; }
            else if (kit_loading == 1 && kit_done == 1) {
                /* Only clear the old kit after audio accepts a replacement. A broken
                 * folder or a card pulled during the first read must cost no takes.
                 * Keep a slot that refused a take because it was recording. */
                for (unsigned s = 0; s < BB_SOUNDS; s++)
                    if (!(kit_keep >> s & 1u) && smp_len[s]) kit_clear_pending |= 1u << s;
            }
            kit_phase = KIT_READING; kit_job++; kit_got = 0; return;
        }
        int bytes=(int)(KIT_FILE - kit_got > 262144u ? 262144u : KIT_FILE - kit_got);
        int n = kit_loading==3
            ? vibe_store_read_at(file+sizeof("Project/")-1,kit_got,kit_file+kit_got,bytes)
            : vibe_media_read(file,kit_got,kit_file+kit_got,bytes);
        if (n == VIBE_MEDIA_PENDING) { kit_wait = 1; return; }
        if (n > 0 && (kit_got += (uint32_t)n) < KIT_FILE) return;          /* more to come */
        if (n >= 0 && kit_got && kit_decode(kit_file, kit_got)) {
            kit_done++; kit_submit();
        } else {
            if (kit_loading == 1) {
                unsigned s = kit_job_sound[kit_job];
                kit_keep &= ~(1u << s);
                if (kit_done) kit_clear_pending |= 1u << s;
            }
            kit_bad++; kit_job++; kit_got = 0;
        }
        return;
    }
    if (kit_loading == 1 && kit_done) {
        k_cpy(kit_loaded, kit_name[kit_want]);
        kit_name_save();
    }
    kit_loading = 0; kit_jobs = 0;
}
static void kits_start(void)
{
    int n = vibe_store_read("kit-name", kit_loaded, KIT_NAME - 1);
    kit_loaded[n > 0 ? n : 0] = 0;
    kits_accept_drop();
}
/* the name on the kit page: the sampled kit's while any of it is still loaded */
static const char *kits_name(void)
{
    if (!kit_loaded[0]) return 0;
    for (unsigned s = 0; s < BB_SOUNDS; s++) if (smp_len[s]) return kit_loaded;
    return 0;
}
static int kits_top(void) { int total = kit_count + 1, top = kit_at - 3; return top > total - KIT_ROWS ? (total > KIT_ROWS ? total - KIT_ROWS : 0) : top < 0 ? 0 : top; }
static const char *kits_hint(char *buf)
{
    if (kit_loading) { k_cpy(buf, "Loading "); k_cat(buf, vg_itoa(kit_done + kit_bad + 1 > kit_jobs && kit_jobs ? kit_jobs : kit_done + kit_bad + 1, buf + 32)); if (kit_jobs) { k_cat(buf, " / "); k_cat(buf, vg_itoa(kit_jobs, buf + 32)); } return buf; }
    if (kit_bad) return kit_done ? "Some files were not read" : "Nothing loaded   /   Kept your sounds";
    if (kit_state == 4) return wav_page?"This host has no card or folder to read":"No sample folder. Factory kits available";
    if (kit_state == 1 || kit_state == 2) return "Looking";
    if (wav_page) {
        if (wav_limit) return "List full   /   Choose a smaller folder";
        if (!kit_count) return wav_add<0 ? "Open a folder with WAV files on your card" : "Add a folder with WAV files at the top level";
        return "A   /   Drum      Data   /   WAV      Press Data   /   Load";
    }
    if (!kit_count) return "Put kit folders in   Big Beat Kits   on the card or a stick";
    return "Data   /   Choose      Press Data   /   Load      Shift + B   /   By ten";
}
