// The Championship Builder (docs/CHAMPIONSHIP-BUILDER.md): a GT Mode championship of the player's own making. Its page
// (src/hal/vspec_script.cpp, ChampMenu) asks the rounds (2 to 10 courses, by hand or from a theme), the entry rules (years,
// maker, country, most power, drivetrain, aspiration) and the laps, difficulty and start; Start picks the rivals once,
// for the whole season, and goes to the championship's page, where GT4's own championship runs it: rounds, points, the
// standings and changing cars between rounds.
//
// How: a championship of mod events' kind for each number of rounds (am_zzcb02x .. am_zzcb10x, ModEventsOwn), in no
// hall; each of its rows is filled in as the game copies it (ChampRow) and its rivals are the same few cars every round
// (ChampPool). GT4 checks its own rules on the player's car from the row (years, country, drivetrain, aspiration); the
// maker and the most power, which GT4's rows cannot ask, are checked here when the season starts.
//
// Rivals: GT4's stock opponents (vspec_synth_cars.h) of the player's kind of car (road or race) that keep the rules,
// those whose power to weight is nearest the player's car's times the level's factor, as the Event Synthesizer does. When
// too few keep them, the rest are the nearest by years and then by power to weight, and the page says so.
//
// The script asks through MUtility::GetFormatString("@synth", "cb:...") (gt4_vspec_synth passes those on):
//   "cb:car|<label>|<power>|<weight>", "cb:item|Row|i", "cb:index|Row", "cb:pick|Row|i", "cb:start" ("" or why not),
//   "cb:code" (the season's first code), "cb:note" (the page's line under the rows)
#include "hal/challenge.h"
#include "hal/game_abi.h"
#include "hal/low_memory.h"
#include <cctype>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <span>
#include <string>
#include <vector>

#include <windows.h>

#include "hal/car_facts.h"
#include "hal/cheats.h"
#include "hal/course_photos.h"
#include "hal/memory.h"
#include "hal/mod_events.h"
#include "hal/vspec.h"
#include "hal/vspec_features.h"
#include "hal/vspec_synth_cars.h"
#include "host/log.h"

extern "C" int GT4_GAME_ABI gt4_grid_cars(void);
extern "C" int GT4_GAME_ABI gt4_rygar_bonus(const char* race, int credits);

