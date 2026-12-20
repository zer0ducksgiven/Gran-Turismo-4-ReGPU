#pragma once
// Vspec's used cars: older cars that GT4 (US) never puts on a used lot, and the everyday ones that make room for them.
// Our own choice. The colour counts are the disc's (CAR_VARIATION), so that a list names a colour the car has.
struct UsedCar
{
    const char* name;
    int colours;
};
// the lots: to 1989, 1990 to 1995, from 1996
inline constexpr UsedCar kUsed80s[] = { { "_1100_standard_type11_49", 2 }, { "_2cv_typea_54", 3 }, { "_360_58", 3 }, { "elan_s1_62", 8 }, { "e_type_coupe_61", 17 },
    { "giulia_sprint_s_63", 3 }, { "sports_800_65", 2 }, { "spider_duetto_66", 7 }, { "skyline_2000gtb_67", 2 }, { "karmann_ghia_type1_1500_68", 5 },
    { "camaro_ss_69", 18 }, { "pontiac_gto_389_348_64", 15 }, { "_1300_coupe_9s_70", 9 }, { "mini_marcos_gt_70", 6 }, { "_240zg_71", 3 }, { "europa_special_71", 9 },
    { "cuda_440_6_71", 27 }, { "lancer_1600gsr_73", 4 }, { "_2002_turbo_73", 4 }, { "a310_1600ve_73", 1 }, { "alpine_a110_16s_73", 1 }, { "spitfire_1500_74", 11 },
    { "golf_gti_76", 5 }, { "fairlady_z_280zl_2s_78", 7 }, { "mirage_1400glx_78", 4 }, { "a112_abarth_79", 9 }, { "civic_1500_cx_3d_79", 1 }, { "quattro_82", 6 },
    { "rs200_84", 2 }, { "buick_gnx_87", 1 }, { "esprit_turbo_hc_87", 3 } };
inline constexpr UsedCar kUsed90s[] = { { "corvette_zr1_90", 10 }, { "_190e_evo2_91", 1 } };
inline constexpr UsedCar kUsedLate[] = { { "eagle_talon_esi_97", 7 }, { "lexus_is200_rs200_98", 8 }, { "lexus_is_us_98", 8 }, { "hommell_rs_berlinetta_99", 6 },
    { "insight_mt_99", 5 }, { "motersport_elise_99", 8 }, { "viper_gts_99", 3 }, { "beetle_20_00", 11 }, { "beetle_rsi_00", 1 }, { "camaro_ss_00", 8 },
    { "corvette_z06_00", 5 }, { "coupe_turboplus_00", 5 }, { "barchetta_gd_00", 6 }, { "elise2000_00", 13 }, { "opel_speedster_00", 9 }, { "pt_cruiser_00", 9 },
    { "punto_hgt_abarth_00", 4 }, { "tuscan_speed6_00", 22 }, { "vitz_rs15_00", 6 }, { "xantia_30i_v6_exclusive_00", 12 }, { "r34_skyline_gtr_00", 6 } };

// on most weeks' lists: each gives up its place about every other week
inline constexpr const char* kUsedEveryday[] = { "minica_dungun_zz_89", "pao_89", "today_g_85", "s13_ks_88", "s13_silvia_qs_88", "carina_ed_20x_4ws_89", "be1_87",
    "city_turbo2_83", "civic_1500_25i_3d_83", "crx_15i_83", "exa_canopy_las_88", "levin_gt_apex_83", "accord_coupe_us_88", "miata_us_89", "civic_sir2_91",
    "civic_sir2_92", "civic_sir2_93", "s13_ks_91", "s13_silvia_qs_91", "beat_f_92", "cappuccino_91", "move_cx_2wd_95", "demio_glx_99", "vitz_f_99",
    "march_g_2wd_3dr_99", "cube_x_98", "vitz_euro_00", "move_srxx_2wd_97", "move_srxx_4wd_97", "mira_tr_xx_avar_97", "wagon_r_rr_98", "storia_cx_2wd_98",
    "storia_cx_4wd_98", "midget2_d_type_98", "fto_gr_97", "prelude_s_96", "prelude_s_98", "_3000gt_sl_96", "_3000gt_sl_98", "impreza_wg_wrx_99" };
