"""Estimate how much of retail's code reappears in the beta/Spec II image.
For each retail function (functions.csv: address,max_size) mask all immediates/jump targets
(keep opcode, rs/rt/rd/sa/funct) and look for the same masked word sequence in the beta .text
(0x100000..text_end). Reports exact-unique matches, ambiguous, missing, and the shift histogram.
usage: py -3 tools/lowlevel_funcmatch.py [out.csv]"""
import struct, sys, csv, collections
R=open('D:/GT4_specii/measure/retail/ram.bin','rb').read()
B=open('D:/GT4_specii/beta/ram.bin','rb').read()
RT,BT=0x617A14,0x65FBA4
def mask(img,lo,hi):
    w=list(struct.unpack_from('<%dI'%((hi-lo)//4),img,lo))
    out=[]
    for x in w:
        op=x>>26
        if op in (2,3): out.append(x&0xFC000000)          # j/jal
        elif op==0 or op==0x1C or (op==0x11 and (x>>21&0x1F) in (2,6)) or op in(0x12,): out.append(x)  # R-type, mmi, cop2 ops keep
        elif op==0x0F: out.append(x&0xFFFF0000)           # lui: keep reg, drop imm
        else: out.append(x&0xFFFF0000)                     # I-type: drop imm/offset
    return out
bm=mask(B,0x100000,BT)
K=8
idx=collections.defaultdict(list)
for i in range(len(bm)-K): idx[tuple(bm[i:i+K])].append(i)
rows=list(csv.DictReader(open('D:/GT4/third_party/gt4-decomp/build/functions.csv')))
res=collections.Counter(); shifts=collections.Counter(); out=[]
tot_bytes=0; match_bytes=0
for r in rows:
    a=int(r['address'],16); n=int(r['max_size'])//4*4
    if a<0x100000 or a+n>RT or n<64: res['too_small_or_out']+=1; continue
    m=mask(R,a,a+n); tot_bytes+=n
    cands=[i for i in idx.get(tuple(m[:K]),[]) if bm[i:i+len(m)]==m]
    if len(cands)==1:
        res['unique']+=1; match_bytes+=n; sh=0x100000+cands[0]*4-a; shifts[sh>>12]+=1; out.append((r['address'],'%08X'%(0x100000+cands[0]*4),n))
    elif cands: res['ambiguous']+=1; match_bytes+=n
    else: res['no_match']+=1; out.append((r['address'],'',n))
print(dict(res)); print('bytes matched %d/%d = %.1f%%'%(match_bytes,tot_bytes,100*match_bytes/tot_bytes))
print('shift histogram (4K units, top):',[(hex(k<<12),v) for k,v in shifts.most_common(8)])
if len(sys.argv)>1:
    with open(sys.argv[1],'w') as f:
        f.write('retail,beta,size\n')
        for o in out: f.write('%s,%s,%d\n'%o)