extern "C" const char* GT4_GAME_ABI gt4_vspec_label_name(const char* label); // src/game/runtime/vspec_car.c
extern "C" int GT4_GAME_ABI gt4_vspec_car_price(const char* label);
namespace
{
constexpr const char* kBase = "am_sunday_0001";
constexpr int kMostRounds = 10;
// The numbers of rounds a season may have: each has its rows in RACE, a championship's (one more than its rounds: its
// own row) and a series of single events' (RACE goes back packed: PackTable in vspec.cpp, so they cost little)
constexpr int kRoundCounts[] = { 2, 3, 4, 5, 6, 7, 8, 9, 10 };
constexpr int kSlots = 8; // saved seasons

std::mutex g_lock;
bool g_ready = false;

// ---- the cars: what the rules ask of each
using hal::CarFacts;
std::map<std::string, CarFacts> g_facts; // by GENERIC_CAR name

// what GT4's tables do not say about a car: its body, and whether it is a concept. Our own lists, by GENERIC_CAR name.
enum Body : unsigned
{
    kKei = 1, kHatch = 2, kSaloon = 4, kWagon = 8, kRoadster = 16, kMuscle = 32, kTruck = 64, kPickup = 128, kVan = 256, kConcept = 512, kRally = 1024,
    kAussie = 2048
};
unsigned BodyOf(const std::string& car)
{
    static const std::map<std::string, unsigned> bodies = [] {
        std::map<std::string, unsigned> m;
        const auto add = [&](unsigned b, std::initializer_list<const char*> cars) {
            for (const char* c : cars)
                m[c] |= b;
        };
        add(kKei, { "_360_58", "altoworks_rsz_97", "altoworks_sport_ltd_97", "az1_92", "beat_91", "beat_f_92", "beat_z_93", "cappuccino_91", "cappuccino_95",
                      "carol_360_deluxe_62", "copen_activetop_02", "copen_detachabletop_02", "kei_works_4wd_02", "lapin_turbo_4wd_02", "life_step_van_72", "minica_dungun_zz_89",
                      "mira_tr_xx_avar_97", "move_custom_rs_lim_4wd_02", "move_cx_2wd_95", "move_srxx_2wd_97", "move_srxx_4wd_97", "mr_wagon_sport_04", "n360_67", "today_g_85",
                      "wagon_r_rr_98" });
        add(kHatch, { "_106_rally_03", "_106_s16_03", "_120d_04", "_120i_04", "_147_20_twinspark_02", "_147_gta_02", "_205_t16_85", "_206_rc_03", "_206_s16_99", "_307_xsi_04",
                        "_5_turbo_80", "a112_abarth_79", "a160_98", "a2_14_02", "a3_32_quattro_03", "c3_16_02", "city_turbo2_83", "civic_1500_25i_3d_83", "civic_1500_cx_3d_79",
                        "civic_r_01", "civic_r_04", "civic_r_97", "civic_r_98", "civic_sir2_91", "civic_sir2_92", "civic_sir2_93", "civic_sir2_95", "clio_renaultsport_20_02",
                        "clio_sport_v6_00", "clio_sport_v6_2_03", "colt_15_sportx_02", "demio_glx_99", "demio_sport_03", "focus_rs_02", "focus_st170_jp_03", "fit_w_ff_01",
                        "golf_gti_01", "golf_gti_05", "golf_gti_76", "golf_r32_3d_03", "ibiza_cupra_r_04", "ka_01", "lupo_14_02", "lupo_gti_01", "march_g_2wd_3dr_99",
                        "micra_12c_5d_03", "mini_cooper_02", "mini_cooper_s_02", "mini_one_02", "mirage_1400glx_78", "mirage_cyborg_zr_97", "mazda_323f_r_93",
                        "opel_corsa_comf_14_3dr_01", "panda_super_ie_90", "polo_gti_5d_01", "punto_hgt_abarth_00", "starlet_granza_v_97", "vitz_euro_00", "vitz_f_99",
                        "vitz_rs15_00", "vitz_rs_turbo_02", "xsara_vtr_03", "delta_hf_integrale_evo_91", "megane_20_16v_02", "spoon_civic_00", "storia_cx_2wd_98",
                        "storia_cx_4wd_98", "storia_x4_98", "runx_z_aero_tourer_02", "prius_g_02", "insight_mt_99", "xa_15s_2wd_03", "be1_87", "pao_89", "march_g_2wd_3dr_99",
                        "pontiac_vibe_gt_03", "srt4_03" });
        add(kSaloon, { "_156_25v6_98", "_166_25v6_24v_s_98", "_190e_evo2_91", "_2002_turbo_73", "_300c_05", "_330i_05", "accord_euro_r_02", "accord_euror_00",
                         "bluebird_1600dx_67", "carina_ed_20x_4ws_89", "carlton_90", "e55_amg_02", "galant_vr4_89", "impreza_wrx_sti_00", "impreza_wrx_sti_02",
                         "impreza_wrx_sti_c_04", "impreza_wrx_sti1_94", "impreza_wrx_sti2_95", "impreza_wrx_sti3_96", "impreza_wrx_sti4_97", "impreza_wrx_sti5_98",
                         "impreza_wrx_sti6_99", "impreza_wrx_pro_01", "infiniti_g20_20te_90", "infiniti_g35_03", "lancer_1600gsr_73", "lancer_ex_1800gsr_ic_turbo_83",
                         "lancer_evo_gsr_92", "lancer_evo2_gsr_94", "lancer_evo3_gsr_95", "lancer_evo4_96", "lancer_evo5_gsr_98", "lancer_evo6_gsr_99", "lancer_evo6_rs_99",
                         "lancer_evo6_tommi_gsr_00", "lancer_evo6_tommi_rs_00", "lancer_evo7_gsr_01", "lancer_evo7_gta_02", "lancer_evo7_rs_01", "lancer_evo8_gsr_03",
                         "lancer_evo8_mr_gsr_04", "lancer_evo8_rs_03", "legacy_b4_20gt_03", "legacy_b4_30r_03", "legacy_b4_blitzen_00", "legacy_b4_rsk_98", "legacy_sdn_20gt_b_03",
                         "lexus_is200_rs200_98", "lexus_is300_sc_us_01", "lexus_is_us_98", "m5_05", "mazda6_sport_23z_03", "mazdaspeed_6_05", "opel_vectra_32v6_jp_03",
                         "primera_20v_us_01", "protege_sport20_02", "skyline_300gt_01", "skyline_1500dx_63", "skyline_2000gtb_67", "ss_commodore_04", "fpv_gt_04",
                         "fpv_f6_typhoon_04", "s4_98", "s4_03", "rs6_02", "s60_t5_sport_03", "s_type_r_02", "taurus_sho_98", "toms_chaser_00", "c5_v6_exclusive_03",
                         "bora_v6_4m_01", "xantia_30i_v6_exclusive_00", "srt4_03", "corolla_wrc_98" });
        add(kWagon, { "_240_glt_estate_88", "caldina_gt_four_02", "impreza_wg_sti_00", "impreza_wg_wrx_99", "legacy_gtb_96", "legacy_wgn_20gt_03", "legacy_wgn_20gt_b_03",
                        "legacy_wgn_30r_03", "legnum_vr4_v_98", "rs6_avant_02", "rs4_01", "stagea_25t_rs_fours_98", "stagea_260rs_autech_98", "prius_g_touring_03" });
        add(kRoadster, { "_206cc_20_01", "_350z_roadster_03", "alfa_spider_30v6_01", "barchetta_gd_00", "beat_91", "beat_f_92", "beat_z_93", "cappuccino_91", "cappuccino_95",
                           "copen_activetop_02", "copen_detachabletop_02", "corvette_convertible_54", "eclipse_spyder_gts_03", "elise2000_00", "elise_111r_04", "elise_111s_03",
                           "elise_190_98", "elise_type72_01", "motersport_elise_99", "elan_s1_62", "fairlady_2000_68", "ginetta_g4_64", "midget2_d_type_98", "mgf_vvc_97",
                           "miata_1600_nra_04", "miata_1800_rs_04", "miata_18rs_98", "miata_j_lim2_93", "miata_j_lim_91", "miata_rs_00", "miata_sr_lim_97", "miata_sspl1_95",
                           "miata_us_89", "miata_vr_lim_95", "miata_vspl2_93", "mr2_spyder_us_99", "mr2_spyder_v_us_02", "opel_speedster_00", "opel_speedster_turbo_00",
                           "s2000_a_99", "s2000_typev_03", "s2000_typev_us_00", "s2000_typev_us_01", "s2000_us_01", "s2000_us_04", "mugen_s2000_00", "spoon_s2000_00",
                           "amuse_s2000_circuit_04", "opera_s2000_04", "s500_63", "s600_64", "s800_66", "sl500_02", "sl500_98", "sl55_amg_02", "sl600_04", "sl600_98",
                           "sl65_amg_04", "slk230_komp_98", "spider_duetto_66", "spitfire_1500_74", "z4_30i_03", "cobra_67", "ac_427_sc_66", "sports_800_65", "prowler_02",
                           "lexus_sc430_us_01", "tamora_02", "series1_sc_03", "delsol_sir_92", "solstice_dmv_02", "zz2_00", "vanquish_04" });
        m["vanquish_04"] &= ~unsigned(kRoadster);
        add(kMuscle, { "camaro_irocz_88", "camaro_ss_00", "camaro_ss_69", "camaro_z28_302_69", "camaro_z28_coupe_97", "chevelle_ss_454_ls6_70", "charger_440_rt_70",
                         "charger_superbee_426_hemi_71", "cuda_440_6_71", "cougar_xr7_67", "mustang_gt_05", "mustang_svt_cobrar_00", "pontiac_gto_389_348_64",
                         "roadrunner_superbird_70", "buick_gnx_87", "gt350_r_65", "monaro_cv8_04", "corvette_l46_350_69", "ss_commodore_04", "fpv_gt_04" });
        add(kTruck, { "ram_1500_hemi_4cab_04", "silverado_sst_02", "svt_f150_lightning_03", "tacoma_x_runner_04", "ssr_03", "land_range_stormer_04", "infiniti_fx45_dmv_02",
                        "airtrek_turbo_02", "pajero_evo_sp_03", "voltz_s_2wd_02", "mazda_suv_concept_05" });
        add(kPickup, { "ram_1500_hemi_4cab_04", "silverado_sst_02", "svt_f150_lightning_03", "tacoma_x_runner_04", "ssr_03" });
        add(kVan, { "odyssey_l_4wd_03", "stream_z_04", "life_step_van_72", "element_03", "cube_ex_2wd_02", "cube_x_98", "xb_15z_x_2wd_03", "pt_cruiser_00", "move_custom_rs_lim_4wd_02",
                      "move_cx_2wd_95", "move_srxx_2wd_97", "move_srxx_4wd_97", "wagon_r_rr_98", "mr_wagon_sport_04", "be1_87", "pao_89" });
        add(kConcept, { "acura_dnx_02", "acura_hsc_04", "cien_dmv_02", "clix_concept_01", "concept_s2_03", "cz3_tar_tmv_01", "gsx_r_4_tmv_01", "hcd6_concept_01",
                          "hsr2_concept_89", "i_concept_03", "infiniti_fx45_dmv_02", "kusabi_concept_03", "mazda_suv_concept_05", "mazda6_tmv_01", "mtr_gmv_04", "nike_one_04",
                          "nuvolari_quattro_03", "pikespeak_quattro_03", "rsc_tmv_01", "rx8_concept_01", "rx8_tmv_01", "solstice_dmv_02", "w12_tmv_01", "zonda_c12s_gmv_02",
                          "land_range_stormer_04", "garaiya_02", "pontiac_gto_57_coupe_04" });
        add(kRally, { "_106_rally_03", "_205_t16_rally_85", "_206_wrc_exxon_99", "_240rs_gpb_rally_85", "accent_wrc_01", "celica_st185_wrc_95", "celica_wrc_95", "corolla_wrc_98",
                        "delta_hf_integrale_wrc_92", "delta_s4_wrc_85", "escort_wrc_98", "focus_wrc_99", "impreza_wrc_01", "impreza_wrc_99", "impreza_wrc_prot_01",
                        "lancer_evo4_wrc_97", "pajero_parisdakar_rally_85", "rs200_rally_85", "stratos_wrc_77", "xsara_wrc_99", "escudo_pikespeak_98", "pikespeak_quattro_03",
                        "cz3_tar_wrc_01" });
        add(kAussie, { "monaro_cv8_04", "ss_commodore_04", "fpv_gt_04", "fpv_f6_typhoon_04" });
        return m;
    }();
    const auto b = bodies.find(car);
    return b == bodies.end() ? 0 : b->second;
}
std::map<std::string, uint32_t> g_enemies, g_courses;
std::map<int, std::string> g_makerNames; // the program's maker (tuner) list: number to key ("nissan")

uint32_t Get32(const std::vector<uint8_t>& r, size_t at)
{
    uint32_t v = 0;
    if (r.size() >= at + 4)
        memcpy(&v, &r[at], 4);
    return v;
}

void ReadFacts()
{
    std::map<std::string, uint32_t> names;
    std::map<uint32_t, std::vector<uint8_t>> generic, parts, drive, engine;
    if (!hal::VspecNames("GENERIC_CAR", names) || !hal::VspecRows("GENERIC_CAR", generic) || !hal::VspecRows("DEFAULT_PARTS", parts) ||
        !hal::VspecRows("DRIVETRAIN", drive) || !hal::VspecRows("ENGINE", engine))
        return Log("vspec: championship builder: the car tables did not read");
    for (const auto& [name, key] : names)
    {
        const auto g = generic.find(key);
        if (g == generic.end() || g->second.size() < 0x14)
            continue;
        CarFacts f;
        const std::vector<uint8_t>& r = g->second;
        f.year = r[0xC] | r[0xD] << 8;
        f.country = r[0xE];
        f.maker = r[0x10];
        if (const auto p = parts.find(Get32(r, 0)); p != parts.end())
            for (size_t i = 0; i + 8 <= p->second.size(); i += 8)
            {
                const uint32_t row = Get32(p->second, i), table = Get32(p->second, i + 4);
                if (table == 10)
                    if (const auto d = drive.find(row); d != drive.end() && d->second.size() > 0x10)
                        f.drive = d->second[0x10]; // 0 FR, 1 FF, 2 4WD, 3 MR, 4 RR
                if (table == 12)
                    if (const auto e = engine.find(row); e != engine.end())
                    {
                        const uint32_t kind = Get32(e->second, 0xC);
                        f.asp = kind == 3 || kind == 8 ? 1 : kind == 52 ? 3 : 2;
                    }
            }
        g_facts[name] = f;
    }
    // the makers' keys, from the program's own list ({ number, name } pairs to an empty name; src/hal/mod_cars.cpp)
    struct Entry
    {
        uint32_t number, name;
    };
    const Entry* e = reinterpret_cast<const Entry*>(hal::Ptr(0x006A7658));
    for (int i = 0; i < 0x100 && e[i].number < 0x100 && e[i].name >= 0x00100000 && e[i].name < 0x02000000 && *hal::Ptr(e[i].name); i++)
        g_makerNames.emplace(int(e[i].number), reinterpret_cast<const char*>(hal::Ptr(e[i].name)));
}

// ---- the courses: GT4's tarmac circuits for six cars
std::vector<const char*> Courses()
{
    std::vector<const char*> list;
    for (const SynthCourse& c : kSynthCourses)
        if (c.grid >= 6 && c.tire == 0 && strcmp(c.course, "testcourse") && g_courses.count(c.course))
            list.push_back(c.course);
    return list;
}
struct Theme
{
    const char* name;
    std::vector<const char*> courses; // none: all of them
};
const std::vector<Theme>& Themes()
{
    static const std::vector<Theme> t = {
        { "Your own picks", {} },
        { "Random courses", {} },
        { "Real circuits", { "fisco", "new_fisco", "new_fisco_gt", "motegi", "motegi_east", "motegi_west", "suzuka", "suzuka_east", "tsukuba", "nurburgring", "sarthe", "sarthe_old",
                               "laguna", "infineon", "infineon_nascar" } },
        { "Japanese circuits", { "fisco", "fisco_old", "new_fisco", "new_fisco_gt", "motegi", "motegi_east", "motegi_west", "suzuka", "suzuka_east", "tsukuba", "oval" } },
        { "European circuits", { "nurburgring", "sarthe", "sarthe_old", "paris_tarmac", "montecarlo", "r_paris_tarmac" } },
        { "American circuits", { "laguna", "infineon", "infineon_nascar", "newyork", "seattle", "r_newyork", "r_seattle" } },
        { "City courses", { "akasaka", "r_akasaka", "hongkong", "r_hongkong", "newyork", "r_newyork", "seattle", "r_seattle", "seoul", "r_seoul", "paris_tarmac", "r_paris_tarmac",
                              "montecarlo", "route5", "r_route5", "route5_club", "r_route5_club" } },
        { "Original circuits", { "apricot", "r_apricot", "autumn", "r_autumn", "deepforest", "r_deepforest", "grandvalley", "r_grandvalley", "grandvalley_east", "r_grandvalley_east",
                                   "highspeedring", "r_highspeedring", "midfield", "r_midfield", "trialmt", "r_trialmt", "mini", "r_mini", "kashiwa", "r_kashiwa", "20r60r",
                                   "yosemite", "r_yosemite" } },
    };
    return t;
}

// ---- the event types: a class each, on top of the rows' rules
struct EventType
{
    const char* name;
    int maxPs = 0, minPs = 0, maxKg = 0, minKg = 0, from = 0, to = 0;
    int drive = -1;       // CarFacts' (0 FR 1 FF 2 4WD 3 MR 4 RR)
    int asp = 0;          // 1 NA, 2 turbo, 3 supercharged
    int country = 0;      // GENERIC_CAR's (2 Japan 3 USA 4 UK 5 Germany 6 France 7 Italy 8 Australia 9 Korea); 99: Europe
    unsigned body = 0;    // any of these
    unsigned notBody = 0; // none of these
    int race = 0;         // 1 road cars, 2 race cars
    bool lemons = false;  // the player's car: high mileage and a tired engine (the rivals: road cars, picked a little slower)
    int cat = 0;          // its category (kCategories)
};
// a class's picture, GT4's own flyer for its nearest event
const char* Flyer(const std::string& name)
{
    static const std::pair<const char*, const char*> kFlyers[] = { { "Any car", "pr_gtworld" }, { "Under 100", "am_sunday" }, { "Under 150", "pr_clubman" },
        { "Under 200", "s_jprjp_compact" }, { "Under 250", "pr_compact" }, { "Under 300", "ex_roadgoing" }, { "Under 400", "ex_gtallstar" }, { "Supercars", "pr_supercar" },
        { "Lightweights", "s_eurbritish_light" }, { "Heavyweights", "ex_premium" }, { "FF", "am_ff" }, { "FR", "am_fr" }, { "MR", "am_mr" }, { "RR", "pr_boxer" },
        { "4WD", "am_4wd" }, { "Turbo", "pr_turbo" }, { "Natural", "pr_na" }, { "Supercharged", "pr_tuning" }, { "Japanese 90s", "s_jp_nissan_gtr" },
        { "Japanese", "s_jprjapan" }, { "American", "s_usrusa" }, { "British", "s_eurbritish_gt" }, { "German", "s_eurdeu_touring" }, { "French", "s_eurfrench" },
        { "Italian", "s_euritaly" }, { "European", "s_eureurope" }, { "Australian", "s_usrmuscle" }, { "Classics", "pr_classic" }, { "1970s", "s_jprjp_70" },
        { "1980s", "s_jprjp_80" }, { "1990s", "s_jprjp_90" }, { "2000s", "ex_dream" }, { "Kei", "am_kcar" }, { "Hot Hatches", "s_eureuro_hatch" },
        { "Saloons", "s_eurschvartz_a" }, { "Wagons", "ex_wind" }, { "Open-Top", "am_spider" }, { "Muscle", "s_usrmuscle_old" }, { "Trucks", "am_pickup" },
        { "Pickup", "am_pickup" }, { "Vans", "s_jp_suzuki_k" }, { "Concept", "s_jp_suzuki_concept" }, { "Rally", "rh_yosemite_e" }, { "Road Cars", "ex_roadgoing" },
        { "Race Cars", "ex_formula" }, { "Lemons", "s_eureuro_classic" } };
    for (const auto& [start, flyer] : kFlyers)
        if (!name.compare(0, strlen(start), start))
            return flyer;
    return "pr_gtworld";
}
const char* const kCategories[] = { "Open", "Power", "Weight", "Drivetrain", "Engine", "Country", "Era", "Body Style", "Special" };
const std::vector<EventType>& Types()
{
    static const std::vector<EventType> t = [] {
        std::vector<EventType> v;
        int cat = 0;
        const auto add = [&](EventType e) { e.cat = cat, v.push_back(e); };
        EventType e{ "Any car" };
        add(e);
        cat = 1;
        for (const int ps : { 100, 150, 200, 250, 300, 400 })
        {
            static std::string names[6];
            static int k = 0;
            names[k] = "Under " + std::to_string(ps) + " PS";
            EventType p{ names[k++].c_str() };
            p.maxPs = ps;
            add(p);
        }
        e = { "Supercars: 450 PS and up" }, e.minPs = 450, e.race = 1, add(e);
        cat = 2;
        e = { "Lightweights: under 1000 kg" }, e.maxKg = 999, add(e);
        e = { "Heavyweights: 1500 kg and up" }, e.minKg = 1500, e.race = 1, add(e);
        cat = 3;
        e = { "FF Challenge" }, e.drive = 1, add(e);
        e = { "FR Challenge" }, e.drive = 0, add(e);
        e = { "MR Challenge" }, e.drive = 3, add(e);
        e = { "RR Challenge" }, e.drive = 4, add(e);
        e = { "4WD Challenge" }, e.drive = 2, add(e);
        cat = 4;
        e = { "Turbo Cup" }, e.asp = 2, add(e);
        e = { "Natural Breath: no turbos" }, e.asp = 1, add(e);
        e = { "Supercharged Cup" }, e.asp = 3, add(e);
        cat = 5;
        e = { "Japanese Cars" }, e.country = 2, add(e);
        e = { "American Cars" }, e.country = 3, add(e);
        e = { "British Cars" }, e.country = 4, add(e);
        e = { "German Cars" }, e.country = 5, add(e);
        e = { "French Cars" }, e.country = 6, add(e);
        e = { "Italian Cars" }, e.country = 7, add(e);
        e = { "European Cars" }, e.country = 99, add(e);
        e = { "Australian Muscle" }, e.body = kAussie, add(e);
        cat = 6;
        e = { "Classics: before 1970" }, e.from = 1900, e.to = 1969, add(e);
        e = { "1970s Cars" }, e.from = 1970, e.to = 1979, add(e);
        e = { "1980s Cars" }, e.from = 1980, e.to = 1989, add(e);
        e = { "1990s Cars" }, e.from = 1990, e.to = 1999, add(e);
        e = { "2000s Cars" }, e.from = 2000, e.to = 2010, add(e);
        e = { "Japanese 90s Heroes" }, e.country = 2, e.from = 1989, e.to = 2002, e.minPs = 200, e.race = 1, add(e);
        cat = 7;
        e = { "Kei Cars" }, e.body = kKei, add(e);
        e = { "Hot Hatches" }, e.body = kHatch, e.notBody = kRally, e.race = 1, add(e);
        e = { "Saloons" }, e.body = kSaloon, e.notBody = kRally, e.race = 1, add(e);
        e = { "Wagons" }, e.body = kWagon, add(e);
        e = { "Open-Top Cars" }, e.body = kRoadster, add(e);
        e = { "Muscle Cars" }, e.body = kMuscle, add(e);
        e = { "Trucks and SUVs" }, e.body = kTruck, add(e);
        e = { "Pickup Trucks" }, e.body = kPickup, add(e);
        e = { "Vans and Boxy Cars" }, e.body = kVan, add(e);
        e = { "Concept Cars" }, e.body = kConcept, add(e);
        cat = 8;
        e = { "Rally Cars" }, e.body = kRally, add(e);
        e = { "Road Cars Only" }, e.race = 1, add(e);
        e = { "Race Cars Only" }, e.race = 2, add(e);
        e = { "Lemons: high mileage" }, e.lemons = true, e.race = 1, add(e);
        return v;
    }();
    return t;
}
constexpr double kLemonKm = 50000; // the least mileage of a lemon
constexpr double kLemonOil = 0.8;  // and its oil no fresher than this (GT4 takes power off as the oil ages)

// ---- the choices (kept per saved season in champ/seasonN.ini beside the cards, written at each Start)
struct Era
{
    const char* name;
    int from, to;
};
constexpr Era kEras[] = { { "Any", 0, 0 }, { "Before 1970", 1900, 1969 }, { "1970s", 1970, 1979 }, { "1980s", 1980, 1989 }, { "1990s", 1990, 1999 }, { "2000s", 2000, 2010 },
    { "1990 on", 1990, 2010 }, { "Before 1990", 1900, 1989 } };
const char* const kCountries[] = { "Any", "Japan", "USA", "UK", "Italy", "France", "Germany", "Europe" }; // (the race row's numbers, 0x96)
constexpr int kPowers[] = { 0, 100, 150, 200, 250, 300, 350, 400, 450, 500, 600, 700, 800 };
const char* const kDrives[] = { "Any", "FR", "FF", "4WD", "MR", "RR" };      // (the race row's, 0x46)
const char* const kAsps[] = { "Any", "NA", "Turbo" };                        // (the race row's, 0x48)
constexpr int kLapChoices[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 15, 20, 25, 30 };

int g_theme = 1, g_rounds = 5;
int g_round[kMostRounds] = {}; // 0: drawn at the start, else 1 + the course's place in Courses()
int g_era = 0, g_maker = -1, g_country = 0, g_power = 0, g_drive = 0, g_asp = 0, g_laps = 3, g_level = 5, g_grid = 0;
std::string g_mapUp; // the Custom Events page: the map it shows
int g_photoSide = 0; // the Custom Events page: which of its two pictures has the photo up
int g_type = 0, g_format = 0, g_slot = 0; // g_format: 0 a championship, 1 a series of single events
std::string g_car;
int g_carPower = 0, g_carWeight = 0;
double g_carKm = 0, g_carOil = 1;
std::string g_note;

std::string g_editRound; // the round GT4's course screen was opened for
// the map's groups of courses, as its places open GT4's course screen (EventData's <name>List)
struct CourseGroup { const char* name; const char* codes[40]; const char* title = ""; };
constexpr CourseGroup kCourseGroups[] = {
    { "RealCircuit", { "tsukuba", "fisco", "fisco_old", "infineon", "infineon_nascar", "laguna", "motegi", "motegi_east", "motegi_west", "oval", "suzuka", "suzuka_east",
                         "suzuka_west", "new_fisco", "new_fisco_gt", "tsukuba_wet", "nurburgring", "sarthe", "sarthe_old" }, "World Circuits" },
    { "RoadTrack", { "highspeedring", "r_highspeedring", "midfield", "r_midfield", "grandvalley_east", "r_grandvalley_east", "grandvalley", "r_grandvalley", "deepforest",
                       "r_deepforest", "trialmt", "r_trialmt", "yosemite", "r_yosemite", "mini", "r_mini", "autumn", "r_autumn", "apricot", "r_apricot" }, "Original Circuits" },
    { "CityCourse", { "seoul", "r_seoul", "akasaka", "r_akasaka", "hongkong", "r_hongkong", "route5_club", "r_route5_club", "route5", "r_route5", "newyork", "r_newyork",
                        "seattle", "r_seattle", "montecarlo", "paris_tarmac", "r_paris_tarmac", "paris_rally", "r_paris_rally", "assisi", "r_assisi", "capri", "r_capri" }, "City Courses" },
    { "DirtAndSnow", { "smtsouth", "r_smtsouth", "yosemite_dirt_short", "r_yosemite_dirt_short", "yosemite_dirt", "r_yosemite_dirt", "tahiti_maze", "r_tahiti_maze",
                         "grandcanyon", "r_grandcanyon", "icerace", "r_icerace", "nursnow", "r_nursnow" }, "Dirt & Snow" },
    { "PowerAndSpeed", { "lasvegas" }, "Power & Speed" },
};
constexpr const char* kPrefix = "am_zzcb"; // all the builder's codes
std::string SeriesName(int rounds, bool events = false)
{
    char b[16];
    snprintf(b, sizeof b, events ? "am_zzcbe%02dx" : "am_zzcb%02dx", rounds);
    return b;
}
std::string Code(int rounds, int race, bool events = false) // a championship's rows are _RRNN (00 its own), single events' _00NN
{
    char b[8];
    snprintf(b, sizeof b, "_%02d%02d", events ? 0 : rounds, race);
    return SeriesName(rounds, events) + b;
}

std::vector<int> MakerList() // the makers of cars that have a stock opponent, by key
{
    std::set<std::string> keys;
    std::vector<int> out;
    for (const SynthCar& c : kSynthCars)
        if (const auto f = g_facts.find(c.car); f != g_facts.end() && *c.tarmac)
            if (const auto m = g_makerNames.find(f->second.maker); m != g_makerNames.end() && keys.insert(m->second).second)
                out.push_back(m->first);
    std::sort(out.begin(), out.end(), [](int a, int b) { return g_makerNames[a] < g_makerNames[b]; });
    return out;
}

bool InCountry(int rule, int country) // rule: the race row's number; country: GENERIC_CAR's (2 Japan 3 USA 4 UK 5 Germany 6 France 7 Italy ...)
{
    switch (rule)
    {
    case 0: return true;
    case 1: return country == 2;
    case 2: return country == 3;
    case 3: return country == 4;
    case 4: return country == 7;
    case 5: return country == 6;
    case 6: return country == 5;
    case 7: return country >= 4 && country != 8 && country != 9;
    }
    return false;
}
// whether a car keeps the rules, those GT4's row asks and ours
bool KeepsType(const EventType& t, const std::string& car, const CarFacts& f, int ps, int kg, bool race)
{
    const unsigned body = BodyOf(car);
    return (!t.maxPs || ps <= t.maxPs) && (!t.minPs || ps >= t.minPs) && (!t.maxKg || (kg && kg <= t.maxKg)) && (!t.minKg || kg >= t.minKg) &&
        (!t.from || (f.year >= t.from && f.year <= t.to)) && (t.drive < 0 || f.drive == t.drive) && (!t.asp || f.asp == t.asp) &&
        (!t.country || (t.country == 99 ? f.country >= 4 && f.country != 8 && f.country != 9 : f.country == t.country)) && (!t.body || (body & t.body)) &&
        !(body & t.notBody) && (!t.race || (t.race == 2) == race);
}
// how badly a car breaks the rules, for rivals from outside them: the maker and the class count most, then the country, then the rest
int Misses(const std::string& car, const CarFacts& f, int ps, int kg, bool race)
{
    const Era& e = kEras[g_era];
    return (g_maker >= 0 && f.maker != g_maker ? 8 : 0) + (!KeepsType(Types()[g_type], car, f, ps, kg, race) ? 6 : 0) + (!InCountry(g_country, f.country) ? 3 : 0) +
        (e.from && (f.year < e.from || f.year > e.to) ? 2 : 0) + (g_drive && f.drive != g_drive - 1 ? 1 : 0) + (g_asp && (g_asp == 1 ? f.asp != 1 : f.asp < 2) ? 1 : 0);
}
bool Keeps(const std::string& car, const CarFacts& f, int ps, int kg, bool race)
{
    const Era& e = kEras[g_era];
    return (!e.from || (f.year >= e.from && f.year <= e.to)) && (g_maker < 0 || f.maker == g_maker) && InCountry(g_country, f.country) &&
        (!g_drive || f.drive == g_drive - 1) && (!g_asp || (g_asp == 1 ? f.asp == 1 : f.asp >= 2)) && (!kPowers[g_power] || ps <= kPowers[g_power]) &&
        KeepsType(Types()[g_type], car, f, ps, kg, race);
}

void Fill(int theme) // the rounds from a theme
{
    const std::vector<const char*> all = Courses();
    std::vector<int> pool;
    if (theme <= 1 || Themes()[theme].courses.empty())
        for (int i = 0; i < int(all.size()); i++)
            pool.push_back(i);
    else
        for (const char* c : Themes()[theme].courses)
            for (int i = 0; i < int(all.size()); i++)
                if (!strcmp(all[i], c))
                    pool.push_back(i);
    if (pool.empty())
        return;
    std::mt19937 random{ std::random_device{}() };
    std::shuffle(pool.begin(), pool.end(), random);
    for (int r = 0; r < kMostRounds; r++)
        g_round[r] = theme == 1 ? 0 : 1 + pool[r % pool.size()];
}

std::string SlotName(int slot);
void UseSlot(int slot);
// ---- the season as started
struct Season
{
    int rounds = 0, format = 0, type = 0;
    std::vector<int> courses; // places in Courses()
    int laps = 3, level = 5, grid = 0, era = 0, country = 0, drive = 0, asp = 0, maker = -1, power = 0;
    std::vector<uint32_t> rivals;
    std::vector<std::string> prizes; // the cars the season can give (one, or a choice of two or three by driver level)
    int prize = 0;                   // the one picked
    bool taken = false;              // given already
    int rate = 0;                    // the credits a kilometre it pays, by the car it was begun with (PayRate); 0: begun before 0.9.11
};
Season g_season;
std::set<int> g_given; // slots whose prize is in the garage but not in a save yet: a game closed unsaved gives it again
std::vector<std::string> Items(const std::string& row)
{
    std::vector<std::string> list;
    if (row == "Theme")
        for (const Theme& t : Themes())
            list.push_back(t.name);
    else if (row == "Cat")
        list.assign(std::begin(kCategories), std::end(kCategories));
    else if (row == "Type")
    {
        for (const EventType& t : Types())
            if (t.cat == Types()[g_type].cat)
                list.push_back(t.name);
    }
    else if (row == "Format")
        list = { "Championship", "Single events" };
    else if (row == "Slot")
        for (int i = 0; i < kSlots; i++)
            list.push_back(SlotName(i));
    else if (row == "Rounds")
        for (const int n : kRoundCounts)
            list.push_back(std::to_string(n));
    else if (row.size() > 5 && !row.compare(0, 5, "Round"))
    {
        const int r = atoi(row.c_str() + 5) - 1;
        if (r >= g_rounds)
            list.push_back("-");
        else
        {
            list.push_back("random");
            for (const char* c : Courses())
                list.push_back(c);
        }
    }
    else if (row == "Era")
        for (const Era& e : kEras)
            list.push_back(e.name);
    else if (row == "Maker")
    {
        list.push_back("any");
        for (const int m : MakerList())
            list.push_back(g_makerNames[m]);
    }
    else if (row == "Country")
        list.assign(std::begin(kCountries), std::end(kCountries));
    else if (row == "Power")
        for (const int p : kPowers)
            list.push_back(p ? std::to_string(p) + " PS or less" : "Any");
    else if (row == "Drive")
        list.assign(std::begin(kDrives), std::end(kDrives));
    else if (row == "Asp")
        list.assign(std::begin(kAsps), std::end(kAsps));
    else if (row == "Laps")
        for (const int n : kLapChoices)
            list.push_back(std::to_string(n));
    else if (row == "Level")
        for (int i = 1; i <= 10; i++)
            list.push_back(std::to_string(i) + " / 10");
    else if (row == "Grid")
        list = { "As in Options", "Rolling", "Standing" };
    else if (row == "Prize")
    {
        for (const std::string& car : g_season.prizes)
            list.push_back(gt4_vspec_label_name(hal::GameString(car.c_str())));
        if (list.empty())
            list.push_back("Drawn at New Season");
    }
    return list;
}
int Index(const std::string& row)
{
    if (row == "Theme")
        return g_theme;
    if (row == "Cat")
        return Types()[g_type].cat;
    if (row == "Type")
    {
        int n = 0;
        for (int i = 0; i < g_type; i++)
            n += Types()[i].cat == Types()[g_type].cat;
        return n;
    }
    if (row == "Format")
        return g_format;
    if (row == "Slot")
        return g_slot;
    if (row == "Rounds")
        for (int i = 0; i < int(std::size(kRoundCounts)); i++)
            if (kRoundCounts[i] == g_rounds)
                return i;
    if (row.size() > 5 && !row.compare(0, 5, "Round"))
    {
        const int r = atoi(row.c_str() + 5) - 1;
        return r >= 0 && r < g_rounds ? g_round[r] : 0;
    }
    if (row == "Era")
        return g_era;
    if (row == "Maker")
    {
        const std::vector<int> m = MakerList();
        for (int i = 0; i < int(m.size()); i++)
            if (m[i] == g_maker)
                return i + 1;
        return 0;
    }
    if (row == "Country")
        return g_country;
    if (row == "Power")
        return g_power;
    if (row == "Drive")
        return g_drive;
    if (row == "Asp")
        return g_asp;
    if (row == "Laps")
    {
        int at = 0;
        for (int i = 0; i < int(std::size(kLapChoices)); i++)
            if (std::abs(kLapChoices[i] - g_laps) < std::abs(kLapChoices[at] - g_laps))
                at = i;
        return at;
    }
    if (row == "Level")
        return g_level - 1;
    if (row == "Grid")
        return g_grid;
    if (row == "Prize")
        return g_season.prizes.empty() ? 0 : std::clamp(g_season.prize, 0, int(g_season.prizes.size()) - 1);
    return 0;
}
void Pick(const std::string& row, int i)
{
    if (i < 0 || i >= int(Items(row).size()))
        return;
    if (row == "Theme")
    {
        g_theme = i;
        if (i)
            Fill(i);
    }
    else if (row == "Cat")
    {
        for (int t = 0; t < int(Types().size()); t++)
            if (Types()[t].cat == i)
            {
                g_type = t; // (the category's first)
                break;
            }
    }
    else if (row == "Type")
    {
        const int cat = Types()[g_type].cat;
        for (int t = 0, n = 0; t < int(Types().size()); t++)
            if (Types()[t].cat == cat && n++ == i)
            {
                g_type = t;
                break;
            }
    }
    else if (row == "Format")
        g_format = i;
    else if (row == "Slot")
        UseSlot(i);
    else if (row == "Rounds")
        g_rounds = kRoundCounts[i];
    else if (row.size() > 5 && !row.compare(0, 5, "Round"))
    {
        const int r = atoi(row.c_str() + 5) - 1;
        if (r >= 0 && r < g_rounds)
            g_round[r] = i, g_theme = 0;
    }
    else if (row == "Era")
        g_era = i;
    else if (row == "Maker")
        g_maker = i ? MakerList()[i - 1] : -1;
    else if (row == "Country")
        g_country = i;
    else if (row == "Power")
        g_power = i;
    else if (row == "Drive")
        g_drive = i;
    else if (row == "Asp")
        g_asp = i;
    else if (row == "Laps")
        g_laps = kLapChoices[i];
    else if (row == "Level")
        g_level = i + 1;
    else if (row == "Grid")
        g_grid = i;
    else if (row == "Prize" && !g_season.taken && i >= 0 && i < int(g_season.prizes.size()))
        g_season.prize = i;
}

struct Key
{
    int rounds, race; // race 0: the championship's own row
    bool events;
};
std::map<uint32_t, Key> g_keys;
std::atomic<bool> g_live{ false };

// ---- saved seasons: champ/seasonN.ini beside the cards (the choices, the season begun, its results); champ.ini says which
std::filesystem::path Dir() { return hal::CardRoot() / "champ"; }
std::filesystem::path SlotFile(int slot) { return Dir() / ("season" + std::to_string(slot + 1) + ".ini"); }
std::string ReadAll(const std::filesystem::path& path)
{
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return {};
    std::string text;
    char b[4096];
    DWORD got = 0;
    while (ReadFile(f, b, sizeof b, &got, nullptr) && got)
        text.append(b, got);
    CloseHandle(f);
    return text;
}
void WriteAll(const std::filesystem::path& path, const std::string& text)
{
    CreateDirectoryW(path.parent_path().c_str(), nullptr);
    const HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE)
        return Log("vspec: championship builder: %ls was not written (error %lu)", path.c_str(), GetLastError());
    DWORD done = 0;
    WriteFile(f, text.data(), DWORD(text.size()), &done, nullptr);
    CloseHandle(f);
}
std::map<std::string, std::string> Keys(const std::string& text) // key=value lines
{
    std::map<std::string, std::string> keys;
    for (size_t at = 0; at < text.size();)
    {
        const size_t end = std::min(text.find_first_of("\r\n", at), text.size());
        const std::string l = text.substr(at, end - at);
        if (const size_t eq = l.find('='); eq != std::string::npos && l[0] != ';')
            keys[l.substr(0, eq)] = l.substr(eq + 1);
        at = text.find_first_not_of("\r\n", end);
        if (at == std::string::npos)
            break;
    }
    return keys;
}
// The best place in a race's record word, from 0 (15: not raced). GT4 writes it at bit 8; a single race's then moves on to bit 12
// (gt4_modevent_record, mod_events.cpp), a championship's round stays
int PlaceOf(uint32_t word) { return int(std::min(word >> 8 & 15, word >> 12 & 15)); }
// (GT4_CB_WIN_PLACE=3 has the first three count as winners, for tests: the driver of GT4_AUTODRIVE wins nothing)
bool IsWin(uint32_t word)
{
    char e[8];
    const int places = GetEnvironmentVariableA("GT4_CB_WIN_PLACE", e, sizeof e) ? atoi(e) : 1;
    return PlaceOf(word) < places;
}
// a saved season's races: how many are raced, and whether it is won (single events: every one of them; a championship: the title)
struct Results
{
    int raced = 0;
    bool won = false;
};
Results ResultsOf(const std::map<std::string, uint32_t>& words, int rounds, bool events)
{
    Results out;
    int first = 0;
    for (int race = 1; race <= rounds; race++)
        if (const auto w = words.find(Code(rounds, race, events)); w != words.end())
            out.raced += PlaceOf(w->second) != 15, first += IsWin(w->second);
    const auto title = words.find(Code(rounds, 0));
    out.won = rounds && (events ? first == rounds : title != words.end() && IsWin(title->second));
    return out;
}
Results ResultsOf(const std::map<std::string, std::string>& saved, int rounds, bool events)
{
    std::map<std::string, uint32_t> words;
    for (const auto& [key, value] : saved)
        if (!key.compare(0, strlen(kPrefix), kPrefix))
            words[key] = uint32_t(strtoul(value.c_str(), nullptr, 16));
    return ResultsOf(words, rounds, events);
}
std::string FormatName(int format) { return format ? "Events" : "Championship"; }
std::string SlotName(int slot) // the Season row's line for a saved season
{
    const std::map<std::string, std::string> k = Keys(ReadAll(SlotFile(slot)));
    const auto get = [&](const char* key) { const auto at = k.find(key); return at == k.end() ? std::string() : at->second; };
    const int type = atoi(get("type").c_str()), rounds = atoi(get("season_rounds").c_str());
    std::string name = std::to_string(slot + 1) + ": ";
    if (!rounds)
        return name + (k.empty() ? "Empty" : "Not started");
    name += (type >= 0 && type < int(Types().size()) ? Types()[type].name : "Open") + std::string(", ") + std::to_string(rounds) + " " + (atoi(get("format").c_str()) ? "events" : "rounds");
    const Results done = ResultsOf(k, rounds, atoi(get("season_format").c_str()) != 0);
    return done.won ? name + ", won" : done.raced ? name + ", " + std::to_string(done.raced) + " raced" : name;
}

