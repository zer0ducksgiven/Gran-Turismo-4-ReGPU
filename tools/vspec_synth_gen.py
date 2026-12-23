"""Writes src/hal/vspec_synth_cars.h: the Event Synthesizer's opponents (docs/VSPEC-PLAN.md 36).

For every car of the disc that has a stock opponent (an ENEMY_CARS row gt4sample_<car>, or one for dirt or snow,
gt4sample_d_ / gt4sample_s_), its power and weight on stock parts, so the Synthesizer can pick opponents near the
player's car. Power is the ENGINE row's shown PS (+0x1A), or worked out from its curve where that is blank, as GT4's
own shown numbers are; weight is the CHASSIS row's (+6). Race cars are those whose tarmac opponent comes on racing tyres (else: no NA tuning or turbo kit sold).

usage: py -3 -I tools/vspec_synth_gen.py [disc.iso]
"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from specdb import DB

iso = sys.argv[1] if len(sys.argv) > 1 else 'D:/GT4/SCUS-97328 (1.01).iso'
db = DB(iso)
def rows(n):
    r = db.table(n).rows
    return r if isinstance(r, dict) else dict(r)
E, DP, EN, CH, FT, TC = rows('ENEMY_CARS'), rows('DEFAULT_PARTS'), rows('ENGINE'), rows('CHASSIS'), rows('FRONTTIRE'), rows('TIRECOMPOUND')
ei, gi = db.ids('ENEMY_CARS'), db.ids('GENERIC_CAR')
gname = {v: k for k, v in gi.items()}

def parts(enemy):
    r = E[ei[enemy]]
    p = DP[struct.unpack_from('<I', r, 8)[0]]
    return {t: k for k, t in (struct.unpack_from('<II', p, i * 8) for i in range(len(p) // 8)) if t != 0xFFFFFFFF}

def power(e):
    ps = struct.unpack_from('<H', e, 0x1A)[0]
    if ps:
        return ps
    n = e[0x54]
    lim = e[0x6D] * 100
    best = 0
    for i in range(n):
        rpm = e[0x55 + i] * 100
        if lim and rpm > lim:
            break
        best = max(best, rpm * struct.unpack_from('<H', e, 0x1E + 2 * i)[0])
    return round(best / 71620 * e[0x6F] / 100)

# road cars: GT4 sells them NA tuning or turbo kits and they come on road tyres, less these race cars that look like road ones
RACE_LOOK_ROAD = set("_320i_etcc_03 a4_dtm_04 amemiya_aspara_rx7_04 arta_nsx_00 bluebird_1600sss_rally_69 castrol_nsx_00 corvette_cr5_00 dodge_viper_gtsr_oreca_00 viper_gtsr_00 gathers_civic_98 lancer_1600gsr_rally_74 loctite_nsx_01 m3_gtr_alms_01 mclaren_f1_gtr_long_97 mobil_nsx_01 mugen_motul_civic_87 raybrig_nsx_00 takata_dome_nsx_03 tt_dtm_02 woodone_supra_03 ford_gt_concept_gulf_02 s800_rsc_68 mm_r_tmv_01 midget_mp5_63 beetle_cup_00 lupo_cup_00 lupo_gti_cup_03".split())
ROAD = set()
v = db.vol.ls()
for c, k in gi.items():
    f = 'specdb/GT4_US2560/CARS/%016X' % k
    if f not in v:
        continue
    d = db.vol.get(v[f])
    n = struct.unpack_from('<q', d)[0]
    ps = [struct.unpack_from('<IIQ', d, 8 + 16 * i) for i in range(n)]
    if any(t in (13, 14) for a, t, x in ps) and any(t == 25 and x <= 2 for a, t, x in ps) and not any(w in c for w in ('race', '_lm', 'proto')) and c not in RACE_LOOK_ROAD:
        ROAD.add(c)

def cars_parts(car):  # a car's parts as sold, (row, table, stage)
    d = db.vol.get(v['specdb/GT4_US2560/CARS/%016X' % gi[car]])
    return [struct.unpack_from('<IIQ', d, 8 + 16 * i) for i in range(struct.unpack_from('<q', d)[0])]

# each car's opponent row for each surface: its stock one, else for tarmac the first other one of the disc's races
by_car = {}
for name, key in sorted(ei.items()):
    car = gname.get(struct.unpack_from('<I', E[key], 0)[0])
    if car:
        by_car.setdefault(car, []).append(name)
out = []
for car in sorted(gi):
    names = by_car.get(car, [])
    pick = {}
    for kind, prefix in (('t', 'gt4sample_'), ('d', 'gt4sample_d_'), ('s', 'gt4sample_s_')):
        if prefix + car in ei:
            pick[kind] = prefix + car
    if 't' not in pick:
        other = [n for n in names if not n.startswith(('gt4sample_d_', 'gt4sample_s_', 'gt4lcns'))]
        if other:
            pick['t'] = other[0]
    if not pick:
        continue
    p = parts(pick.get('t') or pick.get('d') or pick['s'])
    if 12 not in p or 6 not in p:
        continue
    e = EN[p[12]]
    ps, kg = power(e), struct.unpack_from('<H', CH[p[6]], 6)[0]
    if ps < 30:  # the shown number is not one (a few race cars): the curve's
        ps = power(e[:0x1A] + b'\0\0' + e[0x1C:])
    if not ps or not kg:
        continue
    race = car not in ROAD
    if 't' in pick:  # better: its opponent's tyres on tarmac, racing ones (stages 6 to 10) for a race car
        tire = parts(pick['t']).get(25)
        stage = [x for k, t, x in cars_parts(car) if t == 25 and k == tire]
        if stage:
            race = 6 <= stage[0] <= 10
    out.append((car, ps, kg, race, pick.get('t', ''), pick.get('d', ''), pick.get('s', '')))

# the courses the disc's races are on: the most cars a race there has, and the tyres it asks for (3 dirt, 4 snow)
R, ci = rows('RACE'), db.ids('COURSE')
cname = {v: k for k, v in ci.items()}
courses = {}
for r in R.values():
    c = cname.get(struct.unpack_from('<I', r, 0)[0])
    if c and len(r) > 0x4A:
        grid, tire = courses.get(c, (0, 0))
        courses[c] = (max(grid, r[0x3E]), tire if tire in (3, 4) else r[0x4A] if r[0x4A] in (3, 4) else 0)

lines = ['#pragma once', '// The Event Synthesizer\'s opponents (src/hal/vspec_synth.cpp): each car of the disc with a stock opponent,',
         '// its power (PS) and weight (kg), whether it is a race car, and its opponent for each surface: gt4sample_<car>, else on',
         "// tarmac one of the disc's races; gt4sample_d_<car> for dirt, gt4sample_s_<car> for snow. Written by tools/vspec_synth_gen.py.",
         'struct SynthCar', '{', '    const char* car;', '    unsigned short ps, kg;', '    bool race;', '    const char *tarmac, *dirt, *snow; // its opponents (ENEMY_CARS), or ""', '};',
         'inline constexpr SynthCar kSynthCars[] = {']
for car, ps, kg, race, t, d, s in out:
    lines.append('    { "%s", %d, %d, %s, "%s", "%s", "%s" },' % (car, ps, kg, 'true' if race else 'false', t, d, s))
lines.append('};')
lines += ['', '// the courses of the disc\'s races: the most cars a race there has, and the tyres asked for (0 any, 3 dirt, 4 snow)',
          'struct SynthCourse', '{', '    const char* course;', '    unsigned char grid, tire;', '};', 'inline constexpr SynthCourse kSynthCourses[] = {']
for c in sorted(courses):
    if courses[c][0] >= 2:
        lines.append('    { "%s", %d, %d },' % (c, courses[c][0], courses[c][1]))
# Las Vegas' drag strip: on the disc, in no race of more than one car; a straight for two cars, last so it is next to Random
if 'lasvegas' in ci and courses.get('lasvegas', (0, 0))[0] < 2:
    lines.append('    { "lasvegas", 2, 0 }, // (the drag strip)')
lines.append('};')
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'hal', 'vspec_synth_cars.h'), 'w', newline='\r\n').write('\n'.join(lines) + '\n')
print(len(out), 'cars;', sum(1 for o in out if o[3]), 'race;', sum(1 for o in out if o[4]), 'tarmac;', sum(1 for o in out if o[5]), 'dirt;', sum(1 for o in out if o[6]), 'snow')
