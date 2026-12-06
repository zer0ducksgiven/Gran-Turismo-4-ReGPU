"""List SIF RPC server ids bound (sceSifBindRpc callers: lui/ori or lui/addiu into $a1 shortly before the jal)
in the retail and beta RAM images. usage: py -3 tools/lowlevel_sids.py RETAIL_BIND BETA_BIND (hex addrs)"""
import struct, sys
R=open('D:/GT4_specii/measure/retail/ram.bin','rb').read()
B=open('D:/GT4_specii/beta/ram.bin','rb').read()
def sids(img,target,hi):
    jal=0x0C000000|(target>>2&0x3FFFFFF); res={}
    w=struct.unpack_from('<%dI'%(hi//4),img,0)
    for i in range(0x100000//4,hi//4):
        if w[i]!=jal: continue
        # scan back up to 14 insns, track writes to a1(5) via lui/ori/addiu
        val=None;lui=None
        for k in range(i-1,max(i-16,0),-1):
            x=w[k]; op=x>>26; rt=x>>16&31; rs=x>>21&31
            if op==0x0F and rt==5: 
                if lui is None: lui=(x&0xFFFF)<<16
                break
            if op in (0x0D,0x09) and rt==5 and rs==5 and lui is None and val is None:
                val=x&0xFFFF if op==0x0D else (x&0xFFFF if (x&0xFFFF)<0x8000 else (x&0xFFFF)-0x10000)
        if lui is not None:
            res.setdefault((lui+(val or 0))&0xFFFFFFFF,[]).append(i*4)
    return res
rb,bb=int(sys.argv[1],16),int(sys.argv[2],16)
r=sids(R,rb,0x617A14); b=sids(B,bb,0x65FBA4)
print('retail sids',len(r),'beta sids',len(b))
for s in sorted(set(r)|set(b)):
    print('%08X retail=%s beta=%s'%(s,len(r.get(s,[])),len(b.get(s,[]))))
