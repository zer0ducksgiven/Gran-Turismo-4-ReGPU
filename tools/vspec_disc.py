import struct,zlib
P=0x800
def iso_vol(f):
    f.seek(16*P);pvd=f.read(P);lba,size=struct.unpack_from('<I',pvd,158)[0],struct.unpack_from('<I',pvd,166)[0]
    f.seek(lba*P);d=f.read(size);p=0
    while p<len(d):
        n=d[p]
        if not n:p=(p//P+1)*P;continue
        r=d[p:p+n]
        if b'GT4.VOL' in r:return struct.unpack_from('<I',r,2)[0]*P
        p+=n
class Vol:
    def __init__(s,path):
        f=s.f=open(path,'rb');c=s.c=iso_vol(f)+0x2159*P
        f.seek(c);h=f.read(0x40000);U=lambda o:struct.unpack_from('<I',h,o)[0]
        assert U(0)==0xACB990AD,hex(U(0))
        s.base=c+U(12)*P;n=U(16)>>16;s.pages=[]
        at=[U(0x40+4*i)^((i+1)*0x14AC327A&0xffffffff) for i in range(n+1)]
        for i in range(n):
            x=bytes(b^0x55 for b in zlib.decompressobj(-15).decompress(h[at[i]:at[i+1]] if at[i+1]<len(h) else s.rd(c+at[i],at[i+1]-at[i])))
            if x[:2]==b'\0\0':s.pages.append(x)
    def rd(s,o,n):s.f.seek(o);return s.f.read(n)
    def ls(s):
        ent={}
        for x in s.pages:
            n=struct.unpack_from('<H',x,2)[0]//2
            for i in range(n):
                ko,kl,no,nl=struct.unpack_from('<4H',x,len(x)-8*(i+1))
                k=x[ko:ko+kl];par=struct.unpack('>I',k[:4])[0];name=k[4:].decode('latin1');d=x[no:no+nl]
                if name=='.' or not name:continue
                if d[0]==0:ent[('d',struct.unpack_from('<I',d,1)[0])]=(par,name)
                else:ent[('f',par,name)]=struct.unpack_from('<III',d,1)if nl>=13 else None
        def path(p,g=0):
            if p<=1 or g>30:return ''
            q=ent.get(('d',p));return path(q[0],g+1)+q[1]+'/' if q else '?/'
        return {path(k[1])+k[2]:v for k,v in ent.items() if k[0]=='f'}
    def get(s,v):
        d=s.rd(s.base+v[0]*P,v[2])
        if d[:4]==b'\xc5\xee\xf7\xff':d=zlib.decompressobj(-15).decompress(d[8:])
        return d
if __name__=='__main__':
    import sys,collections
    v=Vol(sys.argv[1]);l=v.ls();c=collections.defaultdict(lambda:[0,0])
    open(sys.argv[2],'w').write('\n'.join(f'{k}\t{w}' for k,w in sorted(l.items())))
    for k,w in l.items():d='/'.join(k.split('/')[:2]) if k.count('/')>1 else k.split('/')[0];c[d][0]+=1;c[d][1]+=w[2] if w else 0
    print(len(l))
    for d,(n,z) in sorted(c.items()):print(d,n,round(z/1e6,1),end='; ')
