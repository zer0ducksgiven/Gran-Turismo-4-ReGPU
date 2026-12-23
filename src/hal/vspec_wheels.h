// Written by a script from the disc's tables and models: the wheels of car makers and tuners that can be fitted (they are in the
// WHEEL table and have a small picture), by maker, each with the car that comes on it ("-" where the US disc has no such car).
struct WheelMaker
{
    const char *name, *logo; // the picture piece/tuner_logo2/<logo>
    const char* wheels;      // 8 letters each
    const char* cars;        // their cars, with a space after each
};
const WheelMaker kWheelMakers[] = {
    { "Acura", "acura",
        "acra0001acra0009acra0008acra0002acra0014acra0003acra0004acra0012acra0015acra0016",
        "acura_cl_types_01 acura_cl_types_03 acura_dnx_02 acura_integra_typer_01 acura_nsx_32l_04 acura_nsx_91 acura_nsx_32l_"
        "97 acura_rsx_s_04 - - " },
    { "Alfa Romeo", "alfaromeo",
        "alfa0002alfa0004alfa0005alfa0006alfa0011alfa0001alfa0010alfa0012alfa0007alfa0008alfa0009",
        "_147_20_twinspark_02 _147_gta_02 _155_v6ti_dtm_93 _156_25v6_98 _166_25v6_24v_s_98 giulia_sprint_gta_65 giulia_sprint"
        "_s_63 alfa_gt_32_v6_24v_04 gtv_30v6_v24_01 spider_duetto_66 alfa_spider_30v6_01 " },
    { "Alpine", "alpine",
        "alpr0001alpr0002",
        "alpine_a110_16s_73 a310_1600ve_73 " },
    { "Amuse", "amuse",
        "amus0003amus0001",
        "amuse_carbonr_04 amuse_s2000_04 " },
    { "ASL", "asl",
        "asl_0002",
        "garaiya_02 " },
    { "Aston Martin", "astonmartin",
        "asmt0005asmt0002asmt0004",
        "db9_03 v8_vantage_99 vanquish_04 " },
    { "Audi", "audi",
        "audi0003audi0001audi0004audi0012audi0013audi0016audi0017audi0011audi0007audi0005audi0006audi0009audi0002audi0014",
        "tt_dtm_02 a2_14_02 a3_32_quattro_03 a4_dtm_04 lemans_quattro_03 nuvolari_quattro_03 pikespeak_quattro_03 quattro_82 "
        "rs4_01 rs6_02 s3_02 s4_03 tt_00 tt_coupe_32_03 " },
    { "Autobianchi", "autobianchi",
        "atbc0001",
        "a112_abarth_79 " },
    { "Bentley", "bentley",
        "bntl0001",
        "exp_speed8_03 " },
    { "Blitz", "blitz",
        "bltz0001",
        "blitz_r34_d1_04 " },
    { "BMW", "bmw",
        "bmw_0002bmw_0015bmw_0005bmw_0013bmw_0010bmw_0011bmw_0014bmw_0004bmw_0009",
        "_120i_04 _2002_turbo_73 _320i_etcc_03 _330i_05 m3_04 m3_csl_03 m5_05 v12_lmr_99 z4_30i_03 " },
    { "Buick", "buick",
        "buic0001",
        "buick_gnx_87 " },
    { "Cadillac", "cadillac",
        "cadi0001",
        "cien_dmv_02 " },
    { "Callaway", "callaway",
        "calw0001",
        "c12_03 " },
    { "Chevrolet", "chevrolet",
        "chev0015chev0016chev0009chev0005chev0003chev0008chev0007chev0011chev0006chev0010chev0013chev0017chev0004",
        "camaro_irocz_88 camaro_race_00 camaro_ss_00 camaro_z28_coupe_97 chevelle_ss_454_ls6_70 corvette_cr5_00 corvette_conv"
        "ertible_54 corvette_coupe_63 corvette_gs_96 corvette_z06_00 corvette_zr1_90 silverado_sst_02 ssr_03 " },
    { "Chrysler", "chrysler",
        "chry0009chry0002chry0004chry0003",
        "_300c_05 crossfire_04 pt_cruiser_00 - " },
    { "Citroen", "citroen",
        "citr0005citr0002citr0001citr0003citr0006citr0004",
        "_2cv_typea_54 c3_16_02 c5_v6_exclusive_03 xantia_30i_v6_exclusive_00 xsara_wrc_99 xsara_vtr_03 " },
    { "Cizeta", "cizeta",
        "cizt0001",
        "cizeta_v16t_94 " },
    { "Daihatsu", "daihatsu",
        "daih0004daih0002daih0007daih0006daih0009daih0011daih0003",
        "copen_activetop_02 mira_tr_xx_avar_97 move_custom_rs_lim_4wd_02 move_cx_2wd_95 move_srxx_2wd_97 storia_cx_4wd_98 sto"
        "ria_x4_98 " },
    { "DMC", "dmc",
        "dmc_0001",
        "dmc12_stage2_04 " },
    { "Dodge", "dodge",
        "dodg0009dodg0003dodg0002dodg0004",
        "ram_1500_hemi_4cab_04 srt4_03 viper_gts_99 viper_gtsr_00 " },
    { "Eagle", "eagle",
        "egle0001",
        "eagle_talon_esi_97 " },
    { "Fiat", "fiat",
        "fiat0001fiat0007fiat0003fiat0004fiat0002fiat0005",
        "_500_f_65 _500_r_72 barchetta_gd_00 coupe_turboplus_00 panda_super_ie_90 punto_hgt_abarth_00 " },
    { "Ford", "ford",
        "fdeu0002fdeu0001fdeu0005fdeu0007ford0004ford0014fdeu0006ford0011ford0008fdeu0003fdeu0004ford0012ford0005",
        "escort_wrc_98 focus_wrc_99 focus_rs_02 focus_st170_jp_03 ford_gt_concept_dmv_02 ford_gt_lm_sp2_04 ka_01 mustang_gt_0"
        "5 mustang_svt_cobrar_00 rs200_84 rs200_rally_85 svt_f150_lightning_03 taurus_sho_98 " },
    { "FPV", "fpv",
        "fpv_0001fpv_0002",
        "fpv_f6_typhoon_04 fpv_gt_04 " },
    { "Gillet", "gillet",
        "glet0001",
        "vertigo_race_04 " },
    { "Ginetta", "ginetta",
        "gntt0001",
        "ginetta_g4_64 " },
    { "Holden", "holden",
        "hold0001",
        "monaro_cv8_04 " },
    { "Hommell", "hommell",
        "homl0001",
        "hommell_rs_berlinetta_99 " },
    { "Honda", "honda",
        "hond0009hond0040hond0083hond0059hond0006hond0011hond0069hond0007hond0043hond0089hond0002hond0082hond0033hond0008"
        "hond0062hond0017hond0012hond0019hond0036hond0035hond0063hond0028hond0013hond0087hond0073hond0075hond0031hond0037"
        "hond0004hond0061hond0021hond0038hond0014hond0001hond0066hond0015hond0023hond0016hond0039hond0020hond0022hond0034"
        "hond0047",
        "_1300_coupe_9s_70 accord_coupe_exv6_6_03 accord_euror_00 accord_euro_r_02 crx_15i_83 beat_91 beat_f_92 city_turbo2_8"
        "3 civic_1500_25i_3d_83 civic_1500_cx_3d_79 civic_sir2_91 civic_r_97 civic_r_01 crx_sir_90 element_03 fit_w_ff_01 ins"
        "ight_mt_99 integra_r_98 integra_r_03 integra_r_lm_01 life_step_van_72 mobil_nsx_01 n360_67 nsx_01 nsx_90 nsx_95 nsx_"
        "r_02 nsx_r_92 nsx_s_zero_97 nsx_r_proto_lm_road_01 odyssey_l_4wd_03 prelude_si_vtec_91 prelude_sir_96 prelude_s_96 s"
        "500_63 s800_66 takata_dome_nsx_03 today_g_85 z_act_70 - - - - " },
    { "HPA", "hpa",
        "hpa_0001",
        "hpa_golf_r32_04 " },
    { "Hyundai", "hyundai",
        "hydi0005hydi0002hydi0006hydi0001",
        "accent_wrc_01 clix_concept_01 hcd6_concept_01 - " },
    { "Infiniti", "infiniti",
        "infi0001infi0003",
        "infiniti_fx45_dmv_02 infiniti_g35_03 " },
    { "Isuzu", "isuzu",
        "isuz0001isuz0003isuz0002",
        "_117_coupe_68 bellett_1600_gtr_69 piazza_xe_81 " },
    { "Jaguar", "jaguar",
        "jagu0006jagu0002jagu0004jagu0003jagu0005jagu0001",
        "e_type_coupe_61 s_type_r_02 xj220_gt_road_92 xj220_gt_race_92 xkr_coupe_99 xkr_rperform_02 " },
    { "Jensen", "jensen",
        "jens0001",
        "interceptor_mk3_74 " },
    { "Lancia", "lancia",
        "lnca0005lnca0003",
        "delta_hf_integrale_evo_91 stratos_73 " },
    { "Land Rover", "landrover",
        "lndr0001",
        "land_range_stormer_04 " },
    { "Lotus", "lotus",
        "lotu0008lotu0010lotu0011lotu0002lotu0003lotu0009lotu0006lotu0012lotu0001lotu0005",
        "elan_s1_62 elise_111r_04 elise_111s_03 elise2000_00 elise_190_98 elise_type72_01 esprit_sport350_00 esprit_v8_se_98 "
        "europa_special_71 motersport_elise_99 " },
    { "Marcos", "marcos",
        "mrcs0001",
        "mini_marcos_gt_70 " },
    { "Mazda", "mazda",
        "mazd0021mazd0015mazd0057mazd0009mazd0006mazd0053mazd0017mazd0075mazd0007mazd0023mazd0025mazd0074mazd0024mazd0038"
        "mazd0001mazd0003mazd0028mazd0008mazd0002mazd0004mazd0005mazd0010mazd0014mazd0016mazd0018mazd0020mazd0022mazd0026"
        "mazd0033mazd0034mazd0037mazd0040mazd0052mazd0066mazd0067mazd0068mazd0071mazd0085mazd0088",
        "az1_92 carol_360_deluxe_62 demio_glx_99 demio_sport_03 kusabi_concept_03 mazdaspeed_6_05 rx7_a3_eu_90 rx7_lm_race_00"
        " rx7_spiritr_a_02 rx7_r_br_01 rx7_rs_98 rx7_rsr_97 rx7_rz_00 rx8_concept_01 rx8_tmv_01 rx8_lm_01 rx8_typee_03 rx8_ty"
        "pes_03 - - - - - - - - - - - - - - - - - - - - - " },
    { "Mercedes-Benz", "mercedes",
        "mbnz0015mbnz0004mbnz0010mbnz0007mbnz0008mbnz0006mbnz0012mbnz0016mbnz0009mbnz0001mbnz0013mbnz0014mbnz0011mbnz0018",
        "_190e_evo2_91 _300sl_coupe_54 a160_98 cl600_00 clk55_00 clk_race_00 e55_amg_02 sl500_98 sl500_02 sl55_amg_02 sl600_0"
        "4 sl65_amg_04 slk230_komp_98 slr_mclaren_03 " },
    { "Mercury", "mercury",
        "mcry0001",
        "cougar_xr7_67 " },
    { "MG", "mg",
        "mg_30001mg_30002",
        "tf160_03 mgf_vvc_97 " },
    { "Mine's", "mines",
        "mine0002",
        "mines_evo6_00 " },
    { "Mini", "mini",
        "mini0003mini0001mini0002",
        "mini_cooper_02 mini_cooper_s_02 mini_one_02 " },
    { "Mitsubishi", "mitsubishi",
        "mits0022mits0014mits0040mits0071mits0011mits0004mits0031mits0044mits0055mits0012mits0013mits0008mits0015mits0009"
        "mits0019mits0027mits0026mits0002mits0042mits0024mits0001mits0043mits0016mits0023mits0039mits0020mits0054mits0021"
        "mits0047mits0049mits0050",
        "airtrek_turbo_02 colt_15_sportx_02 cz3_tar_tmv_01 eclipse_gt_06 eclipse_spyder_gts_03 fto_gpr_97 fto_gr_94 galant_gt"
        "o_mr_70 galant_vr4_89 hsr2_concept_89 i_concept_03 lancer_evo_gsr_92 lancer_evo4_wrc_97 lancer_evo5_gsr_98 lancer_ev"
        "o6_gsr_99 lancer_evo6_tommi_gsr_00 evo6_wrc_99 lancer_evo7_gsr_01 lancer_evo7_gta_02 lancer_evo7_rs_01 lancer_evo8_g"
        "sr_03 lancer_ex_1800gsr_ic_turbo_83 legnum_vr4_v_98 minica_dungun_zz_89 mirage_1400glx_78 mirage_cyborg_zr_97 pajero"
        "_evo_sp_03 starion_4wd_gpb_84 - - - " },
    { "Mugen", "mugen",
        "mugn0001",
        "mugen_s2000_00 " },
    { "Nismo", "nismo",
        "nism0005nism0002nism0001nism0006nism0004nism0003",
        "nismo270r_94 nismo400r_96 nismo_fairlady_z_ztune_03 nismo_gtr_lm_95 r34_gtr_rtune_99 r32_gtr_stune_00 " },
    { "Nissan", "nissan",
        "niss0088niss0122niss0035niss0018niss0092niss0013niss0112niss0019niss0034niss0042niss0055niss0059niss0093niss0063"
        "niss0089niss0020niss0033niss0028niss0066niss0110niss0036niss0065niss0005niss0101niss0105niss0056niss0057niss0109"
        "niss0077niss0069niss0045niss0080niss0016niss0083niss0084niss0040niss0041niss0068niss0086niss0087niss0060niss0090"
        "niss0091niss0002niss0006niss0008niss0009niss0022niss0025niss0043niss0094",
        "r34_gtr_v_gtcolor_pc_01 _350z_gt4_05 be1_87 bluebird_1600dx_67 bluebird_ht_1800sss_79 bluebird_1600sss_rally_69 cals"
        "onic_gtr_00 cube_ex_2wd_02 cube_x_98 exa_canopy_las_88 fairlady_2000_68 fairlady_z_280zl_2s_78 fairlady_z_300zx_83 f"
        "airlady_z_st_02 gtr_concept_tmv_01 march_g_2wd_3dr_99 micra_12c_5d_03 mm_r_tmv_01 pao_89 penzoil_gtr_99 r89c_89 silv"
        "ia_65 s13_ks_88 s13_silvia_qs_88 s14_silvia_qs_aero_93 s15_specr_aero_99 s15_silvia_specs_aero_99 kpgc110_skyline_gt"
        "r_73 r32_skyline_gtr_89 r33_skyline_gtr_95 r34_skyline_gtr_99 r32_skyline_gtr_v_93 r31_skyline_gtsr_87 r32_skyline_g"
        "tst_m_89 r32_skyline_gts25_s_91 r30_skyline_ht2000_rsx_tc_84 r30_skyline_ht2000_turbo_rs_83 kpgc10_skyline_gtr_70 sk"
        "yline_300gt_01 skyline_350gt8_02 skyline_sport_coupe_60 stagea_25t_rs_fours_98 stagea_260rs_autech_98 - - - - - - - "
        "- " },
    { "Opel", "opel",
        "opel0002opel0003opel0006opel0007opel0001opel0004",
        "opel_astra_race_00 opel_calibra_race_94 opel_speedster_00 opel_speedster_turbo_00 opel_tigra_16i_99 opel_vectra_32v6"
        "_jp_03 " },
    { "Opera", "opera",
        "opra0001",
        "opera_s2000_04 " },
    { "Peugeot", "peugeot",
        "peug0009peug0005peug0006peug0007peug0011peug0010peug0003peug0008peug0004peug0002",
        "_106_rally_03 _106_s16_03 _205_t16_85 _205_t16_rally_85 _206_rc_03 _206_s16_99 _206cc_20_01 _307_xsi_04 _406_coupe_3"
        "0_98 - " },
    { "Plymouth", "plymouth",
        "plym0001",
        "cuda_440_6_71 " },
    { "Polyphony", "polyphony",
        "pdi_001wpdi_002wpdi_003wpdi_004wpdi_006wpdi_007wpdi_008wpdi_009wpdi_010wpdi_011wpdi_012wpdi_013wpdi_014wpdi_015w"
        "pdi_016wpdi_017wpdi_018w",
        "- - - - - - - - - - - - - - - - - " },
    { "Pontiac", "pontiac",
        "pont0005pont0004pont0003pont0001pont0002",
        "pontiac_gto_57_coupe_04 solstice_dmv_02 sunfire_gxp_02 pontiac_gto_389_348_64 pontiac_vibe_gt_03 " },
    { "Proto Motors", "proto",
        "prot0001",
        "spirra_46_v8_04 " },
    { "RE Amemiya", "re_amemiya",
        "re__0001re__0006re__0005re__0004re__0008re__0007",
        "clio_renaultsport_20_02 clio_sport_v6_00 clio_sport_race_00 avantime_30_v6_bvm6_02 megane_20_16v_02 megane_20_ide_00"
        " " },
    { "Rover", "rover",
        "rov10001",
        "- " },
    { "RUF", "ruf",
        "ruf_0004",
        "_3400s_00 " },
    { "Saleen", "saleen",
        "slen0001",
        "saleen_s7_02 " },
    { "Scion", "scion",
        "sion0001",
        "xa_15s_2wd_03 " },
    { "SEAT", "seat",
        "seat0001",
        "ibiza_cupra_r_04 " },
    { "Shelby", "shelby",
        "slby0002",
        "gt350_r_65 " },
    { "Spoon", "spoon",
        "spon0005spon0003",
        "spoon_integra_r_99 spoon_s2000_race_00 " },
    { "Subaru", "subaru",
        "subr0019subr0003subr0006subr0001subr0029subr0024subr0005subr0021subr0017subr0007subr0009subr0013subr0014subr0012"
        "subr0030",
        "impreza_22b_98 impreza_wrc_03 impreza_wrc_99 impreza_wrx_sti_02 impreza_wrx_sti_c_04 impreza_wrx_sti2_95 impreza_wrx"
        "_sti6_99 impreza_wg_sti_00 impreza_wg_wrx_99 legacy_sdn_20gt_b_03 legacy_b4_30r_03 legacy_b4_blitzen_00 legacy_b4_rs"
        "k_98 legacy_gtb_96 _360_58 " },
    { "Suzuki", "suzuki",
        "suzk0009suzk0011suzk0001suzk0007suzk0003suzk0005suzk0008suzk0004suzk0006suzk0010",
        "lapin_turbo_4wd_02 altoworks_rsz_97 cappuccino_91 cappuccino_95 concept_s2_03 escudo_pikespeak_98 gsx_r_4_tmv_01 kei"
        "_works_4wd_02 mr_wagon_sport_04 wagon_r_rr_98 " },
    { "Tickford", "tickford",
        "tkfd0001",
        "falcon_xr8_race_00 " },
    { "Tommykaira", "tommykaira",
        "tkir0001tkir0002",
        "zzs_00 zz2_00 " },
    { "TOM'S", "toms",
        "toms0001",
        "toms_chaser_00 " },
    { "Toyota", "toyota",
        "toyt0044toyt0067toyt0054toyt0011toyt0022toyt0013toyt0003toyt0049toyt0042toyt0023toyt0004toyt0065toyt0016toyt0053"
        "toyt0058toyt0015toyt0026toyt0010toyt0008toyt0037toyt0043toyt0076toyt0005toyt0048toyt0002toyt0056toyt0062toyt0074"
        "toyt0025toyt0039toyt0050toyt0007toyt0018toyt0019toyt0020toyt0021toyt0024toyt0031toyt0038toyt0041toyt0057toyt0059"
        "toyt0060",
        "trueno_gt_apex_shigeno_00 _2000_gt_67 caldina_gt_four_02 carina_ed_20x_4ws_89 celica_1600gt_70 celica_2000gt_r_86 ce"
        "lica_gt_four_98 celica_gtr_4ws_91 celica_st185_wrc_95 celica_wrc_95 celica_ss2_97 celica_ss2_99 levin_bzr_98 runx_z_"
        "aero_tourer_02 mr2_1600_g_86 mr2_1600_glim_sc_86 mr2_gts_97 prius_g_02 prius_g_touring_03 rsc_tmv_lm_01 sera_92 spor"
        "ts_800_65 trueno_gt_apex_83 starlet_granza_v_97 supra_25gt_ttr_90 supra_30gt_turbo_a_88 tacoma_x_runner_04 vitz_f_99"
        " vitz_rs15_00 vitz_euro_00 voltz_s_2wd_02 will_vs_01 - - - - - - - - - - - " },
    { "TRD", "trd",
        "trd_0001",
        "trd_celica_sportm_00 " },
    { "Trial", "trial",
        "tral0001",
        "trial_celica_ss2_03 " },
    { "Triumph", "triumph",
        "tr_20001",
        "spitfire_1500_74 " },
    { "TVR", "tvr",
        "tvr_0001tvr_0003tvr_0007",
        "cerbera_speed6_97 griffith_500_94 tamora_02 " },
    { "Volkswagen", "volkswagen",
        "vw__0004vw__0009vw__0016vw__0001vw__0007vw__0015vw__0002vw__0006vw__0014vw__0003vw__0013vw__0011vw__0005vw__0012"
        "vw__0010vw__0008",
        "_1100_standard_type11_49 bora_v6_4m_01 golf_gti_76 golf_gti_01 golf_r32_3d_03 golf_gti_05 karmann_ghia_type1_1500_68"
        " lupo_cup_00 lupo_gti_01 lupo_gti_cup_03 lupo_14_02 beetle_20_00 beetle_cup_00 beetle_rsi_00 polo_gti_5d_01 w12_tmv_"
        "01 " },
    { "Volvo", "volvo",
        "volv0002volv0001",
        "_240_glt_estate_88 s60_t5_sport_03 " },
};
