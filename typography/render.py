import subprocess as s,io,re,string,json
from pathlib import Path as P
ui=P('ui')
words=[('PITCH', '40', '0'), ('DECAY', '56', '0'), ('TONE', '46', '0'), ('RING', '38', '0'), ('ATTACK', '57', '0'), ('SUST', '41', '0'), ('RELEASE', '30', '0'), ('SHAPE', '55', '0'), ('ACCENT', '40', '0'), ('RANDOM', '44', '0'), ('TIME', '44', '0'), ('LENGTH', '60', '0'), ('AGE', '36', '0'), ('MIX', '30', '0'), ('SIZE', '33', '0'), ('DEPTH', '54', '0'), ('SPACE', '53', '0'), ('CLIP', '35', '0'), ('SAT', '31', '0'), ('RATE', '37', '0'), ('FBK', '36', '0'), ('SWING', '54', '0'), ('SNAP', '45', '0'), ('BEND', '46', '0'), ('CLICK', '44', '0'), ('SPREAD', '62', '0'), ('CLANG', '52', '0'), ('PUNCH', '53', '0'), ('HITS', '31', '0'), ('STEPS', '49', '0'), ('ROTATE', '40', '0'), ('AMOUNT', '42', '0'), ('TO', '23', '0'), ('FDBK', '49', '0'), ('ENGINE', '61', '0'), ('VOLUME', '34', '0'), ('VOICES', '60', '0'), ('DRIVE', '45', '0'), ('TRI', '22', '0'), ('SQUARE', '61', '0'), ('RAMP', '50', '0'), ('LEVEL', '44', '0'), ('KNOCK', '56', '0'), ('KIT', '23', '0'), ('ROLL', '30', '0'), ('ODDS', '51', '0'), ('NUDGE', '60', '0'), ('CLEAR', '48', '0'), ('BAR', '28', '0'), ('SOUND', '57', '0'), ('ALL', '22', '0'), ('DROP', '44', '0'), ('BITE', '32', '0'), ('WOBBLE', '73', '0'), ('SLIDE', '43', '0'), ('KEY', '34', '0'), ('FOLLOW', '58', '0'), ('BLEND', '50', '0'), ('A', '14', '0'), ('B', '10', '0'), ('HOME', '52', '1'), ('EUCLID', '52', '1'), ('ENV', '82', '1'), ('SEQ', '33', '1'), ('LFO', '36', '1'), ('EDIT', '33', '1'), ('GLOBAL', '57', '1'), ('SELECT', '54', '1'), ('STEP', '40', '1'), ('FX', '22', '1'), ('BAR', '28', '1'), ('RECORD', '62', '1')]
names=string.ascii_uppercase+string.ascii_lowercase+'0123456789-+*&^%$@!()_/:",.'
digits='0123456789'
keys=[(sz,chr(i)) for sz in [14,18,24] for i in range(33,127)]+[(48,c) for c in names]+[(66,c) for c in digits+'BPM']+[(19,c) for c in digits]+[(39,c) for c in digits]+[(17 if h=='1' else 18,'Env' if k=='ENV' else k if k in ['FX','LFO','SEQ','BPM','CV','USB','MIDI','REC'] else k.title()) for k,_,h in words]
out=io.BytesIO(s.check_output(['./glyph'],input=''.join(f'{sz} {c}\n' for sz,c in keys).encode()))
def glyph(base,height):
 w=int(out.readline());a=out.read(w*128)
 def row(y):return sum((a[y*w+i]>105)<<(w-i-1) for i in range(w))
 ys=[i for i in range(128) if row(i)]
 assert max(ys)-min(ys)<height,(height,ys)
 top=max(max(ys)+1-height,min(min(ys),88-base))
 return w,[row(i) for i in range(top,top+height)]
def arr(x):return '{'+','.join(map(str,x))+'}'
def bits(w,rows,nb=0):
 n=nb or (w+7)//8
 return b''.join((r<<(8*n-w)).to_bytes(n,'big') for r in rows)
head='/* VIBE display table. */\n'
st=head
for label,H,base in [('word',16,12),('param',28,21),('bold',32,25)]:
 widths=[]; rows=[]
 for i in range(32,128):
  w,rr=glyph(base,H) if 33<=i<=126 else (4 if i==32 else 0,[0]*H)
  widths.append(w);rows.append(arr([r<<(32-w) for r in rr]))
 st+=f'enum {{ BB_{label.upper()}_H={H} }};\nstatic const uint8_t bb_{label}_w[96]={arr(widths)};\nstatic const uint32_t bb_{label}_rows[96][{H}]={arr(rows)};\n'
(ui/'bb_type.inc').write_text(st)
data=bytearray();width=[];at=[]
for c in names:
 w,rows=glyph(40,53);width.append(w);at.append(len(data));data.extend(bits(w,rows))
(ui/'bb_name.inc').write_text(head+'enum { BB_NAME_H=53,BB_NAME_BASE=40,BB_NAME_GAP=2,BB_NAME_SPACE=14,BB_NAME_GLYPHS=79 };\nstatic const char bb_name_extra[]='+json.dumps(names[52:])+';\nstatic const uint8_t bb_name_w[]='+arr(width)+';\nstatic const uint16_t bb_name_at[]='+arr(at)+';\nstatic const uint8_t bb_name_pixels[]='+arr(data)+';\n')
width=[];bpm=[]
for c in digits+'BPM':
 w,rows=glyph(50,51);width.append(w);bpm.append(arr([arr(bits(w,[r],9)) for r in rows]))
(ui/'bb_bpm.inc').write_text(head+'enum { BB_BPM_H=51,BB_BPM_BASE=50,BB_BPM_BYTES=9,BB_BPM_GAP=2 };\nstatic const uint8_t bb_bpm_w[]='+arr(width)+';\nstatic const uint8_t bb_bpm_rows[13][51][9]='+arr(bpm)+';\n')
data=bytearray(); small=[];big=[];entries=[]
for c in digits:
 w,r=glyph(21,28);small.append(arr([w,1,12,len(data)]));data.extend(bits(w,r))
for c in digits:
 w,r=glyph(29,30);big.append(arr([w,len(data)]));data.extend(bits(w,r))
for k,old,h in words:
 w,r=glyph(21,28);entries.append(arr([json.dumps(k),w,h,0,len(data)]));data.extend(bits(w,r))
assert not out.read() and len(data)<65536
(ui/'bb_words.inc').write_text(head+'enum { WORD_UP=21,WORD_ROWS=28,BIG_H=30 };\ntypedef struct {const char*name;uint8_t w,head;int8_t dx;uint16_t at;} bb_word;\nstatic const bb_word WORDS[]='+arr(entries)+';\nstatic const struct {uint8_t w;int8_t left;uint8_t adv;uint16_t at;} SMALL[]='+arr(small)+';\nstatic const struct {uint8_t w;uint16_t at;} BIG[]='+arr(big)+';\nstatic const uint8_t WORD_BITS[]='+arr(data)+';\n')
print(len(words),'labels')
