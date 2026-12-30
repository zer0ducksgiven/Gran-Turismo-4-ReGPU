# Where engines.tsv, cars.tsv and quirks.tsv come from

`tools/engine-sim/tables.py` makes `../tables.h` of them. cars.tsv is from GT4's own tables and models, engines.tsv from what has been published (the short names in `sources` are the links at the end) and, for most lengths, from estimates by the kind of engine: its `confidence` column says so. quirks.tsv is what recordings of twenty of the cars, with four exhausts each, tell of the lengths nobody has published: times the estimate, and dB; and, in ear56 to ear7200, what is left between the two at each octave, mostly the same with all four of a car's exhausts: its body, and the way to who hears it. cars.tsv keeps only the columns the simulator reads; the notes below are on how all of them were worked out.

## Reading cars.tsv

* The primary key is `label`. Look up `engine` exactly, including spaces, case and suffixes. The header has 340 codes across regions. Three (12A2A, G4EC, LF-VE) have no car on this disc. The 337 in use plus 47 unnamed engines and 26 separate competition versions make 410 rows. Race-only codes use the plain key. Apply every `overrides` pair to a copy of the row before using it. Pairs use semicolons and a single equals sign. A lone hyphen means no overrides, absent markers, unavailable transmission, missing published range or no adjustment, depending on the column.
* GENERIC_CAR -> DEFAULT_PARTS selects the delivered car. CHASSIS gives the length, height, wheelbase and mass. RACINGMODIFY gives the width and front/rear track, tread minus twice the signed wheel offset. Units are mm and kg. Two three-wheelers have zero front track. Year and kind follow the disc, with Formula GT classified as race, the historical specials as other and the two future mobility concepts as concept. The Nike label ends in 04 but its disc year is 2022.
* DRIVETRAIN gives driven wheels. Engine position corrects the AWD Peugeot 205 T16s, RS200s, Delta S4, Escudo, Audi Le Mans quattro, Acura DN-X (dnx), Mitsubishi HSR II (hsr2) and ZZII to mid, and RUF CTR2 to rear. The two electric concepts use mid for a source at the chassis centre. An acoustic source is approximate on vehicles with distributed traction motors.
* The American model variation selects the car/lod asset. Its exhaust markers are in model order as `x,y,z;x,y,z` in metres in tip_xyz_m. The corresponding unit vectors are in tip_dir. Positive x is to the car's right, y is up, z to the rear. Preserve lateral exits even when z is close to the car centre. Values have seven significant digits. There is no marker for _3000gt_vr4t_us_95 (the 1996 sister's two locations are usable), autounion_v16_typec_sl_37 (use side outlets by the rear engine), mtr_gmv_04 or nike_one_04 (no exhaust). Markers are emission locations. Several physical finishers may share one marker. The M3 for example has two markers for four tips. Do not duplicate source power when splitting a marker.
* The idle, shift/redline and limiter in rpm use ENGINE bytes 82 × 10, 80 × 100 and 81 × 100 respectively. The effective limit follows the game's minimum shift point plus 200 rpm, including the early one-cylinder cars. The torque points are the unmodified disc samples from byte 85 and little-endian halfwords from 30, counted by byte 84, stored as `rpm:Nm;rpm:Nm`. Torque uses 9.80665 N m per kgf m. No performance upgrade, wear, boost multiplier, interpolation or smoothing has been applied. Catalogue power is metric PS and catalogue torque is N m. Some race cars have much more power on their raw curve than advertised. Preserve the difference. When the catalogue omits a value, peak_fallback names the columns estimated from the sampled maxima of torque or torque times rpm, separately. A published range is preserved verbatim in power_range or torque_range and its first rpm is used for the scalar. Hybrid and electric rows retain the game's simulated speeds and curves.
* All 2,270 disc GEAR rows are considered. For a/b/c/d read stock/close/super_close/full_custom. A stock competition transmission of part class 3 also provides the full_custom defaults if it has no separate d row. Each ratios field contains positive forward ratios, in order, comma separated, before final drive. The count of each list is its number of gears. gears describes the stock list. The stock Bluebird HT 1800SSS has a zero fifth slot so its effective list stops at four. CVT and power-split cars retain GT4's ratio endpoints or single equivalent gear. Gearbox type is an estimate about the real transmission, with automated manuals and dual-clutch boxes grouped under SMG/F1, CVTs under automatic and sequential dogs under sequential. A number of trims were offered with more than one transmission. The DN-X uses a clutchless manual (dnx), and the Pajero Evo uses a sequential (mitsu3). GT4's AWD 3000GT SL uses GTO five-speed manual ratios (nvg). The Volvo 240 ratios agree with the M47 manual (volvo240).
* The 598 explicit gearsets use thousandths. For 1,672 with auto gearing, use the fitted level, stock driven tire rolling radius estimate from TIRESIZE (nominal sidewall plus rim radius), original limiter byte, default final drive and the 5/6/7 speed step coefficients in the disc executable. They follow 0034ABC8, 00354FF8, 0034BA30 and 0034BC98. No runtime suspension or special tire override is applied. Floating point truncation near a boundary can differ by one thousandth. These are as-delivered ratios for each part, before a player changes auto-set or final drive.
* Stock final_adjust uses `mode:value` following 0034ACA8. Mode 1 multiplies all effective ratios by value as an additional reduction (notably the S2000). Mode 2 substitutes value for final drive from fifth upward. Mode 3 substitutes it in third and fourth. Mode 4 is an axle compensation flag without a second forward multiplier. No adjustment is needed for the three tuning columns.

## Reading engines.tsv

* These are firing **intervals**, starting with the gap from the first listed event to the next. Include the last gap back to the first. Bankseq is a string of digits with leading zeros significant. Bank 0 contains the first event. A bank is a physical bank, not a stereo channel. Map its outlet to the actual markers after forming the collectors. An inline six with a 6-2 manifold typically groups cylinders 1–3 and 4–6, yielding alternating collectors with order 1-5-3-6-2-4 even though all bank digits are zero. The same issue applies to dual-scroll inline fours paired 1+4 and 2+3. Use a single shared collector upstream of a single turbo where applicable.
* Cycle lengths are 720 crank degrees for four-strokes, 360 for EK31 and ZD, and 1080 eccentric-shaft degrees for rotary engines. Each rotor contributes three faces per full rotor revolution. For R2, R3 and R4, schedule respectively 6, 9 and 12 events, at 180, 120 and 90 shaft degrees. Each physical rotor fires once per shaft turn. Use the event index modulo rotor count for its primary. Rotary litres follow the maker's nominal single-face displacement times rotors. The bore and stroke slots hold generating radius and eccentricity in mm, not piston dimensions. Cam slots give primary port edges in shaft degrees, with 270 degrees between consecutive dead centres of a chamber. Two-stroke zero cam slots and SV are sentinels for piston ports, not a four-stroke side-valve timing instruction. ELEC rows disable combustion and exhaust and use 0/NONE sentinels. B denotes opposed and D: denotes diesel.
* Cam columns follow inlet opening before TDC, inlet closing after BDC, exhaust opening before BDC and exhaust closing after TDC. Negative means the other side of that reference. Treat them as signed. Measurement lift differs by source. A single set is a high-load or high-lift approximation. vtec_rpm is a representative switch speed, not an ECU map. Zero means no discrete switch modelled, even when continuous phasing is present. Use compression as a ratio to one. Angle is the included angle in degrees. Intake runner and primary lengths are effective port-to-plenum and port-to-collector distances. Diameters are nominal outside mm. Plenum is total litres. Boost is gauge bar. Spread is dimensionless path variation from 0 to 1. Cats and silencers are in series per path. Tips are total physical exits, subject to the marker caveat above.
* SINGLE is one main pipe. Y merges banks, Y-DUALTIP merges then feeds multiple exits. DUAL keeps paths separate. H and X connect two paths with a balance pipe or crossing. A concentrated cluster of tips need not mean a single exhaust. For gt40_race_69, manifold 180 indicates crossed primaries, alternating collector pulses even with a cross-plane crank. A turbine is upstream of the downstream exhaust join where there are separate turbos. TWIN is parallel, SEQ sequential, SC supercharged. The Delta S4 uses both devices. Model switching and bypass progressively.
* Confidence is conservative for an entire row. A means published, B strongly supported or a sister engine, C includes estimated values. Every combustion row contains at least one estimate, generally runner length, plenum volume, primary length, spread, original wall or exhaust dimensions, silencer count, cam edges or boost. The EV ratings concern the absence of a combustion engine. The grade does not downgrade specific published facts. Treat all per-car hardware overrides as estimates except explicit disc properties and documented exceptions. Do not infer measured tolerances from decimal places.
* For most estimates the family nominal dimensions and static compression come first. The engine class, valve gear, year, competition status, per-cylinder size, shift point, induction and number of paths drive the estimates of the rest. The most important family-specific values are in its network and cam mappings. A source may support only the firing order, induction, or the measurements specifically described below. An unlinked family uses the disc plus these estimates.

## Bank and interval audit

I mapped the cylinder numbers to the banks in firing order, then tested the event count, angle sum and bank populations for every engine and every car after overrides. The following identifies the exact or representative orders behind the sequences. Race suffixes inherit the same order unless listed separately. Proxy means a family analogy or a crank-layout inference. I did not find an individual factory cylinder order for every one-off, so these rows should remain provisional.

### V8s

All use 90° event intervals. For odd/even numbering, cylinders 1,3,5,7 form bank 0. For consecutive numbering, 1 through 4 form bank 0. All the ordinary cross-plane examples below have the same unordered gap set within one bank, 90, 180, 180 and 270 degrees. That provides a useful check independent of cylinder numbering. A 180° header can instead alternate the collectors even on a cross-plane engine.

| Family | Numbering and check | Event banks |
|---|---|---|
| Chevrolet 327, DZ 302, L46, L48, L98, old LS6, LT1, LT4, LT5, ZL1, 1963 racing Corvette | Odd/even, 1-8-4-3-6-5-7-2. Traditional small/big block order, including proxies for race builds. See gm, muscle, dzfia. | 01101001 |
| Buick 455, Pontiac 389, Rover V8, Chrysler 440 RB and Magnum/Six Pack, 426 Hemi, EZA/EZB | Same odd/even order. See muscle, buick (Pontiac), rover, hemi. Buick special uses the nominal 455 order. | 01101001 |
| LS1, LS1.R, LM4, **Corvette LS6**, Silverado SST and Camaro race | Odd/even 1-8-7-2-6-5-4-3, see ls. Competition and concept versions are proxies. The LS6 name also denotes a different Chevelle big block, hence the Corvette override. | 01011010 |
| 289 K, 302 Windsor, 390/427 FE | Consecutive 1-5-4-2-6-3-7-8, see fe and muscle. GT40 crossed primaries use alternating collector dispatch. | 01001011 |
| Ford Modular 4.6/5.4, Boss 290, stroked 427 Windsor, Roush Ford and Falcon XR8 | Consecutive 1-3-7-2-6-5-4-8, see mod. The last three are 351/HO-type proxies. | 00101101 |
| SHO V8 | Consecutive 1-5-4-2-6-3-7-8, see sho. Use a 60° block and even ignition. | 01001011 |
| Oldsmobile L47, Jaguar AJ-V8, AJ26S, AJ33S | L47 odd/even 1-2-7-3-4-5-6-8. Jaguar 1A-1B-4A-2A-2B-3A-3B-4B on early lettering. See northstar and jag. | 01001011 |
| Marek V8 | Provisional British V8 consecutive 1-5-4-2-6-3-7-8. The modern Vantage is unrelated. No 5.3 manual confirming phase. | 01001011 |
| Toyota 3UZ and race derivative | Odd/even 1-8-4-3-6-5-7-2. See toyotav8. Toyota 91E uses this as a cross-plane proxy only. | 01101001 |
| Nissan VK45DE and VRH35, Z and L | Odd/even 1-8-7-3-6-5-4-2. See vk, vrh, nissan. VRH order is a secondary racing reference, with Nissan V8 numbering assumed. Check actual race crank if available. | 01001011 |
| Mercedes M113, M113K, M155 and M119HL | Consecutive 1-5-4-8-6-3-7-2. See m113, benz and C11 comparison m119. | 01011010 |
| Audi BBK, BCY, Spyker C8 and Pikes Peak concepts | Consecutive 1-5-4-8-6-3-7-2. See audi, extrapolated to Audi derivatives. | 01011010 |
| R8 LMP and Bentley Speed 8 | Same order per r8 for the 3.6. Bentley is an engine-family proxy. Only one secondary order located, possible transfer from road Audi. | 01011010 |
| Lotus 918, BMW P60B40 | Consecutive 1-5-3-7-4-8-2-6 and 1-8-3-6-4-5-2-7 respectively. See lotus and BMW's flat-plane confirmation p60. | 01010101 |
| DTM A4, TT, CLK and Opel, GT108B (clkLM), Toyota R32V/R36V | Flat-plane proxy, consecutive banks as for the P60. The period Audi flat-crank precedent in gt concerns another racing engine. These specific race crank choices remain low confidence. | 01010101 |

