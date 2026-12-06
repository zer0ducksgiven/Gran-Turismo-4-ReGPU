import zipfile,sys,json,pickle
Z=r'D:\GT4\Gran Turismo 4 Spec II v1.10 Full.zip'
z=zipfile.ZipFile(Z); f=z.open('Gran Turismo 4 Spec II (1.10 Full).xdelta')
pos=0
def rd(n):
    global pos
    b=f.read(n)
    if len(b)<n: raise EOFError
    pos+=n; return b
def vi():
    v=0
    while True:
        b=rd(1)[0]; v=(v<<7)|(b&0x7f)
        if not b&0x80: return v
def vib(b,p):
    v=0
    while True:
        c=b[p]; p+=1; v=(v<<7)|(c&0x7f)
        if not c&0x80: return v,p
# ---- DJW
class Bits:
    def __init__(s,b,p): s.b=b;s.p=p;s.mask=0x100;s.cur=0
    def bits(s,n):
        v=0;vm=1<<n
        if s.mask==0x100: s._nb()
        while True:
            vm>>=1
            if s.cur&s.mask: v|=vm
            s.mask<<=1
            if vm==1: return v
            if s.mask==0x100: s._nb()
    def _nb(s):
        s.cur=s.b[s.p]; s.p+=1; s.mask=1
def build(clen,abs_max):
    asize=len(clen)
    nr=[0]*(abs_max+2)
    for c in clen: nr[c]+=1
    mn=next((i for i in range(1,abs_max+1) if nr[i]),abs_max+1)
    mx=next((i for i in range(abs_max,0,-1) if nr[i]),0)
    base=[0]*(abs_max+2);limit=[0]*(abs_max+2);tb=[0]*(abs_max+2)
    limit[mn]=nr[mn]-1
    for i in range(mn+1,mx+1):
        ll=(limit[i-1]+1)<<1
        tb[i]=tb[i-1]+nr[i-1]; limit[i]=ll+nr[i]-1; base[i]=ll-tb[i]
    inorder=[0]*asize
    for i,l in enumerate(clen):
        if l: inorder[tb[l]]=i; tb[l]+=1
    return inorder,base,limit,mn,mx
def dsym(B,tab,maxsym):
    inorder,base,limit,mn,mx=tab
    code=0;bits=0
    while True:
        if bits==mx: raise ValueError('corrupt')
        if B.mask==0x100: B._nb()
        bits+=1; code<<=1
        if B.cur&B.mask: code|=1
        B.mask<<=1
        if bits>=mn and code<=limit[bits]: break
    off=code-base[bits]
    if base[bits]<=code and off<=maxsym: return inorder[off]
    raise ValueError('corrupt2')
def updmtf(m,i):
    s=m[i]
    for k in range(i,0,-1): m[k]=m[k-1]
    m[0]=s; return s
def dec12(B,tab,mtf,elts,skip,vals_len):
    vals=[0]*elts; n=0;rep=0;mt=0;s=0
    while n<elts:
        if skip and n>=skip and vals[n-skip]==0: vals[n]=0;n+=1;continue
        if rep: vals[n]=mtf[0];n+=1;rep-=1;continue
        if mt: vals[n]=updmtf(mtf,mt);n+=1;mt=0;continue
        mt=dsym(B,tab,22)
        if mt<=1: rep=(mt+1)<<s; mt=0; s+=1
        else: mt-=1; s=0
    assert rep==0
    return vals
E12=[9,10,3,11,2,12,13,1,14,15,16,17,18,19,20]; B12=[4,5,6,7,8]
def djw_decode(buf):
    dsz,p=vib(buf,0)
    B=Bits(buf,p)
    groups=B.bits(3)+1
    if groups>1: ss=(B.bits(5)+1)*5
    else: ss=dsz
    sectors=1+(dsz-1)//ss
    nc=B.bits(4)+7
    cl=[B.bits(4) for _ in range(nc)]+[0]*(22-nc)
    cltab=build(cl,15)
    mtf=[0]+B12+E12
    clen=dec12(B,cltab,mtf,256*groups,256,0)
    tabs=[build(clen[g*256:(g+1)*256],20) for g in range(groups)]
    selg=None
    if groups>1:
        sc=[B.bits(3) for _ in range(groups+1)]
        sm=list(range(groups+1))
        st=build(sc,7)
        selg=dec12(B,st,sm,sectors,0,0)
    out=bytearray()
    for c in range(sectors):
        t=tabs[selg[c]] if groups>1 else tabs[0]
        n=min(ss,dsz-len(out))
        for _ in range(n): out.append(dsym(B,t,256))
    assert len(out)==dsz
    return bytes(out)