// a line of a saved season's card on the Seasons page: title, detail, status or flyer ("" for an empty slot's flyer)
std::string SlotCard(int slot, const std::string& field)
{
    const std::map<std::string, std::string> k = Keys(ReadAll(SlotFile(slot)));
    const auto get = [&](const char* key) { const auto at = k.find(key); return at == k.end() ? std::string() : at->second; };
    const int season = atoi(get("season_rounds").c_str());
    int type = atoi(get(season ? "season_type" : "type").c_str());
    if (type < 0 || type >= int(Types().size()))
        type = 0;
    const bool events = atoi(get(season ? "season_format" : "format").c_str()) != 0;
    const int rounds = season ? season : atoi(get("rounds").c_str()), laps = atoi(get(season ? "season_laps" : "laps").c_str()),
              level = atoi(get(season ? "season_level" : "level").c_str());
    if (k.empty())
        return field == "title" ? "Empty" : field == "detail" ? "New season" : "";
    if (field == "title")
        return Types()[type].name;
    if (field == "detail")
        return std::string(events ? "Single events" : "Championship") + "  -  " + std::to_string(rounds) + (events ? " races" : " rounds");
    if (field == "detail2")
        return std::to_string(laps) + (laps == 1 ? " lap" : " laps") + "  -  Difficulty " + std::to_string(level);
    if (field == "flyer")
        return Flyer(Types()[type].name);
    if (!field.compare(0, 5, "track")) // a round's course; "random" while it is not drawn, "" past the last
    {
        const int r = atoi(field.c_str() + 5);
        if (r < 1 || r > rounds)
            return "";
        if (!season)
            return get(("round" + std::to_string(r)).c_str());
        std::string all = get("season_courses") + ",";
        for (int i = 1; i < r && !all.empty(); i++)
            all.erase(0, all.find(',') + 1);
        return all.substr(0, all.find(','));
    }
    if (field == "prize") // the car it gives (the one picked, of those to choose from)
    {
        std::string all = get("season_prizes") + ",";
        for (int i = atoi(get("season_prize").c_str()); i > 0 && std::count(all.begin(), all.end(), ',') > 1; i--)
            all.erase(0, all.find(',') + 1);
        all.erase(all.find(','));
        return !season ? "Drawn when the season starts" : all.empty() ? "Drawn when you win" : gt4_vspec_label_name(hal::GameString(all.c_str()));
    }
    if (field != "status" && field != "prog")
        return "";
    const Results done = ResultsOf(k, season, events);
    const int raced = done.raced;
    if (field == "prog") // rounds raced, in thousandths, for the card's bar
        return std::to_string(season ? std::min(raced, season) * 1000 / season : 0);
    if (!season)
        return "Not started";
    if (done.won)
        return "Won";
    if (raced >= season)
        return "Finished";
    return events ? std::to_string(raced) + " / " + std::to_string(season) + " raced" : "Round " + std::to_string(raced + 1) + " / " + std::to_string(season);
}