### V10, V12, W12 and V16

* S85B50 uses BMW 1-6-5-10-2-7-3-8-4-9 with 1–5 on the first bank. The 1/6 pair shares a pin. Use 90 then 54 degrees, alternating, and two 5-1 collectors. See s85, s85ex. Dodge EWB, EWC and the race EWB use odd/even 1-10-9-4-3-6-5-8-7-2 with 54 then 90 degrees. See viper, viperphase and viper03. Each bank of either V10 still receives a pulse every 144°. Making the combined stream completely even removes a major component of their character.
* GV5 uses the 72° Judd family as an even 72° proxy. Peugeot SA35-A2 uses the 80° figure for the Evo 1 Bis (sa35). Assuming common pins gives 80/64. Other published 905 variants use 90°. Formula GT is fictional, estimated 90° V10 and even 72° split-pin equivalent. Audi's Le Mans quattro uses offset pins (quattro) so both it and the related Nuvolari use 72°. For these five I model consecutive groups 1–5 and 6–10 alternating, without claiming their exact internal order.
* Aston AM02/03/04 and BMW S70/3 use the DB9 and BMW S70 family order 1-7-5-11-3-9-6-12-2-8-4-10, 1–6 versus 7–12 (aston, bmw12). Mercedes M120, E60, Zonda race and M137/M275 proxies use 1-12-5-8-3-10-6-7-2-11-4-9 (merc12). Jaguar V12 uses 1A-6B-5A-2B-3A-4B-6A-1B-2A-5B-4A-3B (jag12). Each is alternating at 60°.
* The Northstar XV12 concept (cien) and AV-1790 use alternating 60° V12 approximations. The Speed Twelve has been reported at 75° (tvr12). The 75/45 pattern assumes shared pins without a corrective offset. These three have no verified vehicle-specific order here.
* W12 uses the VW SSP 248 order 1-12-5-8-3-10-6-7-2-11-4-9 (w12, wlayout). Group 1–6 and 7–12 by head. The narrow rows within a head are 15° apart. The effective head angle is 72° and the crank offset preserves 60° spacing.
* The Auto Union Type C is a supercharged 45° V16. The Cizeta uses two coupled flat-plane V8 sections (autounion, cizeta). I used a 45° even schedule with alternating effective banks for each. The actual phasing between the Cizeta halves and the Auto Union's internal order remain uncertain.

### Opposed, narrow and odd-fire engines

* Subaru EJ20, EJ207, EJ208, EJ20G/K/R/Y and EJ22G use 1-3-2-4, odds versus evens, giving 0011. Ignition remains every 180°. Longer exhaust paths from the far bank cause the familiar unequal pulse arrivals. Do not model this by moving spark events. The later GDB twin-scroll and Legacy EJ20Y use much smaller spread. The 2002 STI is treated as the facelift. EZ30 is 1-6-3-2-5-4 on odd/even banks, thus 010101. See ej, ej22, sti and ez.
* VW Type 1 and Type 1 (H) use 1-4-3-2 with cylinders 1/2 on one side and 3/4 opposite, giving 0110 (vw). Porsche M96 and RUF BTR, CTR and CTR2 use the Porsche flat-six order 1-6-2-4-3-5 with 1–3 versus 4–6 (porsche), giving 010101. Citroën A53 and Toyota 2U-B use opposed twins with each side firing once per 720°, 360° apart (citroen, sports).
* VW AQP, AXJ, BDB, BFH, BHE and the Beetle Cup all use 1-5-3-6-2-4, with staggered odd and even rows on one head, so physical bankseq is 000111. The paired manifolds can group 1–3 and 4–6, yielding alternating collector assignments. Keep a near/far port length difference and avoid feeding three consecutive pulses to each independent pipe by default. See vr and vrAcoustics.
* The DeLorean ZMJ-159 uses 1-6-3-5-2-4 on two consecutive groups with alternating 90/150° intervals (prv, prvbank). The other V6s assume even 120° and alternating banks. Volvo's B5234T3 fires 1-2-4-5-3 every 144° on one bank (volvo60). The S60 order matters if physical runner lengths are allocated to cylinder numbers.

## Published values, proxies, and sound-critical caveats

* The S4, RS4 and Alfa V6s use 1-4-3-6-2-5 (vagev) or 1-4-2-5-3-6 (v6alfa) and bank groups 1 through 3 versus 4 through 6. The Audi 2.7 has a 90° bank angle with even ignition.
* H22A high cam and 57 mm main diameter follow the Prelude Type S fact book (h22). The SiR pipe is the earlier 50.8 mm size and its cam timings are estimated. The first generation Insight (hondaec) has four valves per cylinder in the high mode and an integral exhaust manifold. Its low-load swirl mode is outside the scope of the switch model. The EZ30R switch at 4,000 rpm represents the upper boundary of a load-dependent range that starts at 2,000 (ezvalve, ejsw). The Dakar 6G74 speed is estimated (mitsu3).
* The SR20DE uses the PS13 factory duration and centreline data (srna) with the late intake position on later Silvias. The change with NVCS is substantial. The Lotus twin-cam timing is the standard profile for the Elan and a big-valve proxy for the Europa (lotcam). The two Fiat 500 timings distinguish F/L and R (fiat). The Rover VVC uses the long-duration end of the range (rovercam) with estimated centrelines.

Most lengths in this dataset remain estimates. Treat the values below separately from the grade for the whole engine row.

* Honda's Civic and Integra Fact Books (honda16, honda18) give the B16A/B and early B18C Type R high-lobe events at 1 mm. The later Japanese Integra header and inlet change are model-year overrides. B18C5 uses the B18C family with the US brochure's wide-open-throttle crossover (honda18us). Use the JDM AP1 5,850 rpm switch from ap1. Its stainless 4-2-1, common pre-chamber and two final cans are documented in honda20. The AP1 high-cam events are inferred from secondary measurements (ap1cam). Assuming symmetrical lobes at 1 mm, durations 247/243 and centres 98/100 give 25.5/41.5/41.5/21.5. Treat AP2 as an AP1 proxy. The C30A high figures follow Honda's 1991 manual-transmission press table (nsx). C32B uses these as a proxy with the revised tubular exhaust documented in nsx32.
* Mitsubishi's 4G92 and 6A12 high-lobe events come from the 4G9 and 6A1 workshop manuals (mits92, fto). These are long advertised profiles. For FTO GR the low profile is a proxy. The 4G63 uses the Evo VIII workshop events (mitsubishi). The cast manifold and 60.5 mm tube follow Motorsport Australia's RS form (evo8). Later Evos have divided scrolls, represented by 4-2-1 routing, not necessarily a long tubular header. The 6G72 turbo and non-turbo profiles differ on the exhaust side (gto). US VR-4 boost is used as a proxy for the 1995–98 cars (gt3000).
* Subaru's two-litre turbo service data (ejfsm, **PDF page 862**, not the earlier 2.5-litre chapter) confirm the 1-3-2-4 order and provide a 10/50/53/7 timing proxy for the early EJ and STI. JDM cam and boost calibration can differ. The exact length imbalance is estimated. A low spread must still allow bank-specific routing.
* TOMEI's factory tables (sr, rb, rb20) give duration and centreline. I used symmetric opening and closing about each centreline. The 1990 Skyline Group N form (gtrfia, page 3) independently confirms 7/53/63/**−7**, with 0.45/0.38 mm theoretical clearance. The R32/R33 65 mm outlet opening is not a measured OD (gtrEx). A six-throttle RB26 and two exhaust groups of three are important even with a common tailpipe. SR20DET S14/15 uses the unadvanced high-speed NVCS position. VG30DETT uses 480 mm intake runners and the high-rpm NVCS-off position (vg). The VQ35DE outlets are documented by Nissan (z350), but the branch dimensions are estimated.
* Toyota's New Car Features tables (toyota) give 2JZ-GE, 2JZ-GTE and 7M-GTE events. The 2JZ-GTE timing is the export reference. The Japanese cams and VVT-i differ (jdm). Keep the Supra's two-stage turbo operation (supra4) and single main pipe. The stock 7M pressure is a baseline for the Turbo A (supra3). The 1JZ base is the early twin, with a single on the later Chaser. GT4's US GS300 and SC300 labels have turbo engine data from the corresponding Japanese cars. Their induction and SC displacement overrides follow the disc. In contrast, the F22C1 entry uses the actual 2.157 L US engine while keeping the disc rpm and torque points unchanged.
* The 4A-GEU uses the early 4A-GEC timing as a proxy and cast manifold evidence from the AE86 form (fourag, ae86). For VVT-i use the late intake setting unless noted. 1NZ-FXE uses the early, higher-load edge of the Prius range (hybrid). The 2ZZ high position uses the late end of the published 43° phase range (vvtli). Toyota references for 1GR, 1NZ and 3UZ are tacoma, vitz and vvti. The S54 has wide VANOS travel (s54cam), so one set of angles cannot reproduce the full map.
* The 13B-T and 13B-REW primary and exhaust timings agree in Mazda's FC technical data and 2003 RENESIS comparison (rx7fc, mazda). Mazda lists the primary opening **after** TDC. The RX-8 side-exhaust closing edge at 3° ATDC is especially different from the turbo's 48°. The four-port version is a separate override. For R26B, Mazda's paper (r26, pp. 3–6) confirms eccentricity, radius and compression and a continuously telescoping intake. The static runner estimate is at high rpm. A dynamic approximation can add 175 mm below 6,000 rpm, about 125 at 7,000, 25 at 8,000 and zero by 8,500. The slide takes about 0.5 s end to end. These offsets are measured from Mazda's chart. This is a geometry change, not a second firing frequency.
* The period Z/28 homologation (dzfia pages 10–12) supplies 11:1, the iron manifolds and large opening/closing figures at 0.025 inch cold checking clearance. Degrees and arcminutes were converted to decimal degrees. The 289 and 427 Cobra book (fe pp. 53, 55) uses 0.008/0.010 and 0.006/0.008 inch opening/closing checks respectively. These events include the ramps. A rectangular open valve for that entire duration will grossly exaggerate overlap. For L24 the Nissan HLS30 form (l24 p. 6) gives 16/52/54/14 at 0.25/0.30 mm cold and a cast exhaust manifold. The Mazda B6 timing follows the workshop reference indexed by mx5.
* S85 equal-length five-into-one routing follows BMW (s85ex). The 2003 Viper has paired catalyst stages, an H connection and crossed outlet pipes for its side exits (viper03). Crossed physical tubes alone are not an acoustic X. The M3 H is supported by s54. The 56 mm E46 and 68 mm RX-8 are Group 3E recognition figures before the first silencer (e46, mazda8). On the E36 Group N sheet (bmw36) the inlet is 64 mm and the twin through pipes 60 mm, while the Australian E36 form says 56. The nominal main path uses 60 mm. Other local section changes occur on the Peugeot 106 (peugeot), ST205 (st205) and EP3 (ep3). A single OD cannot describe an entire stepped system. F4R uses the Clio extension dimensions (clio). American and Japanese versions can have different catalyst counts.
* Marker count is never used as proof of a real crossover. A separate path per side with single-bank pulse gaps preserves the cross-plane sound until the mixing point. A Y or X should mix pressure with path delay, and the same two bank signals copied independently to each speaker will not provide that delay.