# ---- code table
def mk():
    T=[None]*256
    T[0]=(('R',0,0),('N',0,0))
    i=1
    T[1]=(('A',0,0),('N',0,0)); 
    for s in range(1,18): T[1+s]=(('A',s,0),('N',0,0))
    i=19
    for m in range(9):
        T[i]=(('C',0,m),('N',0,0)); i+=1
        for s in range(4,19): T[i]=(('C',s,m),('N',0,0)); i+=1
    for m in range(9):
        for a in range(1,5):
            for c in range(4,(7 if m<6 else 5)): T[i]=(('A',a,0),('C',c,m)); i+=1
    for m in range(9): T[i]=(('C',4,m),('A',1,0)); i+=1
    assert i==256
    return T
TAB=mk()
# ---- parse
rd(5); rd(1); n=vi(); rd(n)
stats=dict(src_ident=0,src_moved=0,tgt=0,add=0,run=0)
ops=[]  # (tabs,len,kind,a,b)  kind: 'A' add(a=offset in litfile), 'R' run(a=byte), 'S' src copy(a=src abs), 'T' target copy(a=target abs src)
lit=open('lit.bin','wb'); litoff=0
tpos=0; wno=0; perwin=[]
while True:
    try: wi=rd(1)[0]
    except EOFError: break
    sl=sp=0
    if wi&3: sl=vi(); sp=vi()
    dl=vi(); start=pos
    tl=vi(); di=rd(1)[0]; dlen=vi(); ilen=vi(); alen=vi()
    if wi&4: rd(4)
    D=rd(dlen);I=rd(ilen);A=rd(alen)
    if di&1: D=djw_decode(D)
    if di&2: I=djw_decode(I)
    if di&4: A=djw_decode(A)
    near=[0]*4; same=[0]*768; nn=0
    dp=ip=ap=0; t=0; w=dict(w=wno,t=tpos,tl=tl,sl=sl,sp=sp,di=di,add=0,run=0,srci=0,srcm=0,tgt=0,datalen=len(D))
    while ip<len(I):
        c=I[ip]; ip+=1
        for h in TAB[c]:
            k,s,m=h
            if k=='N': continue
            if s==0 and k!='N':
                s,ip=vib(I,ip)
            if k=='A':
                lit.write(D[dp:dp+s]); ops.append((tpos+t,s,'A',litoff,0)); litoff+=s; dp+=s; w['add']+=s
            elif k=='R':
                ops.append((tpos+t,s,'R',D[dp] if dp<len(D) else print('RUNERR',wno,dp,len(D),ip,len(I),c,s) or 0,0)); dp+=1; w['run']+=s
            else:
                here=sl+t
                if m==0: a,ap=vib(A,ap)
                elif m==1: v,ap=vib(A,ap); a=here-v
                elif m<6: v,ap=vib(A,ap); a=near[m-2]+v
                else: b=A[ap]; ap+=1; a=same[(m-6)*256+b]
                near[nn]=a; nn=(nn+1)&3; same[a%768]=a
                aa=a; rem=s; tt=t
                while rem:
                    if aa<sl:
                        n2=min(rem,sl-aa); sa=sp+aa
                        if sa==tpos+tt: w['srci']+=n2; ops.append((tpos+tt,n2,'I',sa,0))
                        else: w['srcm']+=n2; ops.append((tpos+tt,n2,'S',sa,0))
                    else:
                        n2=rem; w['tgt']+=n2; ops.append((tpos+tt,n2,'T',tpos+(aa-sl),0))
                    aa+=n2; tt+=n2; rem-=n2
            t+=s
    assert t==tl,(wno,t,tl)
    assert dp==len(D) and ap==len(A),(wno,dp,len(D),ap,len(A))
    perwin.append(w); tpos+=tl; wno+=1
lit.close()
pickle.dump((ops,perwin,tpos),open('ops.pkl','wb'))
print(wno,tpos,litoff,len(ops))
for k in ('add','run','srci','srcm','tgt'): print(k,sum(w[k] for w in perwin))