void Apply(const std::map<std::string, std::string>& k) // a saved season's choices and season into the live ones
{
    const std::vector<const char*> all = Courses();
    const auto num = [&](const char* key, int& to, int lo, int hi) {
        if (const auto at = k.find(key); at != k.end() && atoi(at->second.c_str()) >= lo && atoi(at->second.c_str()) <= hi)
            to = atoi(at->second.c_str());
    };
    num("theme", g_theme, 0, int(Themes().size()) - 1);
    if (const auto at = k.find("rounds"); at != k.end() && std::count(std::begin(kRoundCounts), std::end(kRoundCounts), atoi(at->second.c_str())))
        g_rounds = atoi(at->second.c_str());
    for (int r = 0; r < kMostRounds; r++)
        if (const auto at = k.find("round" + std::to_string(r + 1)); at != k.end())
        {
            g_round[r] = 0;
            for (int i = 0; i < int(all.size()); i++)
                if (at->second == all[i])
                    g_round[r] = i + 1;
        }
    num("era", g_era, 0, int(std::size(kEras)) - 1);
    g_maker = -1;
    if (const auto at = k.find("maker"); at != k.end())
        for (const auto& [number, name] : g_makerNames)
            if (name == at->second)
                g_maker = number;
    num("country", g_country, 0, int(std::size(kCountries)) - 1);
    num("power", g_power, 0, int(std::size(kPowers)) - 1);
    num("drive", g_drive, 0, int(std::size(kDrives)) - 1);
    num("aspiration", g_asp, 0, int(std::size(kAsps)) - 1);
    num("laps", g_laps, 1, 99);
    num("level", g_level, 1, 10);
    num("start", g_grid, 0, 2);
    num("type", g_type, 0, int(Types().size()) - 1);
    num("format", g_format, 0, 1);
    // the season begun, so it goes on after the game is closed
    g_season = Season{};
    num("season_rounds", g_season.rounds, 2, kMostRounds);
    num("season_format", g_season.format, 0, 1);
    num("season_type", g_season.type, 0, int(Types().size()) - 1);
    const auto list = [&](const char* key, auto each) {
        if (const auto at = k.find(key); at != k.end())
            for (size_t i = 0; i < at->second.size();)
            {
                const size_t comma = std::min(at->second.find(',', i), at->second.size());
                each(at->second.substr(i, comma - i));
                i = comma + 1;
            }
    };
    list("season_courses", [&](const std::string& c) {
        for (int i = 0; i < int(all.size()); i++)
            if (c == all[i])
                g_season.courses.push_back(i);
    });
    list("season_rivals", [&](const std::string& c) {
        if (const auto e = g_enemies.find(c); e != g_enemies.end())
            g_season.rivals.push_back(e->second);
    });
    num("season_laps", g_season.laps, 1, 99);
    num("season_level", g_season.level, 1, 10);
    num("season_start", g_season.grid, 0, 2);
    num("season_era", g_season.era, 0, int(std::size(kEras)) - 1);
    num("season_country", g_season.country, 0, int(std::size(kCountries)) - 1);
    num("season_drive", g_season.drive, 0, int(std::size(kDrives)) - 1);
    num("season_aspiration", g_season.asp, 0, int(std::size(kAsps)) - 1);
    // (a season begun before these were kept: as the choices are)
    g_season.maker = g_maker, g_season.power = g_power;
    num("season_power", g_season.power, 0, int(std::size(kPowers)) - 1);
    if (const auto at = k.find("season_maker"); at != k.end())
    {
        g_season.maker = -1;
        for (const auto& [number, name] : g_makerNames)
            if (name == at->second)
                g_season.maker = number;
    }
    list("season_prizes", [&](const std::string& c) {
        if (!c.empty())
            g_season.prizes.push_back(c);
    });
    num("season_prize", g_season.prize, 0, 2);
    num("season_rate", g_season.rate, 0, 100000);
    int taken = 0;
    num("season_prize_taken", taken, 0, 1);
    g_season.taken = taken != 0;
    if (int(g_season.courses.size()) != g_season.rounds)
        g_season = Season{};
}
std::string Saved() // the live choices and season, and the season's results, as a saved season's text
{
    const std::vector<const char*> all = Courses();
    std::string text = "; A season of the Championship Builder: its choices, the season begun and its results\r\ntheme=" + std::to_string(g_theme) + "\r\nrounds=" +
        std::to_string(g_rounds) + "\r\n";
    for (int r = 0; r < kMostRounds; r++)
        text += "round" + std::to_string(r + 1) + "=" + (g_round[r] > 0 && g_round[r] <= int(all.size()) ? all[g_round[r] - 1] : "random") + "\r\n";
    text += "era=" + std::to_string(g_era) + "\r\nmaker=" + (g_maker >= 0 ? g_makerNames[g_maker] : std::string("any")) + "\r\ncountry=" + std::to_string(g_country) +
        "\r\npower=" + std::to_string(g_power) + "\r\ndrive=" + std::to_string(g_drive) + "\r\naspiration=" + std::to_string(g_asp) + "\r\nlaps=" + std::to_string(g_laps) +
        "\r\nlevel=" + std::to_string(g_level) + "\r\nstart=" + std::to_string(g_grid) + "\r\ntype=" + std::to_string(g_type) + "\r\nformat=" + std::to_string(g_format) + "\r\n";
    if (g_season.rounds)
    {
        text += "; the season begun\r\nseason_rounds=" + std::to_string(g_season.rounds) + "\r\nseason_format=" + std::to_string(g_season.format) + "\r\nseason_type=" +
            std::to_string(g_season.type) + "\r\nseason_courses=";
        for (size_t i = 0; i < g_season.courses.size(); i++)
            text += std::string(i ? "," : "") + all[g_season.courses[i]];
        text += "\r\nseason_rivals=";
        for (size_t i = 0; i < g_season.rivals.size(); i++)
            for (const auto& [name, key] : g_enemies)
                if (key == g_season.rivals[i])
                {
                    text += std::string(i ? "," : "") + name;
                    break;
                }
        text += "\r\nseason_laps=" + std::to_string(g_season.laps) + "\r\nseason_level=" + std::to_string(g_season.level) + "\r\nseason_start=" +
            std::to_string(g_season.grid) + "\r\nseason_era=" + std::to_string(g_season.era) + "\r\nseason_country=" + std::to_string(g_season.country) +
            "\r\nseason_drive=" + std::to_string(g_season.drive) + "\r\nseason_aspiration=" + std::to_string(g_season.asp) + "\r\nseason_maker=" +
            (g_season.maker >= 0 ? g_makerNames[g_season.maker] : std::string("any")) + "\r\nseason_power=" + std::to_string(g_season.power) + "\r\nseason_prizes=";
        for (size_t i = 0; i < g_season.prizes.size(); i++)
            text += std::string(i ? "," : "") + g_season.prizes[i];
        text += "\r\nseason_prize=" + std::to_string(g_season.prize) + "\r\nseason_rate=" + std::to_string(g_season.rate) + "\r\nseason_prize_taken=" + std::to_string(g_season.taken && !g_given.count(g_slot) ? 1 : 0) +
            "\r\n; its results (the game's record words)\r\n";
        for (const auto& [code, word] : hal::ModEventsTake(kPrefix))
        {
            char b[64];
            snprintf(b, sizeof b, "%s=%08X\r\n", code.c_str(), word);
            text += b;
        }
    }
    return text;
}
bool g_deleted = false; // the season in use was deleted: its slot stays empty until it is picked again
void SaveChoices()
{
    if (!g_deleted)
        WriteAll(SlotFile(g_slot), Saved());
    WriteAll(hal::CardRoot() / "champ.ini", "; The Championship Builder's season in use (champ/seasonN.ini)\r\nslot=" + std::to_string(g_slot + 1) + "\r\n");
}
void LoadSlot(int slot) // a saved season in use: its choices, and its results in place of the last one's
{
    g_slot = slot;
    Fill(1);
    const std::map<std::string, std::string> k = Keys(ReadAll(SlotFile(slot)));
    Apply(k);
    g_season.taken |= g_given.count(slot) != 0;
    hal::ModEventsForget(kPrefix);
    for (const auto& [key, value] : k)
        if (!key.compare(0, strlen(kPrefix), kPrefix))
            hal::ModEventsPut(key, uint32_t(strtoul(value.c_str(), nullptr, 16)));
}
bool g_loaded = false; // the card's choices
void LoadChoices()
{
    if (g_loaded)
        return;
    g_loaded = true;
    Fill(1);
    const std::map<std::string, std::string> k = Keys(ReadAll(hal::CardRoot() / "champ.ini"));
    if (const auto slot = k.find("slot"); slot != k.end() && atoi(slot->second.c_str()) >= 1 && atoi(slot->second.c_str()) <= kSlots)
        g_slot = atoi(slot->second.c_str()) - 1;
    else if (k.count("rounds")) // (the first builds kept one season in champ.ini itself)
        return Apply(k), SaveChoices();
    Apply(Keys(ReadAll(SlotFile(g_slot)))); // (its results are in modevents.ini already)
}
void UseSlot(int slot)
{
    if (slot == g_slot && !g_deleted)
        return;
    SaveChoices(); // (this one's results go with it)
    g_deleted = false;
    LoadSlot(slot);
    SaveChoices();
}