* Nissan's 1978 L28 timing table (l28, EM-11/12) agrees with the L24 sheet. The SR20VE uses P12 high-lobe durations and centres from a secondary transcription (vvl). Both VQ30DETT cars have official 93 × 73.3 mm dimensions and parallel turbos (vq03, vq04). Toyota's 3S-GE data (s3 p.18) distinguish the early engines at 9.2 and 10.1 compression. The BEAMS versions are proxies. The 1ZZ uses the late end of VVT-i travel (zz1 p.2).
* Mazda BP cams use a 0.003 inch secondary table (bp) with separate 1998 timings. Treat the later variable BP-VE as a BP-4WT proxy. The Clio V6 phase 2 has a compact intake and 11.4 compression with precats and main catalysts (clio6, clio6spec). The inlet air cleaner capacity reported there is separate from the plenum.
* The Ram 1500 has an original Y and single extension pipe (ram). The BTR gets a twin exit after its single turbo (btr) and the CTR2 gets a common oval exit (ctr2tip). Actual lengths and the precise location of the CTR2 merge remain unknown.


## Reference links

- [10agd](<https://filecache.mediaroom.com/mr5mr_mazdaca/210703/download/Mazda_Rotary%20Press_Information%202017.pdf#page=19>) · filecache.mediaroom.com
- [10awebj](<https://www2.jsae.or.jp/autotech/category9/9-3/>) · www2.jsae.or.jp
- [1gfe](<https://manuals.plus/m/226e96549d4985dfc909ba0720755883098943f9141aa70a88c64de526978177.pdf#page=26>) · manuals.plus
- [1sz2nz](<https://www.jdmfsm.info/Auto/Japan/Toyota/Yaris/XP90%20Yaris%20Vitz%20%282005-2011%29/2005-2008%20Yaris%20KSP90%20NCP90%20NCP91%20NCP92%20NCP93%20SCP90%20Service%20Manual%20General%20%28RM00S5E%29/rm00s5e/ncf/pdf/nm00s1e/m_eg_0105.pdf#page=2>) · www.jdmfsm.info
- [1szfe](<https://www.motorgrail.com/features/toyota-type-a-and-sz-engines/>) · www.motorgrail.com
- [2JZegr](<https://www.engine-specs.net/toyota/2jz-gte.html>) · www.engine-specs.net
- [2jzcams](<https://www.2jzgarage.com/2012/02/2jzgte-vvti-information/>) · www.2jzgarage.com
- [2jzmanifold](<https://www.trust-power.com/products/turbo/2jz_gte_prokit>) · www.trust-power.com
- [2tg](<https://motor-car.net/links/959-toyota/11806-celica-1st-gen-1970-77>) · motor-car.net
- [3sfecam](<https://www.jdmfsm.info/Auto/Japan/Toyota/Carina%20ED/T180%20Carina%20ED%20%281989-1993%29/1989-1992%20Carina%20ED%20ST180%20ST181%20ST182%20ST183%20Service%20Manual%20JDM%20JP%20%2862315%29/ncf/61379/001.pdf#page=21>) · www.jdmfsm.info
- [4ag20](<https://toysport.com/webpages/Techinfo/Enginemod/4ag_tech_notes.html>) · toysport.com
- [4agze1986](<https://www.toyota-global.com/company/history_of_toyota/75years/vehicle_lineage/car/id60000661/>) · www.toyota-global.com
- [4efte](<https://www.ukstarletowners.com/topic/64457-timing-up-5e-correctly/>) · www.ukstarletowners.com
- [4g32](<https://www.mitsubishi-motors.com/en/brand/motorsports/wrc/1967-1977/>) · mitsubishi-motors.com
- [5efhesera](<https://toyota.jp/ucar/catalog/brand-TOYOTA/car-SERA/199312/1012437/>) · toyota.jp
- [5mgespec](<https://charm.li/Toyota/1984/Celica%20Supra%20L6-2759cc%205M%20Ser/Repair%20and%20Diagnosis/Technical%20Service%20Bulletins/All%20Technical%20Service%20Bulletins/Vehicle%20-%20Specifications/Model%2C%20Dimensions%2C%20Weight%2C%20Engine%2C%20Ignition%2C%20Valve%2C%20Cooling%2C%20Fuel%2C%20Lubrication%2C%20Electrical/>) · charm.li
- [5mgvalves](<https://www.toyota-global.com/company/history_of_toyota/75years/text/leaping_forward_as_a_global_corporation/chapter2/section1/item1_a.html>) · www.toyota-global.com
- [910carb](<https://www.lotusespritworld.com/ERoadtests/87TurboHC_Fastlane.html>) · www.lotusespritworld.com
- [95ford](<https://au.motorsport.com/wrc/news/ford-focus-world-rally-car-update-98-11-25/1733248/>) · au.motorsport.com
- [A112cam](<https://www.iw1axr.eu/manuali_uso/A112E%20A112%2070HP%20stampato%20n%2088798266%20X%201977.pdf#page=64>) · iw1axr.eu
- [A160Merc](<https://www.mercedesman.ru/en/A-Class/W168/power/engine/specifikacii-dvigateley>) · www.mercedesman.ru
- [Alfaengine](<https://www.ultimatecarpage.com/car/756/Alfa-Romeo-155-V6-TI-DTM.html>) · www.ultimatecarpage.com
- [B18ch](<https://global.honda/jp/news/1998/4980129-1.html>) · global.honda
- [BMWETCC](<https://www.press.bmwgroup.com/global/article/detail/T0002374EN/51st-grand-prix-macau-guia-race-technical-specifications-bmw-320i-etcc-2004>) · www.press.bmwgroup.com
- [BMWN526](<https://www.press.bmwgroup.com/asia/article/detail/T0048254EN/the-new-bmw-3-series>) · www.press.bmwgroup.com
- [Bdt2100](<https://www.raceenginetechnology.com/Suppliers/Rallying-to-the-cause>) · www.raceenginetechnology.com
- [BenzPatent86](<https://group.mercedes-benz.com/company/tradition/company-history/1885-1886.html?r=dai>) · group.mercedes-benz.com
- [CX7engine](<https://newsroom.mazda.com/en/publicity/release/2006/200612/061219.html>) · newsroom.mazda.com
- [CivicZC](<https://alt-style.co.jp/user/hondaracinggallery/1987_3/01/>) · alt-style.co.jp
- [ClioV6citroen](<https://c5club.cz/articles/overal-c5-informations/engines/motorizace>) · c5club.cz
- [DTM991](<https://dtm.com/en/news/Cult-classic-with-DTM-DNA-Mercedes-Benz-EVO-II>) · dtm.com
- [DaihEF](<https://u-catch.daihatsu.co.jp/php/catalog/type/model/grade/index.php?baitai=iphone&cat_id=5001368>) · u-catch.daihatsu.co.jp
- [DaihEFz](<https://gazoo.com/catalog/maker/DAIHATSU/MOVE/199508/5001987/>) · gazoo.com
- [Daimler1886](<https://auta5p.eu/lang/en/katalog/auto.php?idf=Daimler-Motorkutsche-3770>) · auta5p.eu
- [Eagleesi](<https://www.jdmfsm.info/Auto/Japan/Mitsubishi/Eclipse/D30%20Eclipse%20Talon%20%281995-1999%29/1995%20Eclipse%20D30%20Technical%20Information%20Manual/eclipse.pdf#page=23>) · jdmfsm.info
- [Escortmax](<https://tech-racingcars.wikidot.com/ford-escort-mk-v-wrc>) · tech-racingcars.wikidot.com
- [F20h](<https://global.honda/jp/tech/engine/car/F20C_S2000_vtec/?from=techtop_all>) · global.honda
- [F5Rspec](<https://www.autodata1.com/en/car/renault/megane/megane-i-coupe-phase-ii-1999-20-ide-16v-140-hp>) · autodata1.com
- [FJ24silvia](<https://www2.nissan.co.jp/HERITAGE/DETAIL/286.html>) · www2.nissan.co.jp
- [FocusST170](<https://www.terminator-cobra.com/SVT%20Training%202003.pdf#page=93>) · terminator-cobra.com
- [Ford13](<https://workshop-manuals.com/ford/ka_1997_09.1996/mechanical_repairs/3_powertrain/303_engine/303-01a_engine_1.3l_endura-e_%28hcs%29/specifications/>) · workshop-manuals.com
- [FordFPV](<https://australiancar.reviews/fpv-f6-270-turbo-engine/>) · australiancar.reviews
- [FordZfocus](<https://www.fastcar.co.uk/tuning-tech-guides/focus-rs-mk1-buying-guide/>) · fastcar.co.uk
- [GTAGIU](<https://auta5p.eu/lang/en/katalog/auto.php?idf=Alfa-Romeo-Giulia-Sprint-Speciale-30129>) · auta5p.eu
- [GTR400r](<https://supercarnostalgia.com/blog/nissan-r33-skyline-gtr-nismo-400r>) · supercarnostalgia.com
- [GtiEG](<https://www.volkswagen-newsroom.com/en/golf-1-gti-19761983-19498>) · volkswagen-newsroom.com
- [H1300eng](<https://global.honda/jp/news/1970/4700209.html>) · global.honda
- [H600classic](<https://www.honda.co.jp/sportscar/sportscar/S500-600-800/1964-03/>) · www.honda.co.jp
- [HaccordC](<https://hondanews.com/en-US/honda-automobiles/releases/release-a9f4864f8d6804f862e87c004c34ca83-1990-honda-accord-introduction>) · hondanews.com
- [Helement](<https://hondanews.com/en-US/releases/release-a210260c9e9f42523fce50004c34c6b4-2003-honda-element-specifications>) · hondanews.com
- [HfitL15](<https://global.honda/jp/news/2002/4020912-fit.html>) · global.honda
- [JDMca18](<https://gazoo.com/catalog/maker/NISSAN/SILVIA/198805/1502060/>) · gazoo.com
- [LC2](<https://www.gnxregistry.org/About-the-GNX/Performance-Mods>) · www.gnxregistry.org
- [MitsiT03](<https://www.mitsubishi-motors.com/content/dam/com/ir_en/pdf/anual/annual2006.pdf#page=17>) · www.mitsubishi-motors.com
- [N46B20BMW](<https://www.press.bmwgroup.com/united-kingdom/article/detail/T0020695EN_GB/bmw-at-the-2004-paris-motor-show>) · www.press.bmwgroup.com
- [N52B30dest](<https://ia801005.us.archive.org/11/items/BMWTechnicalTrainingDocuments/ST502%20E90%20Complete%20Vehicle/04_E90%20Powertrain.pdf#page=5>) · ia801005.us.archive.org
- [NISU20](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/datsun_2000_roadster.html>) · www.nissan-global.com
- [NISZ18](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/datsun_bluebird_1800sss_1979.html>) · www.nissan-global.com
- [NisCR14](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/465_march_14e.html>) · www.nissan-global.com
- [NisG1](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/prince_skykine_1500.html>) · www.nissan-global.com
- [NisG7](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/prince_skyline_2000gt.html>) · www.nissan-global.com
- [NisGB4](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/princeskylinesports.html>) · www.nissan-global.com
- [NisL16](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/datsun_bluebird_1600sss_coupe.html>) · www.nissan-global.com
- [NisMMr](<https://motorgrail.com/profiles/nissan-micra-k12/>) · motorgrail.com
- [NisR](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/369_silvia.html>) · www.nissan-global.com
- [NisVG30](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/nissan_300ZX_50th.html>) · www.nissan-global.com
- [Opelts](<https://autocatalogarchive.com/wp-content/uploads/2019/02/Vauxhall-VX220-2004-UK.pdf#page=12>) · autocatalogarchive.com
- [P54gear](<https://www.italiaspeed.com/news_2003_touringcars/news_005etcc_preview.html>) · www.italiaspeed.com
- [ProwlerV6](<https://www.auto-brochures.com/makes/Chrysler/Prowler/Chrysler_US%20Prowler_2001.pdf#page=4>) · auto-brochures.com
- [PugGTI206](<https://www.media.stellantis.com/at-de/peugeot/press/peugeot-206-rc-vier-sessel-fur-ein-halleluja>) · media.stellantis.com
- [RSCtoyota](<https://media.toyota.co.uk/wp-content/uploads/sites/5/2021/04/1324550632RSC_ruggedsportcoupe_concept.pdf#page=1>) · media.toyota.co.uk
- [Rena5](<https://www.autoblog.gr/wp-content/uploads/2019/07/21230358_RENAULT_A_TURBO_SAGA_FOR_40_YEARS.pdf#page=11>) · www.autoblog.gr
- [Rena5tech](<https://cdn.group.renault.com/ren/master/renault-classic/tools-and-services/Renault5TURBO.pdf.asset.pdf/d687c20fd2.pdf#page=8>) · cdn.group.renault.com
- [RenaMaxi](<https://www.renault5turbo.de/site/documents/MaxiPM.pdf#page=6>) · www.renault5turbo.de
- [RenaMaxifrench](<https://mescaisses.fr/france/renault/1980-1985-renault-r-5-turbo/en-bref/>) · mescaisses.fr
- [S13camS](<https://www.zonedatsun.fr/wp-content/uploads/2019/04/NISSAN-N13-PULSAR-EXA-2.pdf#page=113>) · www.zonedatsun.fr
- [S500eng](<https://global.honda/jp/guide/history-digest/75years-history/chapter3/section2_8/>) · global.honda
- [S600Form](<https://historicdb.fia.com/sites/default/files/car_attachment/1600926601/homologation_form_number_177_group_gt.pdf>) · historicdb.fia.com
- [S800comp](<https://historicdb.fia.com/sites/default/files/car_attachment/1601048701/homologation_form_number_549_group_3.pdf#page=9>) · historicdb.fia.com
- [S800rsc](<https://www.honda.co.jp/auto-archive/s800/1968/coupe_sy.html>) · www.honda.co.jp
- [SLK230max](<https://www.theautochannel.com/news/date/19970105/196.html>) · www.theautochannel.com
- [SRT4muff](<https://www.caranddriver.com/reviews/a15135877/dodge-neon-srt-4-road-test/>) · caranddriver.com
- [SRT4reso](<https://www.netcarshow.com/dodge/2003-srt4/>) · netcarshow.com
- [TU5J4cam](<https://historicdb.fia.com/sites/default/files/car_attachment/1601045701/homologation_form_number_5565_group_a.pdf#page=141>) · historicdb.fia.com
- [VWAEG](<https://www.notice-facile.com/en/manual/2222704/volkswagen%2Bnew-beetle-1999-2003>) · notice-facile.com
- [VWAFK](<https://www.volkspage.net/technik/ssp/ssp/SSP_201.pdf#page=23>) · volkspage.net
- [VWAUA](<https://www.volkspage.net/technik/ssp/ssp/SSP_240.pdf#page=15>) · volkspage.net
- [Vag1p8](<https://www.golfiv.fr/viewtopic.php?f=10&start=25&t=562&view=print>) · www.golfiv.fr
- [VagAPX](<https://www.audiworld.com/model/tt/06/TTC%20turbo%20tech.pdf#page=1>) · www.audiworld.com
- [VagGTI](<https://australiancar.reviews/vw-mk-5-golf-gti-ea113-axx-bwa-bpy-cawb-engines/>) · australiancar.reviews
- [VagSSP](<https://www.volkspage.net/technik/ssp/ssp/SSP_207.pdf#page=27>) · www.volkspage.net
- [VanosM54Z](<https://autotechnika.hu/data/file/1724/10266%2C34-39#page=5>) · autotechnika.hu
- [a1275cam](<https://sd0d1cc7aeff5f989.jimcontent.com/download/version/1601209067/module/12815555887/name/Mini%20Cooper%20Workshop%20Manual%201971_compressed.pdf#page=35>) · sd0d1cc7aeff5f989.jimcontent.com
- [a4dtm](<https://www.ultimatecarpage.com/spec/1823/Audi-A4-DTM--R9-.html>) · www.ultimatecarpage.com
- [accent01](<https://tech-racingcars.wikidot.com/hyundai-accent-lc-wrc2>) · tech-racingcars.wikidot.com
- [accentwrc](<https://www.carenthusiast.com/news2509/hyundai2.htm>) · carenthusiast.com
- [ae86](<https://historicdb.fia.com/sites/default/files/car_attachment/1601066401/homologation_form_number_5179_group_n.pdf#page=5>) · historicdb.fia.com
- [alfaV6](<https://www.ultimatecarpage.com/spec/756/Alfa-Romeo-155-V6-TI-DTM.html>) · www.ultimatecarpage.com
- [alpine](<https://www.ultimatecarpage.com/spec/12/Alpine-A110-1600-S.html>) · ultimatecarpage.com
- [ap1](<https://www.honda.co.jp/factbook/auto/s2000/199904/013.html>) · honda.co.jp
- [ap1cam](<https://www.s2ki.com/forums/s2000-naturally-aspirated-forum-213/does-anyone-know-valve-timing-events-1139949/>) · s2ki.com
- [ap2](<https://hondanews.com/en-US/releases/2004-honda-s2000-powertrain>) · hondanews.com
- [ar147](<https://www.media.stellantis.com/uk-en/alfa-romeo/press/new-performance-diesel-for-alfa-147>) · media.stellantis.com
- [arGTA](<https://historicdb.fia.com/sites/default/files/car_attachment/1606233601/homologation_form_number_1395_group_t.pdf#page=1>) · historicdb.fia.com
- [arspider](<https://auta5p.eu/lang/en/katalog/auto.php?idf=Alfa-Romeo-Giulia-1600-Spider-Duetto-366>) · auta5p.eu
- [aston](<https://aston1936.com/wp-content/uploads/2016/08/workshop-manual-sections-pertaining-to-changing-the-coil-packs-and-spark-plugs-on-an-aston-martin-db9.pdf#page=1>) · aston1936.com
- [audi](<https://www.australiancar.reviews/audi-b6-b7-s4-bbk-v8-engine/>) · australiancar.reviews
- [audiq](<https://www.sealtd.net/quattro/ishamresearch/quattro/ur_quattro/10v_engine/00-1.html>) · www.sealtd.net
- [audiqboost](<https://www.quattro.ca/Urq/urq-IST-MaintAdj.pdf#page=12>) · www.quattro.ca
- [autounion](<https://transfer.franzis.de/download/20510-8_Motor-Klassiker.pdf#page=92>) · transfer.franzis.de
- [av3](<https://afvdatabase.com/usa/pics/m47patton/m47patton.html>) · afvdatabase.com
- [avangle](<https://official.bankspower.com/project/custom-projects/jay-lenos-tank-car/jay-gale-hey-can-banks/>) · official.bankspower.com
- [beat](<https://www.honda.co.jp/factbook/auto/BEAT/19910515/be91-013.html>) · honda.co.jp
- [benz](<https://motor-car.net/component/content/article/20016-mercedes-m119?Itemid=101&catid=1199>) · motor-car.net
- [bmw12](<https://bmwtechinfo.bmwgroup.com/tech_training_manual/ST501%20Engine%20Technology.pdf#page=41>) · bmwtechinfo.bmwgroup.com
- [bmw36](<https://historicdb.fia.com/sites/default/files/car_attachment/1656064801/homologation_form_number_5562_group_n.pdf#page=4>) · historicdb.fia.com
- [bmwm31](<https://www.bmwgroup-classic.com/en/models/bmw-classics/product-description-page.ad-45-1.bmw-2002-turbo.html>) · www.bmwgroup-classic.com
- [bmwspec](<https://bmwtechinfo.bmwgroup.com/tech_training_manual/ST709%204th%20Generation%20M3%20Complete%20Vehicle.pdf#page=56>) · bmwtechinfo.bmwgroup.com
- [bp](<https://www.fordlaser.com/forum/viewtopic.php?f=6&start=15&t=82677>) · fordlaser.com
- [btr](<https://porschecarshistory.com/wp-content/old/lib/magazines/911C/2016/2016-06-07.pdf#page=36>) · porschecarshistory.com
- [buick](<https://edelbrock-instructions-v1.s3.amazonaws.com/edelbrock/7157.pdf#page=3>) · edelbrock-instructions-v1.s3.amazonaws.com
- [c1split](<https://hdpaintcode.com/files/1954-chevrolet-corvette-vehicle-information-kit.pdf#page=9>) · hdpaintcode.com
- [ca16timing](<https://www.jdmfsm.info/Auto/Japan/Nissan/Sunny/N13%20Sunny%20Pulsar%20%281986-1992%29/1989%20Pulsar%20N13%20Service%20Manual%20%28SM9E-0N13U0%29/Pulsar_1989_FSM.pdf#page=169>) · www.jdmfsm.info
- [ca180timing](<https://sr20tuning.net/wp-content/uploads/2016/08/s13_180sx_ca18det_english.pdf#page=326>) · sr20tuning.net
- [calibra54](<https://www.opelpost.com/04/2021/opel-international-touring-car-championship/>) · www.opelpost.com
- [carl](<https://supercarnostalgia.com/blog/lotus-carlton-omega>) · supercarnostalgia.com
- [cbcar](<https://www.carandclassic.com/l/C1964822>) · www.carandclassic.com
- [cg13](<https://toyota.jp/ucar/catalog/brand-NISSAN/car-MARCH/199801/1502928/>) · toyota.jp
- [chev54](<https://www.earlycorvettes.com/corvettesite/techtips/54manual/1954manual.pdf#page=68>) · www.earlycorvettes.com
- [cien](<https://www.auto123.com/en/news/gms-northstar-xv12-engine-future-technologies-in-a-compact-fuel-efficient-package/21551/>) · auto123.com
- [citroen](<https://bchac.com.au/files/FebMar24News.pdf#page=8>) · bchac.com.au
- [citytur](<https://global.honda/jp/news/1983/4831026.html>) · global.honda
- [civic79](<https://global.honda/jp/news/1979/4790718.html>) · global.honda
- [cizeta](<https://www.caranddriver.com/features/g15380954/the-10-most-unusual-production-car-engines-of-all-time/>) · caranddriver.com
- [cizetabore](<https://cizetaautomobile.com/supercar/>) · cizetaautomobile.com
- [cizetaphys](<https://www.caranddriver.com/reviews/a33955185/1989-cizeta-moroder-v16t-drive/>) · www.caranddriver.com
- [clio6](<https://iol.co.za/dailynews/motoring/2005-03-14-the-engine-hey-it-just-thrives-on-revs/>) · iol.co.za
- [clio6spec](<https://turborenault.co.uk/t/review-phase-2/76010>) · turborenault.co.uk
- [clio](<https://historicdb.fia.com/sites/default/files/car_attachment/1601043001/homologation_form_number_5616_group_n.pdf#page=11>) · historicdb.fia.com
- [clkLM](<https://en.wikipedia.org/wiki/Mercedes-Benz_CLK_LM>) · en.wikipedia.org
- [clkdtm](<https://www.ultimatecarpage.com/spec/1295/Mercedes-Benz-CLK-DTM.html>) · www.ultimatecarpage.com
- [conceptclix](<https://www.hyundai.com/worldwide/en/company/innovation/design/concept-car/2001/2001-clix>) · hyundai.com
- [cr12j](<https://history.nissan.co.jp/MARCH/K12/0508/GRADE/main3.html>) · history.nissan.co.jp
- [cr14cam](<https://jdmfsm.info/Auto/Japan/Nissan/Micra/K12%20Micra%20%282002-2005%29/2005%20Micra%20K12%20Service%20Manual/EM.pdf#page=94>) · jdmfsm.info
- [cr14j](<https://history.nissan.co.jp/CUBE/Z11/0505/GRADE/main3c.html>) · history.nissan.co.jp
- [ctr2](<https://www.ultimatecarpage.com/spec/7967/RUF-CTR2.html>) · ultimatecarpage.com
- [ctr2tip](<https://www.hagerty.co.uk/articles/this-ruf-ctr2-is-a-twin-turbo-993-like-no-other/>) · hagerty.co.uk
- [ctr](<https://www.ultimatecarpage.com/spec/7972/Ruf-CTR-Yellowbird.html>) · ultimatecarpage.com
- [daihEFt](<https://gazoo.com/catalog/maker/DAIHATSU/MOVE/199508/5002052/>) · gazoo.com
- [daihatsuejde](<https://toyota.jp/ucar/catalog/brand-DAIHATSU/car-STORIA/199802/5001207/>) · toyota.jp
- [daimlerengine](<https://ocw.u-tokyo.ac.jp/lecture_files/eco_01/5/notes/ja/J_ba1_5.pdf#page=10>) · ocw.u-tokyo.ac.jp
- [delta1991](<https://www.avtoitalia.ru/katalog/Lancia%20delta/Vol%202/08%20-%20Evo%201%20Technical%20Data.pdf#page=14>) · www.avtoitalia.ru
- [dnx](<https://hondanews.com/en-US/releases/release-8e8dae6872c0ab0095ad2e004c34c73d-acura-dn-x-concept-sports-sedan-highlights>) · hondanews.com
- [dsm](<https://www.jdmfsm.info/Auto/Japan/Mitsubishi/Eclipse_Talon_Laser/Manuals/1990-1994/1990-1994%20Service%20Manuals/OVERHAUL/ENGINE/ENGINE.PDF#page=133>) · www.jdmfsm.info
- [dtmop](<https://www.ultimatecarpage.com/spec/1326/Opel-Astra-V8-Coupe.html>) · www.ultimatecarpage.com
- [dz](<https://www.hprengines.com/uploads/2/7/4/5/2745655/comp_cams_master_reference.pdf#page=148>) · hprengines.com
- [dzfia](<https://historicdb.fia.com/sites/default/files/car_attachment/1601060401/homologation_form_number_5293_group_1.pdf#page=11>) · historicdb.fia.com
- [e36](<https://motorsport.org.au/wpblob0fe832abcb/wp-content/uploads/docs/default-source/sporting-technical/group-3e/3-19-015-bmw-e36-m3-3-2.pdf?x14021=#page=3>) · motorsport.org.au
- [e46](<https://motorsport.org.au/wpblob0fe832abcb/wp-content/uploads/docs/default-source/sporting-technical/group-3e/3-18-007-bmw-e46-m3.pdf?x14021=#page=3>) · motorsport.org.au
- [e5v](<https://www.honda.co.jp/factbook/auto/CIVIC/19830922/cv83-059.html>) · honda.co.jp
- [eclipse](<https://tearstone.com/eclipsefsm/2006_PS24S_MMNA_TIM/GR00003600-13B.pdf#page=10>) · tearstone.com
- [ej22](<https://en.wikipedia.org/wiki/Subaru_EJ_engine>) · en.wikipedia.org
- [ej](<https://www.tunedbyshawn.com/pages/haltech-kb/ej20-engine>) · tunedbyshawn.com
- [ejfsm](<https://project-car.net/wp-content/uploads/2020/03/2002-impreza-service-manuals.pdf#page=862>) · project-car.net
- [ejsw](<https://www.australiancar.reviews/subaru-ez30r-engine/>) · australiancar.reviews
- [ep3](<https://historicdb.fia.com/sites/default/files/car_attachment/1601041801/homologation_form_number_5646_group_n.pdf#page=4>) · historicdb.fia.com
- [escudo](<https://www.vecarz.com/blog/suzuki-escudo-hillclimb>) · vecarz.com
- [evo190M](<https://service.mercedesclubs.de/index.php?catid=401&id=710%3A190e25-16evo-2&view=article>) · service.mercedesclubs.de
- [evo8](<https://motorsport.org.au/wpblob0fe832abcb/wp-content/uploads/docs/default-source/sporting-technical/group-3e/3-09-029-mitsubishi-lancer-evo-8-rs.pdf?x41820=#page=3>) · motorsport.org.au
- [evo](<https://www.maperformance.com/blogs/maperformance-blog/76954563-atp-turbos-new-evo-stock-location-bolt-on-turbo-hotness>) · maperformance.com
- [ew10](<https://www.peugeot206cc.co.uk/repair-206/206/info/gb/b1bbm7k3.htm>) · peugeot206cc.co.uk
- [ez](<https://cdn.dealereprocess.org/cdn/servicemanuals/subaru/2002-outback.pdf#page=441>) · cdn.dealereprocess.org
- [ezgeo](<https://www.subaru.co.jp/en/ir/library/pdf/ar/ar_2008e.pdf#page=23>) · subaru.co.jp
- [ezvalve](<https://www.subaru.co.jp/en/csr/report/pdf/2005/e_all.pdf#page=71>) · subaru.co.jp
- [f3timing](<https://a1.myautoworld.com/4820>) · a1.myautoworld.com
- [f5rf](<https://ogst.ifpenergiesnouvelles.fr/articles/ogst/pdf/2009/03/ogst08099.pdf#page=6>) · ogst.ifpenergiesnouvelles.fr
- [f6a](<https://www.suzuki.co.jp/suzuki_digital_library/pdf/1_auto/cappuccino/60.pdf#page=1>) · suzuki.co.jp
- [fdboost](<https://www.rx7club.com/3rd-generation-specific-1993-2002-16/faq-3rd-gen-other-useful-links-68640/>) · rx7club.com
- [fe](<https://www.chuckcobra.com/cobra-manuals/images-cobra-manuals-pages/427%20owners%20manual.pdf#page=53>) · chuckcobra.com
- [fiat2](<https://manuals.plus/m/07ca0e2e334b750cc11451de150d97728c60b21eec2978184bb6788d613d7948.pdf#page=92>) · manuals.plus
- [fiat](<https://workshop-manuals.com/fiat/500-classic/technical_data_and_wiring_diagrams/valve_timing/fiat_500_valve_timing_figures/>) · workshop-manuals.com
- [ford116e](<https://historicdb.fia.com/sites/default/files/car_attachment/1601072702/homologation_form_number_5024_group_1.pdf#page=13>) · historicdb.fia.com
- [fordST170](<https://xr793.com/wp-content/uploads/2024/01/2002-Ford-Focus-SVT.pdf#page=8>) · xr793.com
- [formula04](<https://global.honda/en/technical-review/PDF/F1-SP2/F1-SP_42e.pdf#page=2>) · global.honda
- [fourag](<https://charm.li/Toyota/1986/Corolla%20Sport%20RWD%20L4-1587cc%201.6L%20DOHC%20%284A-GE%29/Repair%20and%20Diagnosis/Maintenance/Tune-up%20and%20Engine%20Performance%20Checks/Technical%20Service%20Bulletins/All%20Technical%20Service%20Bulletins/Vehicle%20-%20Specifications/Model%2C%20Dimensions%2C%20Weight%2C%20Engine%20and%20Ignition/>) · charm.li
- [fq1](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/skyline_2000_Turbo_RS_Intercooler.html>) · nissan-global.com
- [fto](<https://tech.mirage-performance.com/Manuals/FTO/6A1_Engine_Manual.pdf#page=3>) · tech.mirage-performance.com
- [g6ba](<https://sportiveshyundai.fr/wp-content/uploads/bsk-pdf-manager/2019/09/2.B-Engine-Mechanical-System-G6BA.pdf#page=2>) · sportiveshyundai.fr
- [ginetta4](<https://www.motorsportmagazine.com/archive/article/april-1964/42/the-ginetta-g4-1500/>) · motorsportmagazine.com
- [gm](<https://www.torquesheet.com/specs/chevrolet/327/firing-order>) · torquesheet.com
- [gsxr](<https://www.globalsuzuki.com/globalnews/2001/1024_2.html>) · www.globalsuzuki.com
- [gt3000](<https://stealth316.com/2-freeboost.htm>) · stealth316.com
- [gt40](<https://www.gt40s.com/threads/engine-for-superformance.19154/page-2>) · gt40s.com
- [gt](<https://www.motorsportmagazine.com/articles/sports-cars/le-mans/audis-engine-guru-retires-ulrich-baretzky-on-3-decades-of-ingenuity/>) · motorsportmagazine.com
- [gt_r](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/skyline_gt-r_1989.html>) · nissan-global.com
- [gtasp](<https://www.heritagehubitaly.com/en-uk/heritage/stories/alfa-romeo-spider-1600-duetto>) · heritagehubitaly.com
- [gtfrere](<https://www.roadandtrack.com/car-culture/a28257/archived-drive-mercedes-benz-clk-gtr/>) · www.roadandtrack.com
- [gto](<https://wwxw.stealth316.com/2-timing.htm>) · wwxw.stealth316.com
- [gtrEx](<https://www.gtrusablog.com/2020/04/nissan-skyline-gt-r-exhaust-outlets.html>) · gtrusablog.com
- [gtrfia](<https://historicdb.fia.com/sites/default/files/car_attachment/1601388001/homologation_5405_group_n.pdf#page=3>) · historicdb.fia.com
- [h22](<https://www.honda.co.jp/factbook/auto/PRELUDE/19961107/pr96-011.html>) · honda.co.jp
- [hemi](<https://workshop-manuals.com/dodge/ram_1500_4wd/v8-5.7l_vin_2/powertrain_management/ignition_system/firing_order/component_information/specifications/electrical_specifications/>) · workshop-manuals.com
- [hfit13](<https://www.honda.co.jp/factbook/auto/fit/200106/09.html>) · www.honda.co.jp
- [hfitgk](<https://www.honda.co.jp/factbook/auto/ODYSSEY/200310/22.html>) · www.honda.co.jp
- [hfitreview](<https://global.honda/en/technical-review/PDF/020-1/20-1_6e.pdf#page=1>) · global.honda
- [honda16](<https://www.honda.co.jp/factbook/auto/CIVIC/19970822/cv97-006.html>) · honda.co.jp
- [honda18](<https://www.honda.co.jp/factbook/auto/INTEGRA/19950824/in95-005.html>) · honda.co.jp
- [honda18us](<https://www.auto-brochures.com/makes/acura/integra/Acura_US%20Integra-R_1997.pdf#page=5>) · auto-brochures.com
- [honda20](<https://hondanews.com/en-US/releases/release-5cf69ff7f30a01d81cc648004c34c870-honda-s2000-powertrain>) · hondanews.com
- [hondaec](<https://hondanews.com/en-US/releases/release-ec3e6e9ee655323ffe1196004c34c872-honda-insight-integrated-motor-assist-2>) · hondanews.com
- [hscac](<https://hondanews.com/en-US/releases/release-874d8d02f88fd5ae5d586b004c34c466-acura-hsc-high-performance-sports-concept-to-be-displayed-at-detroit-auto-show>) · hondanews.com
- [hsr2](<https://www.cardesignnews.com/cars/ccotw-mitsubishi-hsr-ii-1989/507749>) · cardesignnews.com
- [hybrid](<https://www.mr2.com/files/mr2/techinfo/Random%20FSM%20Data/1nzfxe.pdf#page=2>) · mr2.com
- [inletcam](<https://www.media.stellantis.com/uploads/uk/UK/2011/FIAT/SPECIFICATIONS/barchetta_specs.pdf#page=1>) · www.media.stellantis.com
- [isuzu2](<https://gazoo.com/catalog/maker/ISUZU/PIAZZA/198101/990003003/>) · gazoo.com
- [isuzuTwin](<https://www.enginetechspecs.com/isuzu_g200w_technical_specs.html>) · www.enginetechspecs.com
- [isuzug](<https://web.motormagazine.co.jp/_ct/17873765>) · web.motormagazine.co.jp
- [j30head](<https://hondanews.com/en-US/releases/release-aeed80fac2ddd3a08be960004c34c6de-2003-honda-accord-overview-2>) · hondanews.com
- [j32cl](<https://hondanews.com/en-US/releases/release-04ad4e8ef38d65ed362d6c004c34c780-2003-acura-3-2-cl-and-cl-type-s-specifications>) · hondanews.com
- [jactype](<https://www.rjh-heritage.ch/index_htm_files/ServieManual_E-Type3.8_4.2_A-B.pdf#page=33>) · www.rjh-heritage.ch
- [jag12](<https://charm.li/Jaguar/1989/XJ-S%20V12-5.3L/Repair%20and%20Diagnosis/Powertrain%20Management/Computers%20and%20Control%20Systems/Description%20and%20Operation/Engine%20Management%20Overview/>) · charm.li
- [jag](<https://www.jaguarforums.com/forum/attachments/xk8-xkr-x100-17/question-about-no-start-condition-255717/ajv8-specs-222498d1645999777#page=1>) · jaguarforums.com
- [jb](<https://b-pro.ca/catalog/daihatsu/copen/detachable-top-5003587/>) · b-pro.ca
- [jbjl](<https://toyota.jp/ucar/catalog/brand-DAIHATSU/car-MIRA_TRXX/199705/5003536/>) · toyota.jp
- [jdmCam](<https://www.mkivsupra.net/topic/173541-brian-crower-cams-on-bpu/>) · www.mkivsupra.net
- [jdm](<https://jza80.de/j-spec-and-export-spec-2jz-gte-differences>) · jza80.de
- [judd](<https://www.raceenginetechnology.com/Suppliers/edl-judd-gv-52>) · raceenginetechnology.com
- [k20a](<https://www.honda.co.jp/factbook/auto/INTEGRA/200107/07.html>) · www.honda.co.jp
- [k6a](<https://www.enginedna.com/suzuki-k6a-0-66-engine/>) · enginedna.com
- [kusabiMazda](<https://www.tokyo-motorshow.com/show/2003/eng/PUBLIC/boothguide/Mazda.html>) · www.tokyo-motorshow.com
- [kusabigearbox](<https://www.goauto.com.au/future-models/mazda/mx-5/first-look-ibuki-previews-next-mx-5/2003-10-15/10080.html>) · www.goauto.com.au
- [l16ssstiming](<https://www.bluehandsvideo.com/uploads/4/4/3/5/4435437/service_manual_model_l16___l18_series_engines.pdf#page=55>) · www.bluehandsvideo.com
- [l24](<https://historicdb.fia.com/sites/default/files/car_attachment/1601076601/homologation_form_number_3023_group_3.pdf#page=6>) · historicdb.fia.com
- [l28](<https://jdmfsm.info/Auto/Japan/Nissan/Z/S30%20Datsun%20240Z%20260Z%20280Z%20%281971-1978%29/1978%20280Z%20S30%20Service%20Manual/EM%20Engine%20Mechanical.pdf#page=11>) · jdmfsm.info
- [lanc1992](<https://tech-racingcars.wikidot.com/lancia-delta-hf-integrale>) · tech-racingcars.wikidot.com
- [lanciayb](<https://www.ultimatecarpage.com/spec/249/Lancia-Delta-S4-Group-B.html>) · www.ultimatecarpage.com
- [lemans](<https://www.ultimatecarpage.com/spec/3173/McLaren-F1-GTR-Longtail.html>) · www.ultimatecarpage.com
- [lex](<https://media.lexus.co.uk/wp-content/uploads/sites/3/pdf/Gen3-LS-launch-pack-2000.pdf#page=20>) · media.lexus.co.uk
- [lifeeh](<https://global.honda/jp/news/1972/4720919.html>) · global.honda
- [lister](<https://www.ultimatecarpage.com/spec/3947/Lister-Storm-GT.html>) · www.ultimatecarpage.com
- [lotcam](<https://cdn.lotuselan.net/original/3X/e/8/e8215fc159d360bc9a574bbb38ef581ccbae6ee9.pdf#page=1>) · cdn.lotuselan.net
- [lotus910HC](<https://www.lotusespritworld.com/ERoadtests/Motor_Feb87.html>) · www.lotusespritworld.com
- [lotus](<https://www.myehud.com/Lotus_Esprit_V8_Owners_Manual.pdf#page=106>) · myehud.com
- [ls](<https://www.corvetteactioncenter.com/tech/knowledgebase/pdf-386.html#page=25>) · corvetteactioncenter.com
- [lupoAV](<https://autocatalogarchive.com/wp-content/uploads/2019/06/VW-Lupo-2003-UK.pdf#page=17>) · autocatalogarchive.com
- [lupoVW](<https://www.volkswagen-newsroom.com/en/lupo-19982005-19704>) · volkswagen-newsroom.com
- [m113](<https://motor-car.net/component/content/article/20014-mercedes-m113?Itemid=101&catid=1199>) · motor-car.net
- [m119](<https://tech-racingcars.wikidot.com/mercedes-c11>) · tech-racingcars.wikidot.com
- [m198timing](<https://gullwinggroup.org/content.aspx?club_id=143201&module_id=546532&page_id=22>) · gullwinggroup.org
- [m31boost](<https://www.bmw2002faq.com/articles/technical-articles/history-and-reference/the-height-of-mechanical-perfection-brochure-of-the-full-02-range-~-1974-r487/>) · www.bmw2002faq.com
- [m54cc](<https://www.kupca.cz/E65/PDF/BMW%20Vanos.pdf#page=9>) · www.kupca.cz
- [m6valve](<https://tearstone.com/eclipsefsm/2006_PS24S_MMNA_SM_PDF/GR00004400-11C.pdf#page=2>) · tearstone.com
- [ma10s](<https://www.nissan-global.com/EN/HERITAGE_COLLECTION/march_collet_canvas.html>) · www.nissan-global.com
- [marek](<https://www.ultimatecarpage.com/spec/20/Aston-Martin-V8-Vantage-V600.html>) · www.ultimatecarpage.com
- [marque](<https://www.ultimatecarpage.com/spec/1605/Bentley-Speed-8.html>) · www.ultimatecarpage.com
- [maz6spd](<https://news.mazdausa.com/download/MZD-MAZDASPEED6-06.pdf#page=2>) · news.mazdausa.com
- [mazda13brewj](<https://www.rx7.net.nz/newrx7.htm>) · www.rx7.net.nz
- [mazda360](<https://www.motor-car.net/mazda/item/27209-mazda-carol-2>) · www.motor-car.net
- [mazda6l3](<https://manualplace.com/lib/mazda6-training-manual-sample.pdf#page=12>) · manualplace.com
- [mazda8](<https://motorsport.org.au/wpblob0fe832abcb/wp-content/uploads/docs/default-source/sporting-technical/group-3e/3-19-010-mazda-rx8-series-1.pdf?x29007=#page=3>) · motorsport.org.au
- [mazdaB5](<https://gazoo.com/catalog/maker/MAZDA/DEMIO/199608/2501018/>) · gazoo.com
- [mazdaFS](<https://gazoo.com/catalog/maker/MAZDA/FAMILIA/199806/2503056/>) · gazoo.com
- [mazdaKF](<https://toyota.jp/ucar/catalog/brand-MAZDA/car-LANTIS/199309/2501470/>) · toyota.jp
- [mazdaZY](<https://newsroom.mazda.com/en/publicity/release/2002/200207/0717ae.html>) · newsroom.mazda.com
- [mazda](<https://www.mazda.com/content/dam/mazda/corporate/mazda-com/ja/pdf/innovation/monozukuri/technology/tech-review/2003/giho_all2003.pdf#page=18>) · mazda.com
- [mb90](<https://www.motor-car.net/mercedes-engines/item/20013-mercedes-m112>) · www.motor-car.net
- [merc12](<https://w124performance.com/docs/mb/M120/AMG_M120_E73.pdf#page=17>) · w124performance.com
- [mercK](<https://www.theautochannel.com/news/2003/02/12/154930.html>) · www.theautochannel.com
- [mercedes190race](<https://media.mercedes-benz.com/en/article/4e61dcd8-fd75-47ca-830c-056734a165c2>) · media.mercedes-benz.com
- [miata](<https://cartek.com.mx/files/catalogo-principal/catalogo_cojinetes_1360711558.pdf#page=181>) · cartek.com.mx
- [midget](<https://en.wikipedia.org/wiki/List_of_Daihatsu_engines>) · en.wikipedia.org
- [mini12](<https://www.miniusa.com/content/dam/mini/PDF/archiveownermanuals/MY02-07/2002_Owners_Manual_Hardtop.pdf#page=122>) · www.miniusa.com
- [miniCam1275](<https://www.miniminor.com/wp-content/uploads/2019/06/man_leyland/01.pdf#page=24>) · miniminor.com
- [miniS](<https://www.autoweek.com/news/a2107311/mini-cooper-s-oh-fun-and-what-youll-give-it/>) · www.autoweek.com
- [mits3G2](<https://gazoo.com/catalog/maker/MITSUBISHI/MINICA/198905/4005096/>) · gazoo.com
- [mits4G12](<https://www.automobile-catalog.com/car/1978/1913495/mitsubishi_mirage_1400_glx_2door.html>) · www.automobile-catalog.com
- [mits4G15](<https://gazoo.com/catalog/maker/MITSUBISHI/COLT/200211/4007943/>) · gazoo.com
- [mits4G62](<https://www2f.biglobe.ne.jp/~kazushi/lancer_ex.html>) · www2f.biglobe.ne.jp
- [mits54](<https://www.mitsubishi-motors.com/en/brand/motorsports/dakar/1985/>) · www.mitsubishi-motors.com
- [mits92](<https://automotrizenvideo.com/wp-content/uploads/2011/12/4G9x_Engine_Manual.pdf#page=3>) · automotrizenvideo.com
- [mitsCZ3s](<https://archive.tokyo-motorshow.com/show/2001/ENGLISH/PUBLIC/CONCEPT/mitsubishi.html>) · archive.tokyo-motorshow.com
- [mitsI2003](<https://mmc-manuals.ru/manuals/misc/technical_review/technical_review_2004.pdf#page=47>) · mmc-manuals.ru
- [mitsu3](<https://www.mitsubishi-motors.com/en/brand/motorsports/dakar/2003/index.html>) · mitsubishi-motors.com
- [mitsubishi](<https://evoscan.com/wp-content/uploads/simple-file-list/Manuals/Evo8/GR00003800-11A.pdf#page=2>) · evoscan.com
- [mod](<https://www.aa1car.com/library/ford_firing_orders.htm>) · aa1car.com
- [modeltvalve](<https://www.tildentechnologies.com/mtfctulsa/Cams/design_stock.htm>) · www.tildentechnologies.com
- [mr2nz](<https://www.toyota-global.com/company/history_of_toyota/75years/vehicle_lineage/car/id60012817/index.html>) · www.toyota-global.com
- [mtr](<https://media.toyota.co.uk/vehicles/mtrc/>) · media.toyota.co.uk
- [muscle](<https://static.speedwaymotors.com/pdf/2896610-BLU_1.pdf#page=1>) · static.speedwaymotors.com
- [mustangt](<https://www.americanmuscle.com/Customer-Service-Pages/Returns/understanding-mustang-exhaust-systems.html>) · americanmuscle.com
- [mx5](<https://miatatorque.com/spec/engine-nominal-valve-timing-1990/>) · miatatorque.com
- [mxCross](<https://newsroom.mazda.com/en/publicity/release/2005/200504/050408.html>) · newsroom.mazda.com
- [n360](<https://en.wikipedia.org/wiki/Honda_N360>) · en.wikipedia.org
- [n360spec](<https://www.honda600store.com/assets/manuals/shop_manuals/blue_book/Section%204--Engine%20Mechanical.pdf#page=3>) · www.honda600store.com
- [neonGXP](<https://www.forbes.com/2002/11/18/cx_mf_1118feat.html>) · forbes.com
- [nike](<https://www.gtplanet.net/gran-turismo-nike-one-2022-20220111/>) · gtplanet.net
- [nismoRB](<https://www.nismo.co.jp/products/web_catalogue/engine_parts/intake_collector.html>) · www.nismo.co.jp
- [nissan](<https://www.nissan.co.jp/COMPASS/R390/R390E/HLJ/inside02.htm>) · nissan.co.jp
- [northstar](<https://charm.li/Oldsmobile/2002/Aurora%20V8-4.0L%20VIN%20C/Repair%20and%20Diagnosis/Engine%2C%20Cooling%20and%20Exhaust/Engine/Description%20and%20Operation/Overhaul/Engine%20Component%20Description/>) · charm.li
- [nsx32](<https://hondanews.com/en-US/releases/release-5ff67923e02b4c7b75f323004c34c9c4-1997-nsx-nsx-t-powertrain>) · hondanews.com
- [nsx](<https://hondanews.com/en-US/releases/release-4edb8848ab8a9f2f9a24ee004c34ca7a-1991-acura-nsx-introduction>) · hondanews.com
- [nsxchange2](<https://www.honda.co.jp/factbook/auto/NSX/19970206/ns97-003.html>) · www.honda.co.jp
- [nvg](<https://www.3swiki.org/Transmission%3A_Gear_Ratios>) · 3swiki.org
- [onejz](<https://www.tomeiusa.com/manuals/pdf/OLD/server-data/head_gk.pdf#page=10>) · tomeiusa.com
- [p60](<https://www.press.bmwgroup.com/usa/article/attachment/T0451411EN_US/634278#page=4>) · press.bmwgroup.com
- [pandaCam](<https://www.engineindetail.com/pa/fiat-panda-1000-i-e-cat-cl-1990>) · engineindetail.com
- [pesc](<https://se5f6a51db1660052.jimcontent.com/download/version/1588963601/module/13753830427/name/2000%20-%20Pescarolo%20Sport%20%28EN%29.pdf#page=6>) · se5f6a51db1660052.jimcontent.com
- [pescfr](<https://www.24h-en-piste.com/fr/AfficherDetails.php?Annee=2003&Numero=17&Type=Course>) · www.24h-en-piste.com
- [peug206](<https://www.ecuperformance.net/tuning-file/peugeot-206-all-2-0i-16v-rc-177hp/>) · ecuperformance.net
- [peugeot](<https://historicdb.fia.com/sites/default/files/car_attachment/1601046301/homologation_form_number_5561_group_n.pdf#page=4>) · historicdb.fia.com
- [peugeotes9](<https://www.auto-data.net/en/peugeot-406-coupe-phase-i-1997-3.0-v6-24v-190hp-automatic-28798>) · www.auto-data.net
- [porsche](<https://porschecarshistory.com/wp-content/old/Techspec/03/911-all-78-81.pdf#page=12>) · porschecarshistory.com
- [prv](<https://www.delorean.fr/membres/docs/1_1195847587.pdf#page=3>) · delorean.fr
- [prvbank](<https://www.europartsinc.com/dmc/DMC_Technical.pdf#page=9>) · europartsinc.com
- [ptcruiser24](<https://workshop-manuals.com/chrysler/pt_cruiser/l4-2.4l_vin_b/engine_cooling_and_exhaust/engine/camshaft_lifters_and_push_rods/camshaft_engine/component_information/specifications/>) · workshop-manuals.com
- [pug206](<https://rallycars.com/cars/peugeot-206-wrc/myspecs/>) · rallycars.com
- [pug905](<https://tech-racingcars.wikidot.com/peugeot-905-evo-1-bis>) · tech-racingcars.wikidot.com
- [quattro](<https://uploads.audi-mediacenter.com/system/production/uploaded_files/101/file/4e8478bb964d88fa61af811222bf81b15b38e384/030909_Audi_Le_Mans_quattro_basic_information.pdf?1484226808=&disposition=attachment#page=11>) · uploads.audi-mediacenter.com
- [r26](<https://mickaircraft.com/ACRE/ACRE200710/messages/Attachments-48/Mazda_R26B_USL.pdf#page=5>) · mickaircraft.com
- [r32v](<https://dome-museum.com/028_toyota88c_v.html>) · dome-museum.com
- [r36v](<https://www.supercars.net/blog/1998%E2%86%921999-toyota-gt-one/>) · www.supercars.net
- [r8](<https://tech-racingcars.wikidot.com/audi-r8>) · tech-racingcars.wikidot.com
- [rallybdt](<https://www.ultimatecarpage.com/spec/6550/Ford-RS200-Evo.html>) · www.ultimatecarpage.com
- [ram](<https://www.heartthrobexhaust.com/2005575.PDF#page=1>) · heartthrobexhaust.com
- [rb20](<https://www.tomei-p.co.jp/catalogue/cam_rb2520/>) · tomei-p.co.jp
- [rb](<https://www.tomei-p.co.jp/catalogue/cam_rb26/>) · tomei-p.co.jp
- [rbxx](<https://www.nismo.co.jp/en/products/complete/400R/spec1.html>) · www.nismo.co.jp
- [rover](<https://rangerovertrust.nl/wp-content/uploads/2024/09/Repair-Operation-Manual-Range-Rover-Classic-1970-85.pdf#page=15>) · rangerovertrust.nl
- [rovercam](<https://www.mgtf.be/MD_18VVC_01.html>) · mgtf.be
- [roverk](<https://trading1617.internet-box.ch/trading1617/home/pdf/mg/mgf-manuel-atelier_e_2202.pdf#page=34>) · trading1617.internet-box.ch
- [rs200fic2](<https://historicdb.fia.com/sites/default/files/car_attachment/1601077501/ford_rs_200_homologation_280_group_b_-_full_copy.pdf#page=3>) · historicdb.fia.com
- [rs200fic](<https://www.ultimatecarpage.com/spec/206/Ford-RS200.html>) · www.ultimatecarpage.com
- [rs6bc](<https://www.australiancar.reviews/review-audi-c5-rs6-2003-04/>) · www.australiancar.reviews
- [rscty](<https://motor1.uol.com.br/features/249044/conceitos-esquecidos-toyota-rsc-suv/>) · motor1.uol.com.br
- [rsxtype](<https://hondanews.com/en-US/releases/release-085e7abc248fd1625320ec004c34c4da-2004-acura-rsx-powertrain>) · hondanews.com
- [rx7fc](<https://rotaryheads.com/PDF/2nd_gen/Technical%20Data/1990%20RX7%20TECHNICAL%20DATA.pdf#page=3>) · rotaryheads.com
- [s20](<https://www.nissan-global.com/JP/STORIES/RELEASES/nissanz-50years-excitement.html>) · nissan-global.com
- [s3](<https://www.jdmfsm.info/Auto/Japan/Toyota/Carina%20ED/T180%20Carina%20ED%20%281989-1993%29/1989-1992%20Carina%20ED%20ST180%20ST181%20ST182%20ST183%20Service%20Manual%20JDM%20JP%20%2862315%29/ncf/61356/003.pdf#page=18>) · jdmfsm.info
- [s500spec](<https://www.honda.co.jp/sportscar/sportscar/S500-600-800/>) · www.honda.co.jp
- [s54](<https://forums.m3cutters.co.uk/threads/e46-m3-definitive-exhaust-guide.108281/>) · forums.m3cutters.co.uk
- [s54cam](<https://bmwtechinfo.bmwgroup.com/tech_training_manual/ST041%20E46%20M%20Complete%20Vehicle.pdf#page=27>) · bmwtechinfo.bmwgroup.com
- [s85](<https://www.bmwblog.com/2020/08/23/bmw-s85-v10-engine/>) · bmwblog.com
- [s85dur](<https://forums.justcommodores.com.au/showcase/the-stigs-2005-e60-m5.3443/>) · forums.justcommodores.com.au
- [s85ex](<https://bmwtechinfo.bmwgroup.com/tech_training_manual/ST505%20E60%20M5%20Complete%20Vehicle.pdf#page=57>) · bmwtechinfo.bmwgroup.com
- [sa35LM](<https://www.24h-en-piste.com/en/AfficherResultats.php?Annee=1992&Type=Essais>) · www.24h-en-piste.com
- [sa35](<https://www.ultimatecarpage.com/spec/3291/Peugeot-905-Evo-1-Bis.html>) · ultimatecarpage.com
- [saleen7](<https://www.saleen.com/myth-vs-reality/>) · saleen.com
- [sho](<https://v8sho.com/SHO/1998taurus_ogal.pdf#page=180>) · v8sho.com
- [sl600boost](<https://charm.li/Mercedes%20Benz/2011/SL%20600%20%28230.477%29%20V12-5.5L%20Turbo%20%28275.954%29/Repair%20and%20Diagnosis/Powertrain%20Management/Fuel%20Delivery%20and%20Air%20Induction/Turbocharger/Description%20and%20Operation/GF09.40-P-3000MOR%20Boost%20Pressure%20Control%2C%20Function/>) · charm.li
- [slrpres](<https://www.netcarshow.com/mercedes-benz/2004-slr_mclaren/>) · www.netcarshow.com
- [solsticeGXP](<https://www.theautochannel.com/news/2002/02/07/035468.html>) · theautochannel.com
- [speed](<https://en.wikipedia.org/wiki/TVR_Speed_Six_engine>) · en.wikipedia.org
- [sports](<https://sites.google.com/site/svpartsjapan/engines/flat-twin-cylinder/u-type-engines>) · sites.google.com
- [sr](<https://www.tomei-p.co.jp/catalogue/cam_sr20det/>) · tomei-p.co.jp
- [srna](<https://www.tomei-p.co.jp/catalogue/cam_sr20de/>) · tomei-p.co.jp
- [st165](<https://jdmfsm.info/Auto/Japan/Toyota/Celica/T160%20Celica%20%281985-1989%29/1985-1988%20Celica%20AT160%20ST160%20ST162%20ST165%20Service%20Manual%20JDM%20JP%20%2862277%29/ncf/61320/002.pdf#page=2>) · jdmfsm.info
- [st205](<https://historicdb.fia.com/sites/default/files/car_attachment/1601047501/homologation_form_number_5521_group_n.pdf#page=4>) · historicdb.fia.com
- [sti](<https://www.flatironstuning.com/blog/to-twin-scroll-or-not-to-twin-scroll-that-is-our-question-of-the-week>) · flatironstuning.com
- [storiaJC2](<https://motor-fan.jp/article/14474/>) · motor-fan.jp
- [storigf](<https://u-catch.daihatsu.co.jp/catalog/STORIA/GRADE__5002439/>) · u-catch.daihatsu.co.jp
- [stratosFIA](<https://www.acs.ch/media/docs/sezioni/ticino/Lancia-Stratos-HF.pdf#page=4>) · www.acs.ch
- [stratosvlv](<https://www.motorsportmagazine.com/archive/article/february-1977/46/what-the-fiat-ferrari-and-lancia-people-are-saying/>) · www.motorsportmagazine.com
- [subaru22b](<https://www.sti.jp/brand/heritage/1998/impreza-22b/>) · www.sti.jp
- [subaru](<https://www.mysubaru360.com/manuals_and_documents/engine_section/Subaru_360_Service_Manual_Engine_Section.pdf#page=40>) · mysubaru360.com
- [supra3](<https://media.toyota.co.uk/wp-content/uploads/sites/5/pdf/Supra-Gen3-Turbo-launch-pack-1989.pdf#page=6>) · media.toyota.co.uk
- [supra4](<https://www.jdmfsm.info/Auto/Japan/Toyota/Supra/A80%20Supra%20%281993-2002%29/Supra%20Service%20Manual%20%28excerpt%29.pdf#page=147>) · jdmfsm.info
- [suzukiMTAs2](<https://globalautoindex.com/news_no-566/>) · globalautoindex.com
- [suzukiS2](<https://www.globalsuzuki.com/globalnews/2003/1023_2.html>) · www.globalsuzuki.com
- [t16](<https://www.ultimatecarpage.com/spec/1953/Peugeot-205-T16.html>) · ultimatecarpage.com
- [t20b](<https://supergt.net/wp-content/archive/classic/supergt.net/jgtc/race/2004/04team/04tm007.htm>) · supergt.net
- [t7dims](<https://toyota-motorsports-club.jp/archive/index-page_id%3D720.html>) · toyota-motorsports-club.jp
- [tacoma](<https://toyotamanuals.gitlab.io/PZ471-Z00W0-CA/htmlweb/ncf/ncf236e/m_nf_0008.pdf#page=2>) · toyotamanuals.gitlab.io
- [tigraspec](<https://www.opel-team-niedersachsen.de/media/files/Tigra-1997-08_05011-9708.pdf#page=16>) · opel-team-niedersachsen.de
- [todayeh](<https://global.honda/jp/news/1985/4850910t.html>) · global.honda
- [toyota7](<https://carview.yahoo.co.jp/news/detail/7958742ff6c28efbcc1711de29a2c483ee2d3e64/>) · carview.yahoo.co.jp
- [toyota](<https://97supraturbo.com/Supra%20Scans/New%20MKiV%20Features.pdf#page=83>) · 97supraturbo.com
- [toyotav8](<https://www.mr2.com/files/mr2/techinfo/Random%20FSM%20Data/engine01LS3uz-1.pdf#page=11>) · mr2.com
- [triumph1500](<https://www.bctriumphregistry.com/images/1973%20Emission%20Control%20Systems.pdf#page=4>) · www.bctriumphregistry.com
- [tu5p](<https://www.qclt.com/html/%E6%A0%87%E8%87%B4307_607%E7%BB%B4%E4%BF%AE%E6%89%8B%E5%86%8C/307/info/gb/b1bbmek3.htm>) · www.qclt.com
- [tvr12](<https://www.the-intercooler.com/library/features/i-knew-within-300-yards-it-was-a-silly-idea/>) · the-intercooler.com
- [tvr6](<https://autocatalogarchive.com/wp-content/uploads/2025/06/TVR-Griffith-Speed-Six-1996-UK.pdf#page=4>) · autocatalogarchive.com
- [tvrcam](<https://www.pistonheads.com/gassing/topic.asp?f=152&h=0&t=1622464>) · www.pistonheads.com
- [tvrspd](<https://tvrtuscan.info/public/resources/Refurbish_Your_TVR_Speed6_Cylinder_Head.pdf#page=39>) · tvrtuscan.info
- [v12lmr](<https://www.ultimatecarpage.com/spec/57/BMW-V12-LMR.html>) · www.ultimatecarpage.com
- [v6alfa](<https://pub.deadnet.se/Books_and_manuals_on_various_stuff/Car%20Manuals/ALFA/AL4C5719.PDF#page=1>) · pub.deadnet.se
- [v8supr](<https://speedcafe.com/david-brabham-gets-into-v8-supercar-mode/>) · speedcafe.com
- [vagev](<https://www.vaglinks.com/Docs/Audi/B5/S4/Audi_S4_engine_english.pdf#page=5>) · vaglinks.com
- [vertigoG](<https://www.dailysportscar.com/archive/subscribers/news/other/2004other/other664.htm>) · dailysportscar.com
- [vg30FSM](<https://www.jdmfsm.info/Auto/Japan/Nissan/Z/Z31%20300ZX%20%281984-1989%29/1984%20300ZX%20Z31%20Service%20Manual/EM.pdf#page=40>) · www.jdmfsm.info
- [vg](<https://www.300zx-owners.club/forums/topic/141497-vg30dett-historyinfo/>) · 300zx-owners.club
- [viper03](<https://s3.amazonaws.com/chryslermedia.iconicweb.com/mediasite/attachments/08192002_VIPER_TECHNOLOGY.pdf#page=2>) · s3.amazonaws.com
- [viper96](<https://www.viperclub.org/vca/threads/gen-4-5-performance-well-hidden-greg-good-heads-dyno-708-cam-stock-improvement.669822/>) · www.viperclub.org
- [viperEx](<https://www.viperclub.org/vca/threads/stock-exhaust-size.579142/>) · viperclub.org
- [viper](<https://charm.li/Dodge%20and%20Ram/2008/Viper%20SRT-10%20V10-8.4L/Repair%20and%20Diagnosis/Specifications/Electrical%20Specifications/Firing%20Order/>) · charm.li
- [viperbox](<https://www.classicdriver.com/en/car/dodge/viper/2000/738952>) · www.classicdriver.com
- [viperphase](<https://www.msextra.com/forums/viewtopic.php?p=492205>) · msextra.com
- [virage](<https://www.bigturbo.co.uk/main12.htm>) · www.bigturbo.co.uk
- [vitz](<https://www.mr2.com/files/mr2/techinfo/Random%20FSM%20Data/1nzfe.pdf#page=2>) · mr2.com
- [vk](<https://autoelectronics101.com/images/wiring/nissan/FX/2003_FX45-35/em.pdf#page=255>) · autoelectronics101.com
- [volvo240](<https://www.volvotips.com/brochures/240-260/instruction-books/Volvo-240-owners-manual-USA-Canada-1988.pdf#page=112>) · volvotips.com
- [volvo60](<https://manualzz.com/doc/12341052/volvo-s60-2003-owner-s-manual>) · manualzz.com
- [volvo](<https://www.volvoclub.org.uk/press/pdf/presskits/V702000PressKit.pdf#page=26>) · volvoclub.org.uk
- [vq03](<https://supergt.net/wp-content/archive/classic/supergt.net/jgtc/race/2003/03team/03tm022.htm>) · supergt.net
- [vq04](<https://supergt.net/wp-content/archive/classic/supergt.net/jgtc/race/2004/04team/04tm022.htm>) · supergt.net
- [vq30ddJ](<https://history.nissan.co.jp/SKYLINE/V35/0106/DATA/SPEC/ensyogen.html>) · history.nissan.co.jp
- [vr4mits](<https://www.goo-net.com/catalog/MITSUBISHI/LEGNUM/4003201/>) · www.goo-net.com
- [vrAcoustics](<https://www.theautopian.com/why-does-a-v8-sound-different-than-a-v6-a-deep-dive-into-the-science-behind-engine-sounds/comment-page-2/>) · theautopian.com
- [vr](<https://www.volkspage.net/technik/ssp/ssp/SSP_380.pdf#page=24>) · volkspage.net
- [vrh](<https://tech-racingcars.wikidot.com/nissan-vrh35>) · tech-racingcars.wikidot.com
- [vvl](<https://forum.sr20.bg/viewtopic.php?t=1131>) · forum.sr20.bg
- [vvti](<https://mr2.com/files/mr2/techinfo/Random%20FSM%20Data/engine01LS3uz-1.pdf#page=2>) · mr2.com
- [vvtli](<https://mr2.com/files/mr2/techinfo/Random%20FSM%20Data/2zzfe.pdf#page=2>) · mr2.com
- [vw](<https://www.heritagepartscentre.com/au/blog/understanding-aircooled-vw-ignition-timing-au.html>) · heritagepartscentre.com
- [w12](<https://www.vag-perf.fr/wp-content/uploads/2024/07/SSP_248_The_W_Engine_Concept_EN.pdf#page=12>) · vag-perf.fr
- [wlayout](<https://www.vaglinks.com/Docs/SSP/VWUSA.COM_SSP_248_The_W_Engine_Concept.pdf#page=14>) · vaglinks.com
- [xjgtgear](<https://tech-racingcars.wikidot.com/jaguar-xj220c>) · tech-racingcars.wikidot.com
- [xjr6](<https://porschecarshistory.com/wp-content/old/lib/magazines/other/Octane-Jaguar%20The%20Complete%20Story.pdf#page=156>) · porschecarshistory.com
- [xjr](<https://www.ultimatecarpage.com/spec/764/Jaguar-XJR-9-LM.html>) · www.ultimatecarpage.com
- [xu10](<https://historicdb.fia.com/sites/default/files/car_attachment/1766070001/a5604-99_206gt-to_18-24vo.pdf#page=33>) · historicdb.fia.com
- [z14xspec](<https://www.auto-data.net/en/opel-corsa-c-1.4-16v-90hp-2102>) · auto-data.net
- [z22opel](<https://manualzz.com/doc/65250527/opel-speedster-owner-s-manual>) · manualzz.com
- [z32v6](<https://www.opel-niedersachsen.de/media/files/Vectra-C-2004-07-08-Edition.pdf#page=10>) · opel-niedersachsen.de
- [z350](<https://usa.nissannews.com/en-US/releases/nissan-announces-starting-price-of-all-new-2003-350z-at-44-900>) · usa.nissannews.com
- [zz1](<https://www.jdmfsm.info/Auto/Japan/Toyota/Corolla/E150%20Corolla%20Auris%20%282006-2013%29/2013%20Corolla%20NZE141%20ZZE141%20ZZE142%20ZRE141%20ZRE142%20ZRE143%20Service%20Manual%20General%20%28RM1803E%29/rm1803e/ncf/pdf/nm0844e/m_01_0005.pdf#page=2>) · jdmfsm.info
