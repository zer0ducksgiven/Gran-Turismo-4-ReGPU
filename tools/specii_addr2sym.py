import sys,re,bisect
syms=[]
for ln in open(sys.argv[1],errors='replace'):
    m=re.match(r'\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8,16})\s',ln)
    if m:
        v=int(m.group(2),16)
        if v: syms.append((v,m.group(1)))
syms.sort()
keys=[a for a,_ in syms]
for a in sys.argv[2:]:
    v=int(a,16); i=bisect.bisect_right(keys,v)-1
    print(a, syms[i][1], hex(v-syms[i][0]))
