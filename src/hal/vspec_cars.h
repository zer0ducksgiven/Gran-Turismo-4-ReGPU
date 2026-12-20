#pragma once
// Vspec's car changes (docs/VSPEC-PLAN.md 41), in the format of vspec.cpp: weight, balance, grip, downforce, drag, torque,
// flywheel and engine braking of 196 cars. The numbers are Spec II 1.10's, from the public sheet "GT4 SpecDB NTSC-U Car Data
// Summary" (tab "Spec II 1.10 Changes"); each was set only where the sheet's old number is the disc's. The torque curves
// are ours, drawn to the sheet's peaks (it has no curves), or another car's with the same engine.
// Written by t/eng/mkcars.py.
//   CHASSIS      +6 weight, +0xC weight shown, +0xE and +0x10 front and rear grip (x 0.1 %), +0x1C front weight %, +0x1D yaw inertia
//   RACINGMODIFY +0xC drag, +0xD front downforce: least, most, as sold; +0x10 rear
//   DRIVETRAIN   +0 flywheel, +2 engine braking, +4 front axle's inertia, +0xA rear shaft's, +0x10 layout (3 MR)
//   ENGINE       +0xC aspiration, +0x1A power, +0x1C torque shown, +0x1E curve, +0x6F its factor; GENERIC_CAR +0x16 no wing to buy
inline constexpr const char* kVspecCars[] = {
R"(
DRIVETRAIN dt__110s_67_a @0x0:u16=112 @0x2:u16=90
DRIVETRAIN dt__110s_68_a @0x0:u16=112 @0x2:u16=90
CHASSIS ch__155_v6ti_dtm_93_a @0xE:u16=970 @0x10:u16=1020
DRIVETRAIN dt__155_v6ti_dtm_93_a @0x0:u16=60 @0x2:u16=225
CHASSIS ch__205_t16_rally_85_a @0xE:u16=980 @0x10:u16=980
RACINGMODIFY rm__205_t16_rally_85_a @0xD:u8=14 @0xE:u8=22 @0xF:u8=22 @0x10:u8=13 @0x11:u8=22 @0x12:u8=22
CHASSIS ch__205_t16_wrc_ev2_86_a @0xE:u16=980 @0x10:u16=980
RACINGMODIFY rm__205_t16_wrc_ev2_86_a @0xD:u8=14 @0xE:u8=22 @0xF:u8=22 @0x10:u8=13 @0x11:u8=22 @0x12:u8=22
DRIVETRAIN dt__205_t16_wrc_ev2_86_a @0x2:u16=150
DRIVETRAIN dt__206_s16_99_a @0x2:u16=100
ENGINE en__206_s16_99_a @0x10:u8=9 @0x14:u8=87 @0x18:u8=231 @0x19:u8=87 @0x1A:u16=137 @0x1C:u16=1940 @0x1E:u8=94 @0x1F:u8=6 @0x20:u8=185 @0x21:u8=6 @0x22:u8=8 @0x23:u8=7 @0x24:u8=75 @0x25:u8=7 @0x26:u8=124 @0x27:u8=7 @0x28:u8=144 @0x2A:u8=147 @0x2C:u8=115 @0x2E:u8=51 @0x30:u8=205 @0x32:u16=1636 @0x34:u8=193 @0x36:u8=180 @0x37:u8=4 @0x50:u8=65 @0x51:u8=70 @0x54:u8=13 @0x61:u8=70 @0x6D:u8=65
CHASSIS ch__206_wrc_exxon_99_a @0x10:u16=1010
RACINGMODIFY rm__206_wrc_exxon_99_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
CHASSIS ch__206cc_20_01_a @0x1C:u8=62
DRIVETRAIN dt__206cc_20_01_a @0x2:u16=100
ENGINE en__206cc_20_01_a @0x1A:u16=137 @0x32:u16=1636
CHASSIS ch__240_glt_estate_88_a @0x6:u16=1425 @0xC:u16=1425 @0x1C:u8=48 @0x1D:u8=30
DRIVETRAIN dt__240_glt_estate_88_a @0x2:u16=100
CHASSIS ch__240rs_gpb_rally_85_a @0xE:u16=980 @0x10:u16=990
RACINGMODIFY rm__240rs_gpb_rally_85_a @0xD:u8=14 @0xE:u8=22 @0xF:u8=22 @0x10:u8=13 @0x11:u8=22 @0x12:u8=22
DRIVETRAIN dt__2cv_typea_54_a @0x2:u16=100
ENGINE en__2cv_typea_54_a @0x14:u32=73 @0x1C:u16=250 @0x1E:u16=225 @0x20:u16=247 @0x22:u16=250 @0x24:u16=250 @0x26:u16=249 @0x28:u16=246 @0x2A:u16=205 @0x2C:u16=140
DRIVETRAIN dt__307_xsi_04_a @0x2:u16=100
ENGINE en__307_xsi_04_a @0x2E:u16=1755 @0x30:u16=1636 @0x32:u16=1440
CHASSIS ch__330i_05_a @0x1C:u8=52
DRIVETRAIN dt__330i_05_a @0x2:u16=150
CHASSIS ch__3400s_00_a @0x1C:u8=47
DRIVETRAIN dt__3400s_00_a @0x2:u16=160
CHASSIS ch__5_maxi_turbo_rally_85_a @0xE:u16=980 @0x10:u16=1000
RACINGMODIFY rm__5_maxi_turbo_rally_85_a @0xD:u8=14 @0xE:u8=22 @0xF:u8=22 @0x10:u8=13 @0x11:u8=22 @0x12:u8=22
DRIVETRAIN dt__905b_evo1_exxon_92_a @0x0:u16=105 @0x2:u16=250
CHASSIS ch_accent_wrc_01_a @0xE:u16=1030 @0x10:u16=1030
RACINGMODIFY rm_accent_wrc_01_a @0xD:u8=18 @0xE:u8=30 @0xF:u8=30 @0x10:u8=18 @0x11:u8=30 @0x12:u8=30
CHASSIS ch_acura_nsx_32l_04_a @0xE:u16=990 @0x10:u16=1030
CHASSIS ch_acura_nsx_32l_97_a @0xE:u16=970
CHASSIS ch_acura_nsx_91_a @0xE:u16=970 @0x10:u16=990
CHASSIS ch_alpine_a110_16s_73_a @0x1C:u8=40
DRIVETRAIN dt_alpine_a110_16s_73_a @0x2:u16=100
ENGINE en_altezza_lm_race_00_a @0x1A:u16=306 @0x1C:u16=2680
CHASSIS ch_bluebird_1600sss_rally_69_a @0xE:u16=950 @0x10:u16=950
RACINGMODIFY rm_bluebird_1600sss_rally_69_a @0xD:u8=12 @0xE:u8=12 @0xF:u8=12 @0x10:u8=12 @0x11:u8=12 @0x12:u8=12
CHASSIS ch_c3_16_02_a @0x1C:u8=57
DRIVETRAIN dt_c3_16_02_a @0x2:u16=100
DRIVETRAIN dt_c8_laviolette_02_a @0x10:u8=3
DRIVETRAIN dt_carol_360_deluxe_62_a @0x0:u16=60 @0x2:u16=80
CHASSIS ch_caterham_7_fb_02_a @0x1C:u8=52
DRIVETRAIN dt_caterham_7_fb_02_a @0x2:u16=100
CHASSIS ch_celica_st185_wrc_95_a @0xE:u16=990 @0x10:u16=1000
RACINGMODIFY rm_celica_st185_wrc_95_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
DRIVETRAIN dt_celica_st185_wrc_95_a @0x2:u16=120
CHASSIS ch_celica_wrc_95_a @0xE:u16=990 @0x10:u16=1010
RACINGMODIFY rm_celica_wrc_95_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
DRIVETRAIN dt_celica_wrc_95_a @0x2:u16=170
DRIVETRAIN dt_cien_dmv_02_a @0x0:u16=130 @0x2:u16=180
DRIVETRAIN dt_cizeta_v16t_94_a @0x0:u16=130 @0x2:u16=160
ENGINE en_clio_sport_race_00_a @0x1A:u16=298 @0x1C:u16=3060
CHASSIS ch_clio_sport_v6_00_a @0x1C:u8=41
ENGINE en_clio_sport_v6_00_a @0x1A:u16=230 @0x2E:u16=3020 @0x30:u16=2890 @0x32:u16=2745 @0x34:u16=2530 @0x36:u16=2300 @0x38:u16=2080 @0x3A:u16=1830
CHASSIS ch_corolla_wrc_98_a @0xE:u16=1000
RACINGMODIFY rm_corolla_wrc_98_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
GENERIC_CAR cougar_xr7_67 @0x16:u8=0
CHASSIS ch_ctr2_96_a @0xE:u16=1020 @0x1C:u8=39
DRIVETRAIN dt_ctr2_96_a @0x4:u16=560 @0xA:u16=300
CHASSIS ch_cube_ex_2wd_02_a @0x6:u16=1080 @0xC:u16=1080
DRIVETRAIN dt_cube_ex_2wd_02_a @0x2:u16=100
CHASSIS ch_cz3_tar_wrc_01_a @0xE:u16=1030 @0x10:u16=1030
RACINGMODIFY rm_cz3_tar_wrc_01_a @0xD:u8=18 @0xE:u8=30 @0xF:u8=30 @0x10:u8=18 @0x11:u8=30 @0x12:u8=30
CHASSIS ch_delta_hf_integrale_wrc_92_a @0xE:u16=990 @0x10:u16=1000
RACINGMODIFY rm_delta_hf_integrale_wrc_92_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
CHASSIS ch_delta_s4_wrc_85_a @0xE:u16=980 @0x10:u16=980
RACINGMODIFY rm_delta_s4_wrc_85_a @0xD:u8=14 @0xE:u8=22 @0xF:u8=22 @0x10:u8=13 @0x11:u8=22 @0x12:u8=22
DRIVETRAIN dt_delta_s4_wrc_85_a @0x2:u16=150
CHASSIS ch_dmc12_stage2_04_a @0x1C:u8=39
CHASSIS ch_escort_wrc_98_a @0xE:u16=1000 @0x10:u16=1010
RACINGMODIFY rm_escort_wrc_98_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
RACINGMODIFY rm_escudo_pikespeak_98_a @0xC:u8=65
CHASSIS ch_escudo_pikespeak_98_a @0xE:u16=1000 @0x10:u16=1000
CHASSIS ch_evo6_wrc_99_a @0x10:u16=1010
RACINGMODIFY rm_evo6_wrc_99_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
DRIVETRAIN dt_exp_speed8_03_a @0x0:u16=125
CHASSIS ch_focus_rs_02_a @0x6:u16=1278 @0xC:u16=1278 @0x1D:u8=26
CHASSIS ch_focus_wrc_99_a @0x10:u16=1010
RACINGMODIFY rm_focus_wrc_99_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
RACINGMODIFY rm_ford_gt_concept_gulf_02_a @0xD:u8=41 @0xE:u8=68 @0xF:u8=68 @0x10:u8=50 @0x11:u8=83 @0x12:u8=83
DRIVETRAIN dt_ford_gt_concept_gulf_02_a @0x0:u16=200
GENERIC_CAR ford_gt_concept_gulf_02 @0x16:u8=0
DRIVETRAIN dt_ford_gt_lm_sp2_04_a @0x0:u16=200
RACINGMODIFY rm_ford_gt_no_stripe_05_a @0xC:u8=30 @0x10:u8=20 @0x11:u8=20 @0x12:u8=20
CHASSIS ch_ford_gt_no_stripe_05_a @0x10:u16=1070
DRIVETRAIN dt_formula_gran_turismo_04_a @0x0:u16=40
DRIVETRAIN dt_gathers_civic_98_a @0x0:u16=101 @0x2:u16=150
ENGINE en_gathers_civic_98_a @0x1C:u16=1666
GENERIC_CAR giulia_sprint_gta_65 @0x16:u8=0
ENGINE en_gs300_us_00_a @0xC:u8=3 @0x10:u8=42 @0x14:u8=133 @0x18:u8=2 @0x19:u8=84 @0x1A:u16=223 @0x1C:u16=3042 @0x1E:u16=2364 @0x20:u16=2598 @0x22:u16=2740 @0x24:u16=2862 @0x26:u16=2938 @0x28:u16=3013 @0x2A:u16=3042 @0x2C:u16=3024 @0x2E:u16=2972 @0x30:u16=2816 @0x32:u16=2659 @0x34:u16=2424 @0x36:u16=0 @0x50:u8=60 @0x51:u8=65 @0x52:u8=80 @0x54:u8=12 @0x61:u8=0 @0x6D:u8=60 @0x6F:u8=100
ENGINE en_gs300_us_91_a @0xC:u8=3 @0x10:u8=42 @0x14:u8=133 @0x18:u8=2 @0x19:u8=84 @0x1A:u16=223 @0x1C:u16=2903 @0x1E:u16=2256 @0x20:u16=2480 @0x22:u16=2616 @0x24:u16=2732 @0x26:u16=2804 @0x28:u16=2876 @0x2A:u16=2938 @0x2C:u16=2955 @0x2E:u16=2938 @0x30:u16=2816 @0x32:u16=2659 @0x34:u16=2424 @0x36:u16=0 @0x50:u8=60 @0x51:u8=65 @0x52:u8=80 @0x54:u8=12 @0x61:u8=0 @0x6D:u8=60 @0x6F:u8=100
ENGINE en_gs300_vertex_us_00_a @0xC:u8=3 @0x10:u8=9 @0x14:u8=50 @0x18:u8=78 @0x19:u8=0 @0x1A:u8=225 @0x1B:u8=0 @0x1C:u8=84 @0x1D:u8=11 @0x1E:u8=138 @0x1F:u8=7 @0x20:u8=102 @0x21:u8=8 @0x22:u8=76 @0x23:u8=9 @0x24:u8=216 @0x25:u8=9 @0x26:u8=70 @0x27:u8=10 @0x28:u8=160 @0x29:u8=10 @0x2A:u8=250 @0x2B:u8=10 @0x2C:u8=54 @0x2D:u8=11 @0x2E:u8=54 @0x2F:u8=11 @0x30:u8=230 @0x31:u8=10 @0x32:u8=130 @0x33:u8=10 @0x34:u8=56 @0x35:u8=9 @0x36:u8=218 @0x37:u8=7 @0x50:u8=68 @0x52:u8=80 @0x6D:u8=68 @0x6F:u8=100
CHASSIS ch_gt_one_race_exxon_99_a @0xE:u16=1020 @0x10:u16=1060 @0x1C:u8=49
DRIVETRAIN dt_gt_one_race_exxon_99_a @0x0:u16=140
CHASSIS ch_hsr2_concept_89_a @0x1C:u8=45
CHASSIS ch_impreza_22b_98_a @0xE:u16=1000 @0x10:u16=1000
GENERIC_CAR impreza_lm_race_00 @0x16:u8=0
CHASSIS ch_impreza_wrc_01_a @0xE:u16=1030 @0x10:u16=1030
RACINGMODIFY rm_impreza_wrc_01_a @0xD:u8=18 @0xE:u8=30 @0xF:u8=30 @0x10:u8=18 @0x11:u8=30 @0x12:u8=30
CHASSIS ch_impreza_wrc_03_a @0xE:u16=1050 @0x10:u16=1050
RACINGMODIFY rm_impreza_wrc_03_a @0xD:u8=18 @0xE:u8=30 @0xF:u8=30 @0x10:u8=18 @0x11:u8=30 @0x12:u8=30
CHASSIS ch_impreza_wrc_99_a @0x10:u16=1010
RACINGMODIFY rm_impreza_wrc_99_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
CHASSIS ch_impreza_wrc_prot_01_a @0xE:u16=1030 @0x10:u16=1030
GENERIC_CAR impreza_wrc_prot_01 @0x16:u8=0
CHASSIS ch_impreza_wrx_sti_c_04_a @0xE:u16=1010 @0x10:u16=1020
DRIVETRAIN dt_infiniti_g20_20te_90_a @0x0:u16=113 @0x2:u16=100
ENGINE en_integra_r_lm_01_a @0x1A:u16=310 @0x1C:u16=2116
CHASSIS ch_ka_01_a @0x1C:u8=62
DRIVETRAIN dt_ka_01_a @0x2:u16=100
CHASSIS ch_lancer_1600gsr_rally_74_a @0xE:u16=950 @0x10:u16=950
RACINGMODIFY rm_lancer_1600gsr_rally_74_a @0xD:u8=12 @0xE:u8=12 @0xF:u8=12 @0x10:u8=12 @0x11:u8=12 @0x12:u8=12
CHASSIS ch_lancer_evo4_wrc_97_a @0x10:u16=1010
RACINGMODIFY rm_lancer_evo4_wrc_97_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
CHASSIS ch_lancer_evo6_rs_99_a @0xE:u16=1000 @0x10:u16=1000
CHASSIS ch_lancer_evo6_tommi_rs_00_a @0xE:u16=1010 @0x10:u16=1010
CHASSIS ch_lancer_evo7_gsr_01_a @0xE:u16=1010
CHASSIS ch_lancer_evo7_gta_02_a @0xE:u16=1000
CHASSIS ch_lancer_evo7_rs_01_a @0x10:u16=1010
RACINGMODIFY rm_lancer_wrc_03_a @0xD:u8=18 @0xE:u8=30 @0xF:u8=30 @0x10:u8=18 @0x11:u8=30 @0x12:u8=30
CHASSIS ch_legacy_b4_20gt_03_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_legacy_b4_30r_03_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_legacy_b4_rsk_98_a @0xE:u16=960 @0x10:u16=960
CHASSIS ch_legacy_sdn_20gt_b_03_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_legacy_wgn_30r_03_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_levin_gt_apex_83_a @0x1C:u8=55
DRIVETRAIN dt_levin_gt_apex_83_a @0x2:u16=100
ENGINE en_lexus_is_us_98_a @0x10:u32=18 @0x1A:u16=155 @0x2C:u16=2040 @0x2E:u16=2005 @0x30:u16=1945 @0x32:u16=1850 @0x34:u16=1690 @0x36:u16=1430
DRIVETRAIN dt_life_step_van_72_a @0x0:u16=40 @0x2:u16=50
DRIVETRAIN dt_m3_04_a @0x0:u16=110
DRIVETRAIN dt_m3_csl_03_a @0x0:u16=110
DRIVETRAIN dt_m3_gtr_str_03_a @0x0:u16=113 @0x2:u16=170
DRIVETRAIN dt_m5_05_a @0x0:u16=120
ENGINE en_mazda6_tmv_n1_01_a @0x1A:u16=310 @0x1C:u16=2877
GENERIC_CAR mazda_suv_concept_05 @0x16:u8=0
ENGINE en_mazdaspeed_6_05_a @0x1A:u16=271 @0x1C:u16=3870
DRIVETRAIN dt_miata_18rs_98_a @0x0:u16=107 @0x2:u16=100
DRIVETRAIN dt_miata_j_lim2_93_a @0x0:u16=107 @0x2:u16=100
DRIVETRAIN dt_miata_j_lim_91_a @0x0:u16=107 @0x2:u16=100
DRIVETRAIN dt_miata_rs_00_a @0x0:u16=107 @0x2:u16=100
DRIVETRAIN dt_miata_sr_lim_97_a @0x0:u16=107 @0x2:u16=100
DRIVETRAIN dt_miata_sspl1_95_a @0x0:u16=107 @0x2:u16=100
DRIVETRAIN dt_miata_us_89_a @0x0:u16=107 @0x2:u16=100
DRIVETRAIN dt_miata_vr_lim_95_a @0x0:u16=107 @0x2:u16=100
DRIVETRAIN dt_miata_vspl2_93_a @0x0:u16=107 @0x2:u16=100
DRIVETRAIN dt_micra_12c_5d_03_a @0x0:u16=92 @0x2:u16=100
ENGINE en_mm_r_tmv_01_a @0x1A:u16=140 @0x1C:u16=1500
CHASSIS ch_motersport_elise_99_a @0xE:u16=1020 @0x10:u16=1060
DRIVETRAIN dt_motersport_elise_99_a @0x2:u16=165
DRIVETRAIN dt_mr2_spyder_us_99_a @0x0:u16=100
DRIVETRAIN dt_mr2_spyder_v_us_02_a @0x0:u16=100 @0x2:u16=121
CHASSIS ch_mustang_gt_05_a @0x1C:u8=53
DRIVETRAIN dt_n360_67_a @0x0:u16=40 @0x2:u16=50
CHASSIS ch_nismo400r_96_a @0xE:u16=1000 @0x10:u16=1000 @0x1C:u8=57
RACINGMODIFY rm_nismo400r_96_a @0xD:u8=2 @0xE:u8=2 @0xF:u8=2 @0x10:u8=8 @0x11:u8=8 @0x12:u8=8
DRIVETRAIN dt_nismo400r_96_a @0x0:u16=104
CHASSIS ch_nsx_01_a @0xE:u16=990
CHASSIS ch_nsx_90_a @0xE:u16=970 @0x10:u16=990
CHASSIS ch_nsx_93_a @0xE:u16=970 @0x10:u16=990
CHASSIS ch_nsx_95_a @0xE:u16=970 @0x10:u16=990
CHASSIS ch_nsx_97_a @0xE:u16=970
CHASSIS ch_nsx_99_a @0xE:u16=980 @0x10:u16=1000
CHASSIS ch_nsx_r_01_a @0x10:u16=1060
CHASSIS ch_nsx_r_02_a @0xE:u16=1010 @0x10:u16=1060
CHASSIS ch_nsx_r_92_a @0x10:u16=1060
CHASSIS ch_nsx_r_proto_lm_01_a @0xE:u16=1030 @0x10:u16=1080
DRIVETRAIN dt_nsx_r_proto_lm_01_a @0x0:u16=100 @0x2:u16=168
CHASSIS ch_nsx_r_proto_lm_road_01_a @0xE:u16=1010 @0x10:u16=1070
CHASSIS ch_nsx_s_97_a @0xE:u16=970
CHASSIS ch_nsx_s_99_a @0xE:u16=980 @0x10:u16=1000
CHASSIS ch_nsx_s_zero_99_a @0xE:u16=980 @0x10:u16=1000
CHASSIS ch_opel_calibra_race_94_a @0xE:u16=970 @0x10:u16=1020
DRIVETRAIN dt_opel_calibra_race_94_a @0x0:u16=60 @0x2:u16=220
CHASSIS ch_opel_speedster_turbo_00_a @0x6:u16=930 @0xC:u16=930
DRIVETRAIN dt_opel_speedster_turbo_00_a @0x2:u16=100
CHASSIS ch_opel_tigra_16i_99_a @0x1C:u8=65
DRIVETRAIN dt_opel_tigra_16i_99_a @0x2:u16=100
CHASSIS ch_pajero_parisdakar_rally_85_a @0xE:u16=980 @0x10:u16=980
RACINGMODIFY rm_pajero_parisdakar_rally_85_a @0xD:u8=14 @0xE:u8=22 @0xF:u8=22 @0x10:u8=13 @0x11:u8=22 @0x12:u8=22
CHASSIS ch_panoz_esperante_race_98_a @0x6:u16=962 @0xC:u16=962 @0x1D:u8=21
CHASSIS ch_pt_cruiser_00_a @0x6:u16=1450 @0xC:u16=1450 @0xE:u16=950 @0x10:u16=950 @0x1D:u8=30
DRIVETRAIN dt_pt_cruiser_00_a @0x2:u16=100
ENGINE en_pt_cruiser_00_a @0x10:u32=45 @0x1C:u16=2240 @0x1E:u16=1105 @0x20:u16=1240 @0x22:u16=1395 @0x24:u16=1530 @0x26:u16=1735 @0x28:u16=1990 @0x2A:u16=2240 @0x2C:u16=2200 @0x2E:u16=2090 @0x30:u16=1979 @0x32:u16=1750 @0x34:u16=1480
CHASSIS ch_r32_gtr_stune_00_a @0xE:u16=990
CHASSIS ch_r32_gtr_v2_94_a @0xE:u16=970
CHASSIS ch_r32_skyline_gtr_89_a @0xE:u16=970
CHASSIS ch_r32_skyline_gtr_91_a @0xE:u16=970
CHASSIS ch_r32_skyline_gtr_n1_91_a @0xE:u16=970
CHASSIS ch_r32_skyline_gtr_v_93_a @0xE:u16=970
CHASSIS ch_r32_skyline_gtr_v_n1_93_a @0xE:u16=970
CHASSIS ch_r33_gtr_v_97_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_r33_skyline_gtr_95_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_r33_skyline_gtr_96_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_r33_skyline_gtr_97_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_r33_skyline_gtr_n1_95_a @0x6:u16=1500 @0xC:u16=1500 @0xE:u16=980 @0x10:u16=980
CHASSIS ch_r33_skyline_gtr_v_95_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_r33_skyline_gtr_v_96_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_r33_skyline_gtr_v_lm_96_a @0xE:u16=980 @0x10:u16=980
CHASSIS ch_r34_gtr_m_01_a @0xE:u16=1010 @0x10:u16=1010
CHASSIS ch_r34_gtr_rtune_99_a @0xE:u16=1020 @0x10:u16=1020
CHASSIS ch_r34_gtr_v2_00_a @0xE:u16=1020 @0x10:u16=1020
CHASSIS ch_r34_gtr_v_99_a @0xE:u16=1020 @0x10:u16=1020
)",
R"(
CHASSIS ch_r34_gtr_v_gtcolor_01_a @0xE:u16=1020 @0x10:u16=1020
CHASSIS ch_r34_gtr_v_gtcolor_pc_01_a @0xE:u16=1020 @0x10:u16=1020
CHASSIS ch_r34_skyline_gtr_00_a @0xE:u16=1010 @0x10:u16=1010
CHASSIS ch_r34_skyline_gtr_99_a @0xE:u16=1010 @0x10:u16=1010
CHASSIS ch_r34_skyline_gtr_sc_mp2_99_a @0xE:u16=1010 @0x10:u16=1010
CHASSIS ch_r34_skyline_gtr_sc_mp3_00_a @0xE:u16=1010 @0x10:u16=1010
CHASSIS ch_r34_skyline_gtr_v_n1_99_a @0x6:u16=1528 @0xC:u16=1528 @0xE:u16=1020 @0x10:u16=1020
CHASSIS ch_r34_skyline_v2_n1_00_a @0x6:u16=1528 @0xC:u16=1528 @0xE:u16=1020 @0x10:u16=1020
DRIVETRAIN dt_r8_race_01_a @0x0:u16=110
CHASSIS ch_razo_silvia_01_a @0xE:u16=990 @0x10:u16=1030
CHASSIS ch_rs200_rally_85_a @0xE:u16=980 @0x10:u16=980
RACINGMODIFY rm_rs200_rally_85_a @0xD:u8=14 @0xE:u8=22 @0xF:u8=22 @0x10:u8=13 @0x11:u8=22 @0x12:u8=22
CHASSIS ch_rsc_tmv_lm_01_a @0xE:u16=1020 @0x10:u16=1020
RACINGMODIFY rm_rsc_tmv_lm_01_a @0xD:u8=18 @0xE:u8=30 @0xF:u8=30 @0x10:u8=18 @0x11:u8=30 @0x12:u8=30
CHASSIS ch_rx7_a3_eu_90_a @0x1C:u8=50
CHASSIS ch_rx7_gt_lim_eu_85_a @0x1C:u8=50
CHASSIS ch_rx7_gtx_eu_90_a @0x1C:u8=50
CHASSIS ch_s14_silvia_ks_aero_93_a @0x1C:u8=55
CHASSIS ch_s14_silvia_qs_aero_93_a @0x1C:u8=55
DRIVETRAIN dt_s14_silvia_qs_aero_93_a @0x2:u16=100
CHASSIS ch_s14_silvia_qs_aero_96_a @0x1C:u8=55
DRIVETRAIN dt_s14_silvia_qs_aero_96_a @0x2:u16=100
DRIVETRAIN dt_s2000_a_99_a @0x0:u16=145
DRIVETRAIN dt_s2000_typev_us_00_a @0x0:u16=145
DRIVETRAIN dt_s2000_typev_us_01_a @0x0:u16=145
DRIVETRAIN dt_s2000_us_01_a @0x0:u16=145
DRIVETRAIN dt_s2000_us_04_a @0x0:u16=145
ENGINE en_s2000_us_04_a @0x10:u32=127 @0x14:u32=29 @0x1A:u16=242 @0x1C:u16=2250 @0x1E:u16=1950 @0x20:u16=2060 @0x22:u16=2100 @0x24:u16=2110 @0x26:u16=2110 @0x28:u16=2120 @0x2A:u16=2130 @0x2C:u16=2170 @0x2E:u16=2220 @0x30:u16=2250 @0x32:u16=2250 @0x34:u16=2250 @0x36:u16=2165 @0x38:u16=1950 @0x3A:u16=1650 @0x3C:u16=1300
DRIVETRAIN dt_s800_rsc_68_a @0x0:u16=60 @0x2:u16=120
CHASSIS ch_saleen_s7_02_a @0x1C:u8=40
ENGINE en_sc300_us_97_a @0x0:u8=139 @0xC:u8=3 @0x10:u8=9 @0x14:u8=50 @0x18:u8=78 @0x19:u8=0 @0x1A:u8=225 @0x1B:u8=0 @0x1C:u8=84 @0x1D:u8=11 @0x1E:u8=138 @0x1F:u8=7 @0x20:u8=102 @0x21:u8=8 @0x22:u8=76 @0x23:u8=9 @0x24:u8=216 @0x25:u8=9 @0x26:u8=70 @0x27:u8=10 @0x28:u8=160 @0x29:u8=10 @0x2A:u8=250 @0x2B:u8=10 @0x2C:u8=54 @0x2D:u8=11 @0x2E:u8=54 @0x2F:u8=11 @0x30:u8=230 @0x31:u8=10 @0x32:u8=130 @0x33:u8=10 @0x34:u8=56 @0x35:u8=9 @0x36:u8=218 @0x37:u8=7 @0x38:u8=0 @0x39:u8=0 @0x50:u8=68 @0x51:u8=70 @0x54:u8=13 @0x62:u8=0 @0x6D:u8=68
CHASSIS ch_slr_mclaren_03_a @0x1C:u8=50
ENGINE en_spoon_fit_03_a @0x1A:u16=126 @0x1C:u16=1710
CHASSIS ch_ssr_03_a @0x6:u16=2160 @0xC:u16=2160 @0x1D:u8=46
CHASSIS ch_starion_4wd_gpb_84_a @0xE:u16=980 @0x10:u16=980
RACINGMODIFY rm_starion_4wd_gpb_84_a @0xD:u8=14 @0xE:u8=22 @0xF:u8=22 @0x10:u8=13 @0x11:u8=22 @0x12:u8=22
CHASSIS ch_storm_v12_race_99_a @0x6:u16=1100 @0xC:u16=1100 @0x1C:u8=51 @0x1D:u8=24
CHASSIS ch_stratos_wrc_77_a @0xE:u16=960 @0x10:u16=980
RACINGMODIFY rm_stratos_wrc_77_a @0xD:u8=12 @0xE:u8=20 @0xF:u8=20 @0x10:u8=12 @0x11:u8=20 @0x12:u8=20
DRIVETRAIN dt_stratos_wrc_77_a @0x2:u16=100
ENGINE en_supra_30gt_turbo_a_88_a @0x1A:u16=270 @0x1C:u16=3650 @0x1E:u16=2085 @0x20:u16=2500 @0x22:u16=3110 @0x24:u16=3550 @0x26:u16=3650 @0x28:u16=3650 @0x2A:u16=3640 @0x2C:u16=3620 @0x2E:u16=3590 @0x30:u16=3490 @0x32:u16=3100 @0x34:u16=2500 @0x36:u16=1950
CHASSIS ch_supra_rz_97_a @0x1C:u8=53
CHASSIS ch_supra_szr_97_a @0x1C:u8=52
DRIVETRAIN dt_takata_dome_nsx_03_a @0x0:u16=110
CHASSIS ch_trueno_gt_apex_83_a @0x1C:u8=55
DRIVETRAIN dt_trueno_gt_apex_83_a @0x2:u16=100
CHASSIS ch_trueno_gt_apex_shigeno_00_a @0x1C:u8=54
DRIVETRAIN dt_trueno_gt_apex_shigeno_00_a @0x2:u16=100
GENERIC_CAR trueno_gt_apex_shigeno_00 @0x16:u8=0
CHASSIS ch_tt_00_a @0x1C:u8=57
CHASSIS ch_tt_coupe_32_03_a @0x1C:u8=59
DRIVETRAIN dt_tt_coupe_32_03_a @0x2:u16=250
CHASSIS ch_vertigo_race_04_a @0x6:u16=930 @0xC:u16=930
ENGINE en_vertigo_race_04_a @0x1A:u16=382 @0x1C:u16=3276 @0x6F:u8=42
DRIVETRAIN dt_xa_15s_2wd_03_a @0x0:u16=110 @0x2:u16=90
DRIVETRAIN dt_xb_15z_x_2wd_03_a @0x0:u16=110 @0x2:u16=90
CHASSIS ch_xsara_wrc_99_a @0xE:u16=1020
RACINGMODIFY rm_xsara_wrc_99_a @0xD:u8=15 @0xE:u8=25 @0xF:u8=25 @0x10:u8=15 @0x11:u8=25 @0x12:u8=25
DRIVETRAIN dt_z_act_70_a @0x0:u16=40 @0x2:u16=50
DRIVETRAIN dt_zonda_c12_00_a @0x0:u16=175
DRIVETRAIN dt_zonda_c12s_00_a @0x0:u16=175
DRIVETRAIN dt_zonda_c12s_gmv_02_a @0x0:u16=175
CHASSIS ch_zz2_00_a @0xE:u16=1000 @0x1C:u8=45
)" };
