# guest (Spec II) addresses -> containing function, retail twin, retail name
import sys, csv, bisect, os, glob
rows=[r for r in csv.DictReader(open('D:/GT4/build/specii/functions_info.csv'))]
starts=[int(r['addr'],16) for r in rows]
names={}
for f in glob.glob('D:/GT4/third_party/gt4-decomp/src/**/*.c*',recursive=True):
    b=os.path.basename(f).split('.')[0]
    names.setdefault(b,f.replace('D:/GT4/third_party/gt4-decomp/src/','').replace(chr(92),'/'))
sym={}
for ln in open('D:/GT4_specii/measure/remap.csv'):
    p=ln.strip().split(',')
    if len(p)>8 and p[8]: sym[p[0]]=p[8]
for a in sys.argv[1:]:
    v=int(a,16); i=bisect.bisect_right(starts,v)-1; r=rows[i]
    ra=r['retail_addr']
    nm=sym.get(ra,'')
    src=''
    for k in (f'func_{ra}',):
        if k in names: src=names[k]
    if not src and ra:
        # file named by class method: search grep later
        pass
    print(f"{a} in {r['addr']} (+{v-int(r['addr'],16):X}) retail {ra or '-'} {r['class']} {nm} {src}")
