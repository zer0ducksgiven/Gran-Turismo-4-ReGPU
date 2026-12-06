"""Locate and diff the VU1/VU0 microcode images across retail, beta and Spec II RAM images.
usage: py -3 tools/lowlevel_vumicro.py  (paths hardcoded to D:/GT4_specii; retail = unpacked core)"""
import sys, hashlib
R=open('D:/GT4_specii/measure/retail/ram.bin','rb').read()
V=open('D:/GT4/build/vu1_micro.bin','rb').read()
RD=open('D:/GT4/build/core/ram.bin','rb').read()
B=open('D:/GT4_specii/beta/ram.bin','rb').read()
S=open('D:/GT4_specii/specii/ram.bin','rb').read()
mi=R[0x624DD0:0x624DD0+0x3FF0]
print('retail core image @624DD0 md5',hashlib.md5(mi).hexdigest())
print('vu1_micro.bin md5',hashlib.md5(V).hexdigest(),'equal to core image:',mi==V[:len(mi)], len(V))
print('retail dumped ram.bin (post-run) equal to core image:',RD[0x624DD0:0x624DD0+0x3FF0]==mi)
print('diff bytes micro-vs-core', sum(a!=b for a,b in zip(mi,V)))
def find_all(img,pat):
    out=[];i=img.find(pat)
    while i>=0: out.append(i); i=img.find(pat,i+1)
    return out
for name,img in (('beta',B),('specii',S)):
    print(name,'full image hits',find_all(img,mi[:64]), 'whole',find_all(img,mi))
    # chunk matching: how many 64B chunks of retail micro appear anywhere
    hits={}
    for o in range(0,len(mi)-64,64):
        for p in find_all(img,mi[o:o+64]):
            hits.setdefault(p-o,0); hits[p-o]+=1
    print(' chunk-offset votes',sorted(hits.items(),key=lambda x:-x[1])[:5], 'of',(len(mi)-64)//64)

# ---- VU0 image (0xA80 bytes at retail 0x6D3280), chunk-vote search in beta/specii
v0=R[0x6D3280:0x6D3280+0xA80]
F=open('D:/GT4/build/vu0_micro.bin','rb').read()
print('vu0_micro.bin first 0xA80 equals retail ram image:',F[:0xA80]==v0,'(file len',len(F),')')
for name,img in (('beta',B),('specii',S)):
    hits={}
    for o in range(0,len(v0)-32,32):
        for p in find_all(img,v0[o:o+32]):
            hits[p-o]=hits.get(p-o,0)+1
    print(name,'VU0 chunk votes',[(hex(k),v) for k,v in sorted(hits.items(),key=lambda x:-x[1])[:4]],'of',(len(v0)-32)//32)
