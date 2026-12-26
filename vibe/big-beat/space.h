/* SPDX-License-Identifier: GPL-3.0-only
 * Four isolated stereo delay pairs with orthogonal feedback. Scatter each
 * pair in opposite directions. Sum in a fixed order after all jobs join. */
enum { SPACE_BLOCK=256, SPACE_MAX=8192 };
typedef struct {
    float mem[2][SPACE_MAX], wet[2][SPACE_BLOCK],lp[2];
    unsigned at[2],len[2];
} space_pair;
static space_pair space[4];
static float feeds[2][SPACE_BLOCK],feedback,damp;
/* Four short allpasses on each side of the feed. A drum hit reaches the
 * eight delays as a dense burst, so the tail is a room and not a row of
 * echoes. Lengths differ left and right to keep the two sides apart. */
enum { SMEAR_MAX=2048 };
static float smear[2][4][SMEAR_MAX];
static unsigned smear_at[2][4],smear_len[2][4];
static float smear_in(int side,float x)
{
    static const float g[4]={.70f,.70f,.62f,.62f};
    for(int k=0;k<4;k++){
        float *m=smear[side][k];unsigned at=smear_at[side][k];
        float d=m[at],v=x+g[k]*d;
        m[at]=v;x=d-g[k]*v;
        if(++at>=smear_len[side][k])at=0;
        smear_at[side][k]=at;
    }
    return x;
}
static unsigned tail_frames;
/* Independent short stereo reflections. Fixed signed taps avoid feedback
 * and let a player use a small room without switching on the long tail. */
static float early[4096];
static unsigned early_at,early_left,taps[6];
static void early_room(float *l,float *r,int n)
{
    if(!early_level&&!early_left)return;
    float g=early_level/127.f;
    for(int i=0;i<n;i++){
        early[early_at]=early_level?.5f*(l[i]+r[i]):0;
        float x=0,y=0;
        for(unsigned t=0;t<6;t+=2){
            float k=t==0?.32f:t==2?-.19f:.12f;
            x+=k*early[(early_at-taps[t])&4095u];
            y+=k*early[(early_at-taps[t+1])&4095u];
        }
        l[i]+=g*x;r[i]+=g*y;
        early_at=(early_at+1)&4095u;
    }
    early_left=early_level?4096u:early_left>(unsigned)n?early_left-(unsigned)n:0;
}
static void space_init(void)
{
    static const unsigned length[8]={1153,1429,1601,1867,2179,2539,2801,3253};
    static const unsigned us[6]={3401,4903,7937,11027,15107,18671};
    memset(early,0,sizeof early);early_at=early_left=0;
    for(unsigned i=0;i<6;i++)taps[i]=(unsigned)(us[i]*(rate/1000000.f))&4095u;
    memset(space,0,sizeof space);tail_frames=0;
    static const unsigned smear_us[2][4]={{4771,3595,12735,9307},{5039,3907,11903,8713}};
    memset(smear,0,sizeof smear);memset(smear_at,0,sizeof smear_at);
    for(int s=0;s<2;s++)for(int k=0;k<4;k++){
        unsigned n=(unsigned)(smear_us[s][k]*(rate/1000000.f));
        smear_len[s][k]=n<2?2:n>SMEAR_MAX?SMEAR_MAX:n;
    }
    /* The same top at every rate: .58 at 48 kHz, as it was voiced. */
    damp=1.f-fm_expf(-41640.f/(float)rate);
    for(int k=0;k<8;k++){
        unsigned n=(unsigned)(length[k]*(rate/48000.f));
        space[k/2].len[k%2]=n<2?2:n>SPACE_MAX?SPACE_MAX:n;
    }
}
VIBE_JOBS(3)
static void diffuse(int k,int frames)
{
    space_pair *p=&space[k];
    for(int i=0;i<frames;i++){
        float l=p->mem[0][p->at[0]],r=p->mem[1][p->at[1]];
        p->wet[0][i]=l;p->wet[1][i]=r;
        p->lp[0]+=damp*(l-p->lp[0]);p->lp[1]+=damp*(r-p->lp[1]);
        float a=p->lp[0]*feedback,b=p->lp[1]*feedback;
        p->mem[0][p->at[0]]=feeds[k&1][i]+a+b;
        p->mem[1][p->at[1]]=feeds[1-(k&1)][i]+a-b;
        for(int s=0;s<2;s++)if(++p->at[s]>=p->len[s])p->at[s]=0;
    }
}
void vibe_on_job(int k,int frames){diffuse(k,frames);}
static void space_mix(float *l,float *r,int n)
{
    if(!space_mix_level&&!tail_frames)return;
    float mix=space_mix_level/127.f;
    feedback=(.26f+.60f*(space_decay/127.f))*.70710678f;
    while(n>0){
        int part=n>SPACE_BLOCK?SPACE_BLOCK:n;
        for(int i=0;i<part;i++){
            /* A room left ringing in silence falls into denormal numbers, which
             * some processors take many times longer over. 1e-18 keeps it out. */
            feeds[0][i]=smear_in(0,mix*l[i]+1e-18f);feeds[1][i]=smear_in(1,mix*r[i]+1e-18f);
        }
        if(space_workers){vibe_jobs_begin(7,part);diffuse(3,part);vibe_jobs_wait();}
        else for(int k=0;k<4;k++)diffuse(k,part);
        for(int k=0;k<4;k++)for(int i=0;i<part;i++){
            l[i]+=mix*.22f*space[k].wet[0][i];
            r[i]+=mix*.22f*space[k].wet[1][i];
        }
        l+=part;r+=part;n-=part;
        if(space_mix_level)tail_frames=rate*6u;
        else tail_frames=tail_frames>(unsigned)part?tail_frames-part:0;
    }
}