// whether a car can race the season as chosen: "" when it can, else why not (power in the script's HP, km, oil life)
std::string CarProblem(const std::string& car, int hp, int weight, double km, double oil)
{
    // the player's car keeps the rules GT4's row cannot ask (the maker, the most power) and, for a clear word now, the rest
    const auto mine = g_facts.find(car);
    const int ps = int(std::lround(hp / 0.98632));
    if (mine == g_facts.end())
        return "Unknown car";
    const SynthCar* known = nullptr;
    for (const SynthCar& c : kSynthCars)
        if (car == c.car)
            known = &c;
    const bool race = known && known->race;
    const EventType& type = Types()[g_type];
    // which rule it breaks, in the order a player would think of them
    const CarFacts& f = mine->second;
    if (!KeepsType(type, car, f, ps, weight, race))
    {
        const std::string name = type.name;
        return "Not eligible: " + name.substr(0, name.find(':'));
    }
    if (g_maker >= 0 && f.maker != g_maker)
    {
        std::string maker = g_makerNames[g_maker];
        if (!maker.empty())
            maker[0] = char(toupper(uint8_t(maker[0])));
        return maker + " only";
    }
    if (!InCountry(g_country, f.country))
        return g_country == 7 ? std::string("European cars only") : std::string(kCountries[g_country]) + " cars only";
    if (kEras[g_era].from && (f.year < kEras[g_era].from || f.year > kEras[g_era].to))
        return g_era == 1 ? std::string("Pre-1970 cars only") : std::string(kEras[g_era].name) + " cars only";
    if (g_drive && f.drive != g_drive - 1)
        return std::string(kDrives[g_drive]) + " cars only";
    if (g_asp && (g_asp == 1 ? f.asp != 1 : f.asp < 2))
        return g_asp == 1 ? "NA cars only" : "Turbo cars only";
    if (kPowers[g_power] && ps > kPowers[g_power])
        return "Over " + std::to_string(kPowers[g_power]) + " PS";
    if (!Keeps(car, f, ps, weight, race))
        return "Not eligible";
    if (type.lemons && km < kLemonKm)
        return "Needs 50,000 km+ (has " + std::to_string(int(km)) + ")";
    if (type.lemons && oil > kLemonOil)
        return "Needs a worn engine";
    return "";
}
// whether a car can race the season begun, by its own rules (the choices may have been changed since): "" or why not
std::string SeasonProblem(const std::string& car, int hp, int weight, double km, double oil)
{
    if (std::getenv("GT4_CB_ANY_CAR")) // (tests, as Start's)
        return "";
    const auto swap = [] {
        std::swap(g_type, g_season.type), std::swap(g_era, g_season.era), std::swap(g_country, g_season.country), std::swap(g_drive, g_season.drive);
        std::swap(g_asp, g_season.asp), std::swap(g_maker, g_season.maker), std::swap(g_power, g_season.power);
    };
    swap();
    const std::string why = CarProblem(car, hp, weight, km, oil);
    swap();
    return why;
}
// a distance as the game shows it ("12,345.6 km", or miles), in km
double Km(const std::string& shown)
{
    std::string km;
    for (const char c : shown)
        if (isdigit(uint8_t(c)) || c == '.')
            km += c;
    return atof(km.c_str()) * (shown.find("mi") != std::string::npos ? 1.609344 : 1.0);
}
double LapKm(const char* course)
{
    const uint32_t m = hal::VspecLapMetres(course);
    return (m ? m : 4000) / 1000.0;
}
double SeasonKm(const Season& s) // all its races
{
    const std::vector<const char*> all = Courses();
    double km = 0;
    for (const int c : s.courses)
        km += LapKm(all[c]) * s.laps;
    return km;
}
// ---- what it pays (src/hal/vspec_pay.cpp)
constexpr double kEventsShare = 0.7, kBonusShare = 0.4; // single events pay this much of a championship's race; the title, this much of its races'
double RateOf(const Season& s) { return s.rate ? s.rate : hal::PayRate(g_carPower, g_carWeight); }
double SeasonPays(double rate, double km, int rounds, int level, bool events) // every race won, and the title
{
    return hal::PayWin(rate, km / rounds, level, 6) * rounds * (events ? kEventsShare : 1.0 + kBonusShare);
}
// What a car is worth: its price, or for one GT4 has none for (30 concept cars) the middle one of the nine nearest in power
int WorthOf(const SynthCar& car)
{
    static std::map<std::string, int> known;
    if (const auto it = known.find(car.car); it != known.end())
        return it->second;
    if (const int price = gt4_vspec_car_price(hal::GameString(car.car)); price > 0)
        return price;
    std::vector<std::pair<int, int>> near_; // how far off in power, price
    for (const SynthCar& o : kSynthCars)
        if (const int price = o.ps && o.race == car.race ? gt4_vspec_car_price(hal::GameString(o.car)) : 0; price > 0)
            near_.push_back({ std::abs(int(o.ps) - int(car.ps)), price });
    std::sort(near_.begin(), near_.end());
    near_.resize(std::min<size_t>(near_.size(), 9));
    std::sort(near_.begin(), near_.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    return known[car.car] = near_.empty() ? 5000000 : near_[near_.size() / 2].second;
}
// A season's prize, for a championship's title or for every one of its single events won: a car that keeps the rules, of the
// dearer ones among those worth up to twice what the season pays, so a short easy season gives a modest car and a
// long hard one a great one; a choice of two from driver level 10, of three from 20
void DrawPrizes(Season& s)
{
    std::mt19937 random{ std::random_device{}() };
    const int level = atoi(hal::XpCommand("level")), choices = level >= 20 ? 3 : level >= 10 ? 2 : 1;
    std::vector<std::pair<int, std::string>> fits;
    std::set<std::string> named;
    for (const SynthCar& o : kSynthCars)
        if (const auto f = g_facts.find(o.car); f != g_facts.end() && o.ps && o.car != g_car && Keeps(o.car, f->second, o.ps, o.kg, o.race) &&
            *gt4_vspec_label_name(hal::GameString(o.car)) && named.insert(gt4_vspec_label_name(hal::GameString(o.car))).second)
            fits.push_back({ WorthOf(o), o.car });
    const int worth = hal::PayCarWorth(SeasonPays(RateOf(s), SeasonKm(s), s.rounds, s.level, s.format == 1));
    std::erase_if(fits, [&](const auto& f) { return f.first > worth; });
    if (fits.empty()) // (nothing the rules let in is that cheap: any car that is)
        for (const SynthCar& o : kSynthCars)
            if (const int price = gt4_vspec_car_price(hal::GameString(o.car)); price > 0 && price <= worth && o.car != g_car && *gt4_vspec_label_name(hal::GameString(o.car)))
                fits.push_back({ price, o.car });
    std::sort(fits.begin(), fits.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    fits.resize(std::min(fits.size(), std::max<size_t>(6, fits.size() / 3))); // (the dearest third, at least six)
    std::shuffle(fits.begin(), fits.end(), random);
    for (size_t i = 0; i < fits.size() && int(s.prizes.size()) < choices; i++)
        s.prizes.push_back(fits[i].second);
    if (!fits.empty())
        Log("vspec: championship builder: the prizes' worth: Cr. %d to %d", std::min_element(fits.begin(), fits.end())->first, std::max_element(fits.begin(), fits.end())->first);
    Log("vspec: championship builder: prize car: up to Cr. %d, %zu cars to draw from: %s", worth, fits.size(), s.prizes.empty() ? "-" : s.prizes[0].c_str());
}
// the season from the choices: "" when it can go, else why not
std::string Start()
{
    std::mt19937 random{ std::random_device{}() };
    const std::vector<const char*> all = Courses();
    if (all.empty())
        return "No courses";
    const std::string why = CarProblem(g_car, g_carPower, g_carWeight, g_carKm, g_carOil);
    if (!why.empty() && !std::getenv("GT4_CB_ANY_CAR")) // (the switch: tests of the rivals' picking, with any car)
        return why;
    const int myPs = int(std::lround(g_carPower / 0.98632)); // (the script's power is in HP)
    const EventType& type = Types()[g_type];
    bool race = false;
    for (const SynthCar& c : kSynthCars)
        if (g_car == c.car)
            race = c.race;

    Season s;
    s.rounds = g_rounds, s.format = g_format, s.type = g_type;
    // a Random round draws a course no other round has, while there are any
    std::set<int> used;
    for (int r = 0; r < g_rounds; r++)
        if (g_round[r] > 0 && g_round[r] <= int(all.size()))
            used.insert(g_round[r] - 1);
    for (int r = 0; r < g_rounds; r++)
    {
        int c = g_round[r] > 0 && g_round[r] <= int(all.size()) ? g_round[r] - 1 : -1;
        if (c < 0)
        {
            std::vector<int> free;
            for (int i = 0; i < int(all.size()); i++)
                if (!used.count(i))
                    free.push_back(i);
            c = free.empty() ? int(std::uniform_int_distribution<size_t>(0, all.size() - 1)(random)) : free[std::uniform_int_distribution<size_t>(0, free.size() - 1)(random)];
            used.insert(c);
        }
        s.courses.push_back(c);
    }
    s.laps = g_laps, s.level = g_level, s.grid = g_grid, s.era = g_era, s.country = g_country, s.drive = g_drive, s.asp = g_asp, s.maker = g_maker, s.power = g_power;
    s.rate = int(std::lround(hal::PayRate(g_carPower, g_carWeight)));

    // the rivals: of the player's kind, keeping the rules, nearest the level's power to weight; then the nearest others
    const int others = std::clamp(gt4_grid_cars(), 6, 32) - 1;
    const double ratio = g_carPower > 0 && g_carWeight > 0 ? double(g_carWeight) / myPs : 10.0;
    // (a lemon's own tired power is the measure; the rivals' engines are fresh, so they are picked a little slower)
    const double target = ratio * (1.30 - 0.055 * (g_level - 1)) * (type.lemons ? 1.08 : 1.0);
    // keep: cars that keep the rules with opponents for tarmac; spare: ones that keep them but only have rally opponents (GT4 has no tarmac
    // rival for some, the Impreza wagons among them); outside: the rest, those breaking the fewest rules first
    std::vector<std::pair<double, uint32_t>> keep, spare, outside;
    std::set<uint32_t> seen;
    const int midYear = kEras[g_era].from ? (kEras[g_era].from + kEras[g_era].to) / 2 : 0;
    for (const SynthCar& o : kSynthCars)
    {
        const auto f = g_facts.find(o.car);
        if (f == g_facts.end() || o.race != race || !o.ps)
            continue;
        const double pw = std::fabs(std::log(double(o.kg) / o.ps / target));
        const bool keeps = Keeps(o.car, f->second, o.ps, o.kg, o.race);
        auto e = *o.tarmac ? g_enemies.find(o.tarmac) : g_enemies.end();
        if (e == g_enemies.end() && keeps)
        {
            for (const char* other : { o.dirt, o.snow })
                if (e == g_enemies.end() && *other)
                    e = g_enemies.find(other);
            if (e != g_enemies.end() && seen.insert(e->second).second)
                spare.push_back({ pw, e->second });
            continue;
        }
        if (e == g_enemies.end() || !seen.insert(e->second).second)
            continue;
        if (keeps)
            keep.push_back({ pw, e->second });
        else if (!kPowers[g_power] || o.ps <= kPowers[g_power] * 1.1) // (never much over the power asked)
            outside.push_back({ Misses(o.car, f->second, o.ps, o.kg, o.race) * 10.0 + pw + (midYear ? std::abs(f->second.year - midYear) / 10.0 : 0.0), e->second });
    }
    std::sort(keep.begin(), keep.end());
    std::sort(spare.begin(), spare.end());
    std::sort(outside.begin(), outside.end());
    // the best that keep the rules, a few more than needed, in a new order each season; then those with rally opponents
    keep.resize(std::min(keep.size(), size_t(others + others / 2)));
    std::shuffle(keep.begin(), keep.end(), random);
    for (size_t i = 0; i < keep.size() && int(s.rivals.size()) < others; i++)
        s.rivals.push_back(keep[i].second);
    for (size_t i = 0; i < spare.size() && int(s.rivals.size()) < others; i++)
        s.rivals.push_back(spare[i].second);
    const int fit = int(s.rivals.size());
    for (size_t i = 0; i < outside.size() && int(s.rivals.size()) < others; i++)
        s.rivals.push_back(outside[i].second);
    if (int(s.rivals.size()) < others)
        return "Not enough cars";
    const int broke = others - fit;
    g_note = broke == 1 ? "1 rival outside the rules"
        : broke > 1 ? std::to_string(broke) + " rivals outside the rules" : "";

    DrawPrizes(s);
    hal::ModEventsForget(kPrefix); // (a new season: none of the last one's results)
    g_season = std::move(s);
    g_given.erase(g_slot);
    SaveChoices();
    std::string list;
    for (const int c : g_season.courses)
        list += std::string(" ") + all[c];
    Log("vspec: championship builder: %s, %s, %d rounds:%s, %d laps, level %d, %zu rivals (%d keep the rules, %d from outside them), for %s (%.0f km, oil %.2f)", type.name,
        FormatName(g_season.format).c_str(), g_season.rounds, list.c_str(), g_season.laps, g_season.level, g_season.rivals.size(), fit, broke, g_car.c_str(), g_carKm, g_carOil);
    return {};
}

std::string Credits(long cr) // "Cr. 1,234,500"
{
    std::string n = std::to_string(cr);
    for (int i = int(n.size()) - 3; i > 0; i -= 3)
        n.insert(size_t(i), ",");
    return "Cr. " + n;
}
std::string Prize() // the page's line under the rows: the season's prizes, estimated for rounds still to be drawn
{
    const std::vector<const char*> all = Courses();
    // a drawn round counts as a typical course: the middle lap length, so the Nordschleife doesn't skew it
    std::vector<double> laps;
    for (const char* c : all)
        laps.push_back(LapKm(c));
    std::sort(laps.begin(), laps.end());
    const double typical = laps.empty() ? 4.0 : laps[laps.size() / 2];
    double km = 0;
    int drawn = 0;
    for (int r = 0; r < g_rounds; r++)
        if (g_round[r] > 0 && g_round[r] <= int(all.size()))
            km += LapKm(all[g_round[r] - 1]) * g_laps;
        else
            km += typical * g_laps, drawn++;
    long cr = std::lround(SeasonPays(hal::PayRate(g_carPower, g_carWeight), km, g_rounds, g_level, g_format == 1) / 100.0) * 100;
    cr = gt4_rygar_bonus((std::string(kPrefix) + "02x_0000").c_str(), int(std::min(cr, 200000000L)));
    if (drawn)
        cr = std::max(500L, std::lround(cr / 500.0) * 500); // (a rough figure: round it)
    return "Reward: " + Credits(cr) + (drawn ? " (est.)" : "");
}
}

const std::map<std::string, hal::CarFacts>& hal::AllCarFacts()
{
    static std::once_flag once;
    std::call_once(once, ReadFacts);
    return g_facts;
}

// ---- the series, made once at the start (src/hal/vspec_synth.cpp, SynthStart)
void hal::ChampStart()
{
    if (!VspecOn())
        return;
    std::map<std::string, uint32_t> races;
    if (!VspecNames("ENEMY_CARS", g_enemies) || !VspecNames("COURSE", g_courses) || !VspecNames("RACE", races) || !races.count(kBase))
        return Log("vspec: championship builder: the disc's tables did not read, no Championship Builder");
    hal::AllCarFacts();
    // anyone may enter (the row's rules are set as each row is read); prizes and the rest are filled in then too
    const std::string open = " @0x45:u8=0 @0x46:u8=0 @0x48:u8=0 @0x49:u8=0 @0x4A:u8=0 @0x38:s16=0 @0x3A:s16=0 @0x92:u8=0 @0x94:u8=0 @0x95:u8=0 @0x96:u8=0 @0x3E:u8=6\n";
    for (const int n : kRoundCounts)
        for (const bool events : { false, true })
        {
            std::string edits;
            for (int r = events ? 1 : 0; r <= n; r++)
            {
                g_keys[VspecNewKey(Code(n, r, events))] = { n, r, events };
                edits += "RACE +" + Code(n, r, events) + " from " + kBase + open;
            }
            ModEventsOwn(SeriesName(n, events), events ? "Custom Events" : "Custom Championship",
                events ? "Custom events" :
                         "Custom championship",
                kBase, "", edits);
        }
    g_ready = true;
}

bool hal::ChampRow(uint32_t key, void* row)
{
    const auto k = g_keys.find(key);
    g_live = k != g_keys.end();
    if (!g_live)
        return false;
    std::lock_guard guard(g_lock);
    LoadChoices();
    const auto [rounds, race, events] = k->second;
    if (g_season.rounds != rounds || int(g_season.courses.size()) != rounds || (g_season.format == 1) != events)
        return false;
    const std::vector<const char*> all = Courses();
    const int at = g_season.courses[std::clamp(race - 1, 0, rounds - 1)];
    const char* name = all[at];
    uint8_t* r = static_cast<uint8_t*>(row);
    const uint32_t course = g_courses.at(name);
    memcpy(r, &course, 4);
    const uint16_t none = 0;
    memcpy(r + 0x18, &none, 2); // no time limit
    r[0x43] = uint8_t(g_season.laps);
    r[0x3E] = 6;
    r[0x4A] = 0;
    // the rules GT4 checks itself
    const Era& e = kEras[g_season.era];
    const int16_t from = int16_t(e.from), to = int16_t(e.to);
    memcpy(r + 0x38, &from, 2);
    memcpy(r + 0x3A, &to, 2);
    r[0x46] = uint8_t(g_season.drive);
    r[0x48] = uint8_t(g_season.asp);
    r[0x96] = uint8_t(g_season.country);
    // and the event type's, where GT4's row can ask it (between rounds it checks the car the player changes to)
    const EventType& t = Types()[g_season.type];
    if (!e.from && t.from)
    {
        const int16_t f = int16_t(t.from), u = int16_t(t.to);
        memcpy(r + 0x38, &f, 2);
        memcpy(r + 0x3A, &u, 2);
    }
    if (!g_season.drive && t.drive >= 0)
        r[0x46] = uint8_t(t.drive + 1);
    if (!g_season.asp && (t.asp == 1 || t.asp == 2))
        r[0x48] = uint8_t(t.asp);
    if (!g_season.country && t.country)
        r[0x96] = uint8_t(t.country == 2 ? 1 : t.country == 3 ? 2 : t.country == 4 ? 3 : t.country == 7 ? 4 : t.country == 6 ? 5 : t.country == 5 ? 6 : t.country == 99 ? 7 : 0);
    for (int i = 0; i < 8; i++) // the drivers' speed and braking, percent
        r[0x57 + i] = uint8_t(80 + 2 * g_season.level);
    // prizes: by the race's kilometres and the level, in hundreds of credits; the season's bonus, a race's win
    const double rate = RateOf(g_season), first = PayWin(rate, LapKm(name) * g_season.laps, g_season.level, 6) * (events ? kEventsShare : 1.0);
    const double share[6] = { 1.0, 0.5, 0.35, 0.25, 0.15, 0.1 };
    for (int i = 0; i < 6; i++)
    {
        const uint16_t p = uint16_t(std::lround(first * share[i] / 100.0));
        memcpy(r + 0x20 + 2 * i, &p, 2);
    }
    const int16_t bonus = int16_t(events ? 0 : std::clamp(std::lround(PayWin(rate, SeasonKm(g_season) / rounds, g_season.level, 6) * rounds * kBonusShare / 100.0), 0l, 32767l));
    memcpy(r + 0x2C, &bonus, 2);
    return true;
}

// The game writes a save: the prizes given since the last one are in it
void hal::ChampSave()
{
    std::lock_guard guard(g_lock);
    for (const int slot : g_given)
    {
        std::string text = ReadAll(SlotFile(slot));
        if (const size_t at = text.find("season_prize_taken=0"); at != std::string::npos)
            text[at + 19] = '1', WriteAll(SlotFile(slot), text);
    }
    g_given.clear();
}

int hal::VspecCarWorth(const std::string& label)
{
    // the prize cars without a price that kSynthCars has not, as they have no stock opponent: their power (tools/vspec_synth_gen.py's)
    constexpr SynthCar kNoOpponent[] = { { "dome_zero_78", 145 }, { "ford_gt_concept_dmv_02", 507 }, { "gtr_concept_tmv_01", 455 }, { "lemans_quattro_03", 610 },
        { "model_t_tourer_15", 20 }, { "motor_carriage_886", 1 }, { "patent_motor_wagen_886", 1 } };
    for (const std::span<const SynthCar> cars : { std::span<const SynthCar>(kSynthCars), std::span<const SynthCar>(kNoOpponent) })
        for (const SynthCar& car : cars)
            if (label == car.car)
                return WorthOf(car);
    return gt4_vspec_car_price(GameString(label.c_str()));
}
int hal::ChampStartType() { return g_live && g_season.rounds ? g_season.grid : -1; }

int hal::ChampPool(uint32_t key, void* to)
{
    const auto k = g_keys.find(key);
    if (k == g_keys.end())
        return 0;
    std::lock_guard guard(g_lock);
    LoadChoices();
    if (g_season.rivals.empty() || g_season.rounds != k->second.rounds || (g_season.format == 1) != k->second.events)
        return 0;
    if (uint32_t* w = static_cast<uint32_t*>(to))
    {
        *w++ = uint32_t(g_season.rivals.size()), *w++ = 0;
        for (const uint32_t row : g_season.rivals)
            *w++ = row, *w++ = 38, *w++ = ~0u, *w++ = ~0u;
    }
    return int(8 + 16 * g_season.rivals.size());
}

std::vector<std::string> hal::ChampCarLabels()
{
    std::lock_guard guard(g_lock);
    std::vector<std::string> list;
    for (const auto& [name, f] : g_facts)
        list.push_back(name);
    return list;
}
bool hal::ChampRaced(double& km, int& level, int& cars, std::string& car)
{
    std::lock_guard guard(g_lock);
    if (!g_season.rounds)
        return false;
    km = SeasonKm(g_season) / g_season.rounds, level = g_season.level, cars = int(g_season.rivals.size()) + 1, car = g_car;
    return true;
}
// The builder has no event hall. Only its active, playable season can back GT4's
// suspended points table, including after loading a save from disk.
bool hal::ChampCanResume(const char* code)
{
    if (!g_ready || strncmp(code, kPrefix, strlen(kPrefix)) || !VspecFeature("champ"))
        return false;
    std::lock_guard guard(g_lock);
    LoadChoices();
    return g_season.rounds && !g_season.format && !g_season.rivals.empty() && Code(g_season.rounds, 0) == code;
}

const char* hal::ChampCommand(const char* what)
{
    static std::string text;
    std::lock_guard guard(g_lock);
    std::string w = what ? what : "";
    LoadChoices();
    if (!g_ready)
        text = w == "start" ? "The Championship Builder needs Z-tune" : "";
    else if (!w.compare(0, 4, "car|")) // car|label|power|weight|km|oil used up
    {
        std::vector<std::string> f;
        for (size_t at = 4; at <= w.size();)
        {
            const size_t bar = std::min(w.find('|', at), w.size());
            f.push_back(w.substr(at, bar - at));
            at = bar + 1;
        }
        f.resize(5);
        g_car = f[0], g_carPower = atoi(f[1].c_str()), g_carWeight = atoi(f[2].c_str());
        g_carKm = Km(f[3]);
        g_carOil = f[4].empty() ? 1 : 1 - atof(f[4].c_str());
        text.clear();
    }
    else if (w == "carwhy") // whether the car you are in can race the season as chosen: "" or why not
        text = CarProblem(g_car, g_carPower, g_carWeight, g_carKm, g_carOil);
    else if (!w.compare(0, 5, "fits|")) // fits|label|power|weight|km|oil used up: "1" when a garage car can race the season as chosen
    {
        std::vector<std::string> f;
        for (size_t at = 5; at <= w.size();)
        {
            const size_t bar = std::min(w.find('|', at), w.size());
            f.push_back(w.substr(at, bar - at));
            at = bar + 1;
        }
        f.resize(5);
        text = CarProblem(f[0], atoi(f[1].c_str()), atoi(f[2].c_str()), Km(f[3]), f[4].empty() ? 1 : 1 - atof(f[4].c_str())).empty() ? "1" : "";
    }
    else if (w == "start")
        text = Start();
    else if (w == "resume") // the season saved goes on: "" or why not
        text = g_season.rounds ? SeasonProblem(g_car, g_carPower, g_carWeight, g_carKm, g_carOil) : "Not started";
    else if (!w.compare(0, 8, "racewhy|")) // racewhy|race code|label|power|weight|km|oil used up: why a car cannot enter one of the season's races, "" when it can (or it is no race of the builder's)
    {
        std::vector<std::string> f;
        for (size_t at = 8; at <= w.size();)
        {
            const size_t bar = std::min(w.find('|', at), w.size());
            f.push_back(w.substr(at, bar - at));
            at = bar + 1;
        }
        f.resize(6);
        text = g_season.rounds && !f[0].compare(0, strlen(kPrefix), kPrefix)
            ? SeasonProblem(f[1], atoi(f[2].c_str()), atoi(f[3].c_str()), Km(f[4]), f[5].empty() ? 1 : 1 - atof(f[5].c_str())) : "";
    }
    else if (w == "begun")
        text = g_season.rounds ? "1" : "";
    else if (w == "code")
        text = g_season.rounds ? Code(g_season.rounds, 0, g_season.format == 1) : ""; // (a championship's is its _RR00 row: GT4 reads the
                                                                                    // rounds from it, and finds no rounds under _0000)
    else if (!w.compare(0, 10, "logo|Round")) // a round's course, for its logo ("" none: random, or not in the season)
    {
        const int r = atoi(w.c_str() + 10) - 1;
        const std::vector<const char*> all = Courses();
        text = r >= 0 && r < g_rounds && g_round[r] > 0 && g_round[r] <= int(all.size()) ? all[g_round[r] - 1] : "";
    }
    else if (!w.compare(0, 8, "delslot|")) // a saved season deleted on the Seasons page: its file, and its results if it is the one in use
    {
        const int n = atoi(w.c_str() + 8) - 1;
        if (n >= 0 && n < kSlots)
        {
            std::error_code ec;
            std::filesystem::remove(SlotFile(n), ec);
            g_given.erase(n);
            if (n == g_slot)
            {
                LoadSlot(n); // (nothing to load: the choices and season back to new, its results forgotten)
                hal::ModEventsSave();
                g_deleted = true;
            }
            Log("vspec: championship builder: season %d deleted", n + 1);
        }
        text.clear();
    }
    else if (w == "photo" || !w.compare(0, 6, "photo|")) // the Custom Events page's photo: new page; the course's, "" when it is up
    {
        static std::string up;
        if (w == "photo")
            up.clear(), g_mapUp.clear(), g_photoSide = 0, text.clear();
        else if (text = hal::CoursePhotoPath(w.substr(6)); text == up)
            text.clear();
        else if (!text.empty())
            up = text, g_photoSide ^= 1;
    }
    else if (!w.compare(0, 4, "map|")) // and the course's map, "" when it is up
    {
        if (text = hal::CourseMapPath(w.substr(4)); text == g_mapUp)
            text.clear();
        else if (!text.empty())
            g_mapUp = text;
    }
    else if (w == "photoside") // which of its two pictures that one goes in
        text = std::to_string(g_photoSide);
    else if (w == "slotsync") // the Seasons page opens: the season in use written out, so its card is up to date
        SaveChoices(), text = std::to_string(g_slot + 1);
    else if (!w.compare(0, 6, "slotat")) // the slot that the Seasons page shows beside its list; "slotat|N" sets it
    {
        static int at = 0;
        if (w.size() > 7)
            at = atoi(w.c_str() + 7);
        text = std::to_string(at);
    }
    else if (!w.compare(0, 5, "slot|")) // slot|N|field: a line of a season on the Seasons page
    {
        const int n = atoi(w.c_str() + 5);
        const size_t bar = w.find('|', 5);
        text = n >= 1 && n <= kSlots && bar != std::string::npos ? SlotCard(n - 1, w.substr(bar + 1)) : "";
    }
    else if (!w.compare(0, 8, "useslot|")) // the season picked there, now in use
    {
        const int n = atoi(w.c_str() + 8);
        if (n >= 1 && n <= kSlots)
            UseSlot(n - 1);
        text.clear();
    }
    else if (w == "summary") // the line under the heading: what the season is
        text = "Season " + std::to_string(g_slot + 1) + "  -  " + std::string(Types()[g_type].name) + "  -  " + std::to_string(g_rounds) + (g_format ? " races  -  " : " rounds  -  ") +
            std::to_string(g_laps) + (g_laps == 1 ? " lap" : " laps") + "  -  Difficulty " + std::to_string(g_level);
    else if (w == "photo") // the page's background: one of the Photo Lab's own dark photographs (piece/labo_bg), a class each
    {
        static constexpr int kBright[] = { 8, 15, 10, 11, 9, 3, 12, 5, 7 }; // (the lighter ones: the rest are near black behind the panels)
        char name[48];
        snprintf(name, sizeof name, "piece/labo_bg/pa_bg%02d.img", kBright[g_type % std::size(kBright)]);
        text = name;
    }
    else if (w == "flyer") // the class's picture: one of GT4's own event flyers (piece/event_flyer)
        text = Flyer(Types()[g_type].name);
    else if (w == "rules1")
        text = std::string(Types()[g_type].name) + "   (" + kCategories[Types()[g_type].cat] + ")";
    else if (w == "rules2") // the other rules that are set, or that there are none
    {
        text.clear();
        for (const auto& [row, words] : { std::pair{ "Era", "Years" }, { "Country", "From" }, { "Power", "Power" }, { "Drive", "Drivetrain" }, { "Asp", "Engine" } })
        {
            const std::vector<std::string> list = Items(row);
            const int i = Index(row);
            if (i > 0 && i < int(list.size()))
                text += std::string(text.empty() ? "" : ",  ") + words + ": " + list[i];
        }
        if (text.empty())
            text = "No other rules";
    }
    else if (w == "title")
    {
        // the class's own short name ("Lemons", "Classics"): a longer heading runs under the money bar
        text = g_season.type ? Types()[g_season.type].name : (g_season.format ? "Custom Events" : "Custom Championship");
        if (text.find(':') != std::string::npos)
            text.erase(text.find(':'));
    }
    else if (!w.compare(0, 11, "shown|Round")) // a round's row is shown: the season has it
        text = atoi(w.c_str() + 11) >= 1 && atoi(w.c_str() + 11) <= g_rounds ? "1" : "";
    else if (w == "list") // the script's list for the season's championship or events
        text = g_season.rounds ? "ChampEvents" + std::string(g_season.format ? "E" : "") + std::to_string(g_season.rounds) : "";
    else if (!w.compare(0, 4, "nav|")) // the d-pad on the builder's page: nav|<focused>|<l r u d> -> "C:Round3", "S:Laps", "P:Start", or "" (not ours)
    {
        // two columns, as laid out in ChampLayout: the calendar's rounds, and New Season, Entry Rules and the season's rows on
        // the right; left and right go across to the button at the nearest height. (The game's own moves go by distance, so
        // from most of the right column they never reached the calendar.)
        const size_t bar = w.find('|', 4);
        const std::string from = w.substr(4, bar == std::string::npos ? std::string::npos : bar - 4);
        const char dir = bar == std::string::npos ? 0 : w[bar + 1];
        struct Spot { std::string name; int y; };
        std::vector<Spot> cal, side;
        for (int r = 0; r < g_rounds; r++)
            cal.push_back({ "C:Round" + std::to_string(r + 1), 92 + 26 + r * 32 + 16 });
        cal.insert(cal.begin(), { "H:Theme", 92 + 13 }); // (the calendar's head: Rounds, and Theme beside it)
        side.push_back({ "P:Start", 72 });
        side.push_back({ "S:Rules", 92 + 108 + 4 + 16 }); // (and the Garage beside it)
        const char* rows[] = { "Format", "Laps", "Level", "Grid", "Prize" };
        for (int i = 0; i < int(std::size(rows)); i++)
            side.push_back({ std::string("S:") + rows[i], 92 + 108 + 44 + 23 + i * 30 + 13 });
        const auto find = [&](const std::vector<Spot>& v) {
            for (size_t i = 0; i < v.size(); i++)
                if (v[i].name.substr(2) == from)
                    return int(i);
            return -1;
        };
        const auto nearest = [](const std::vector<Spot>& v, int y) {
            size_t best = 0;
            for (size_t i = 1; i < v.size(); i++)
                if (abs(v[i].y - y) < abs(v[best].y - y))
                    best = i;
            return v[best].name;
        };
        const int c = find(cal), sd = find(side);
        text.clear();
        if (from == "Rounds")
            text = dir == 'r' ? "H:Theme" : dir == 'd' && cal.size() > 1 ? cal[1].name : dir == 'u' ? "P:Start" : "-";
        else if (from == "Theme" && dir == 'l')
            text = "H:Rounds";
        else if (from == "Theme" && dir == 'u')
            text = "P:Start";
        else if (from == "Garage")
            text = dir == 'l' ? "S:Rules" : dir == 'u' ? "P:Start" : dir == 'd' ? "S:Format" : "-";
        else if (from == "Rules" && dir == 'r')
            text = "S:Garage";
        else if (from == "Continue")
            text = dir == 'r' ? "P:Start" : dir == 'd' ? "S:Rules" : dir == 'l' && !cal.empty() ? cal[0].name : "-";
        else if (c >= 0)
            text = dir == 'u' ? (c > 0 ? cal[c - 1].name : "-") : dir == 'd' ? (c + 1 < int(cal.size()) ? cal[c + 1].name : "-") : dir == 'r' ? nearest(side, cal[c].y) : "-";
        else if (sd >= 0)
            text = dir == 'u' ? (sd > 0 ? side[sd - 1].name : "-") : dir == 'd' ? (sd + 1 < int(side.size()) ? side[sd + 1].name : "-")
                : dir == 'l' ? (from == "Start" && g_season.rounds ? "P:Continue" : cal.empty() ? "-" : nearest(cal, side[sd].y)) : "-";
    }
    else if (!w.compare(0, 4, "log|")) // a line for the log, from the script
    {
        Log("champ: %s", w.c_str() + 4);
        text.clear();
    }
    else if (!w.compare(0, 3, "is|")) // whether a list of the script's is one of those
        text = !w.compare(3, 11, "ChampEvents") ? "1" : "";
    else if (w == "prizewon" || w == "prizetake") // the season won and its car not yet given: the car's label, else ""
    {
        text.clear();
        if (g_season.rounds && !g_season.taken)
        {
            char e[4];
            const auto taken = hal::ModEventsTake(kPrefix);
            const bool won = GetEnvironmentVariableA("GT4_CB_PRIZE_WON", e, sizeof e) > 0 || // (for tests)
                ResultsOf(std::map<std::string, uint32_t>(taken.begin(), taken.end()), g_season.rounds, g_season.format == 1).won;
            if (won && g_season.prizes.empty()) // (single events begun before 0.9.11 have none drawn)
                DrawPrizes(g_season), SaveChoices();
            if (won && !g_season.prizes.empty())
            {
                text = g_season.prizes[std::clamp(g_season.prize, 0, int(g_season.prizes.size()) - 1)];
                if (w == "prizetake")
                {
                    g_season.taken = true, g_given.insert(g_slot);
                    SaveChoices();
                    Log("vspec: championship builder: prize car %s given", text.c_str());
                }
            }
        }
    }
    else if (!w.compare(0, 8, "isround|"))
        text = !w.compare(8, 5, "Round") && w.size() > 13 && isdigit(uint8_t(w[13])) ? "1" : ""; // (not "Rounds", the season's count)
    else if (!w.compare(0, 5, "wide|")) // a row whose list has courses' names
        text = w == "wide|Theme" || w == "wide|Slot" || (!w.compare(5, 5, "Round") && w.size() > 10 && isdigit(uint8_t(w[10]))) ? "1" : "";
    else if (w == "note")
        text = g_note;
    else if (w == "prize")
        text = Prize();
    else if (!w.compare(0, 5, "item|") || !w.compare(0, 5, "pick|"))
    {
        const size_t bar = w.find('|', 5);
        const std::string row = w.substr(5, bar - 5);
        const int i = bar == std::string::npos ? -1 : atoi(w.c_str() + bar + 1);
        if (w[0] == 'p')
            Pick(row, i), text.clear();
        else
        {
            const std::vector<std::string> list = Items(row);
            text = i >= 0 && i < int(list.size()) ? list[i] : std::string();
        }
    }
    else if (!w.compare(0, 6, "index|"))
        text = std::to_string(Index(w.substr(6)));
    // GT4's own course screen (CourseEntryRoot) for a round: the map's groups of courses it shows, a group at a time
    else if (!w.compare(0, 5, "edit|")) // the round it was opened for
        g_editRound = w.substr(5), text.clear();
    else if (w == "editing") // that round, once, as the builder comes back
        text = g_editRound, g_editRound.clear();
    else if (w == "editround")
        text = g_editRound;
    else if (!w.compare(0, 10, "roundcode|")) // the course of the round the course screen is open for, if it's in this group
    {
        const int r = g_editRound.size() > 5 ? atoi(g_editRound.c_str() + 5) - 1 : -1;
        const std::vector<const char*> all = Courses();
        const std::string code = r >= 0 && r < kMostRounds && g_round[r] > 0 && g_round[r] <= int(all.size()) ? all[g_round[r] - 1] : "", group = w.substr(10);
        text.clear();
        for (const CourseGroup& g : kCourseGroups)
            if (group == g.name)
                for (const char* c : g.codes)
                    if (c && code == c)
                        text = code;
        Log("vspec: championship builder: %s on the course screen's %s: %s", g_editRound.c_str(), group.c_str(), text.empty() ? "(not in it)" : text.c_str());
    }
    else if (!w.compare(0, 8, "cathint|")) // the course screen's line about L2/R2: "cathint|<group>|-1" or "|1"
    {
        const size_t bar = w.find('|', 8);
        const std::string now = w.substr(8, bar - 8);
        const int step = bar == std::string::npos ? 1 : atoi(w.c_str() + bar + 1), n = int(std::size(kCourseGroups));
        int at = 0;
        for (int i = 0; i < n; i++)
            if (now == kCourseGroups[i].name)
                at = i;
        const char* title = kCourseGroups[((at + step) % n + n) % n].title;
        text = step < 0 ? std::string("L2  ") + title : std::string(title) + "  R2";
    }
    else if (!w.compare(0, 9, "roundcat|")) // the group with the round's course in it
    {
        const int r = atoi(w.c_str() + 9 + 5) - 1;
        const std::vector<const char*> all = Courses();
        const std::string code = r >= 0 && r < kMostRounds && g_round[r] > 0 && g_round[r] <= int(all.size()) ? all[g_round[r] - 1] : "";
        text = kCourseGroups[0].name;
        for (const CourseGroup& g : kCourseGroups)
            for (const char* c : g.codes)
                if (c && code == c)
                    text = g.name;
    }
    else if (!w.compare(0, 6, "catof|")) // the course screen's group with this course in it (the first for none)
    {
        const std::string code = w.substr(6);
        text = kCourseGroups[0].name;
        for (const CourseGroup& g : kCourseGroups)
            for (const char* c : g.codes)
                if (c && code == c)
                    text = g.name;
    }
    else if (!w.compare(0, 8, "nextcat|")) // the group before or after this one ("nextcat|RoadTrack|1")
    {
        const size_t bar = w.find('|', 8);
        const std::string now = w.substr(8, bar - 8);
        const int step = bar == std::string::npos ? 1 : atoi(w.c_str() + bar + 1);
        const int n = int(std::size(kCourseGroups));
        int at = 0;
        for (int i = 0; i < n; i++)
            if (now == kCourseGroups[i].name)
                at = i;
        text = kCourseGroups[((at + step) % n + n) % n].name;
        Log("vspec: championship builder: the course screen's group %s -> %s", now.c_str(), text.c_str());
    }
    else if (!w.compare(0, 10, "setcourse|")) // the course picked there for the round: "" or why not
    {
        const std::string code = w.substr(10);
        const std::vector<const char*> all = Courses();
        text = "Not available in championships.";
        for (int i = 0; i < int(all.size()); i++)
            if (code == all[i] && !g_editRound.empty())
                Pick(g_editRound, i + 1), text.clear(), SaveChoices();
        Log("vspec: championship builder: %s from the course screen: %s%s", g_editRound.c_str(), code.c_str(), text.empty() ? "" : " (not one it races)");
    }
    else if (!w.compare(0, 7, "random|")) // a round's course drawn at the start
        Pick(w.substr(7), 0), text.clear(), SaveChoices();
    else
        text.clear();
    return text.c_str();
}

void hal::ChampCard()
{
    std::lock_guard guard(g_lock);
    g_loaded = false;
}
