#pragma once
// Cars that other regions got and the US disc only hides (docs/VSPEC-PLAN.md, "Hidden cars"): their models, paints and
// pictures are on it, their records are not. Each record starts as its nearest relative's (parts, physics, price); the
// paints' names and colors are the relative's where the two models have the same paint (t/cars/gen.py tells by the
// palettes). The classic Mini is on the Mini Marcos, which has its engine and axles, with the Mini's own size, weight and power.
#include <cstdint>
#include <vector>

struct HiddenPaint
{
    uint8_t number; // in the model's .pat, from 1
    const char* name;
    uint32_t color; // finish (1 solid, 3 metallic) << 24 | BGR
};
struct HiddenCar
{
    const char *label, *model, *name;
    std::vector<HiddenPaint> paints; // in the menus' order
};
inline const std::vector<HiddenCar> kHiddenCars = {
    { "vauxhall_calibra_race_94", "vxhl0002", "Vauxhall Calibra Touring Car `94", {
        { 1, "", 0x01BEBEBE },
    } },
    { "vauxhall_corsa_comf_14_3dr_01", "vxhl0003", "Vauxhall Corsa Comfort 1.4 `01", {
        { 1, "Aruba Blue", 0x019E4527 },
        { 2, "Breeze Blue Metallic", 0x038E6E41 },
        { 3, "Petrol Blue Metallic", 0x03463307 },
        { 4, "Nocturno Blue Mica", 0x03221509 },
        { 5, "Krypton Green Mica", 0x03191E15 },
        { 6, "Space Green Metallic", 0x0386937E },
        { 7, "Star Silver II Metallic", 0x037C7A79 },
        { 8, "Casablanca White", 0x019A9A9A },
        { 9, "Nepal Yellow Mica", 0x03287E99 },
        { 10, "Magma Red", 0x01161583 },
        { 11, "Rubens Red Mica", 0x03110C25 },
        { 12, "Black", 0x010E0E0E },
    } },
    { "vauxhall_tigra_16i_99", "vxhl0004", "Vauxhall Tigra 1.6i `99", {
        { 1, "Arden Blue", 0x0374281B },
        { 2, "Polar Sea Blue", 0x032F1704 },
        { 3, "Cypress Green", 0x03192A12 },
        { 4, "Brocade Yellow", 0x031F9B89 },
        { 5, "Star Silver", 0x03808080 },
        { 6, "Magma Red", 0x01161583 },
        { 7, "Black", 0x010E0E0E },
    } },
    { "vauxhall_vectra_32v6_jp_03", "vxhl0007", "Vauxhall Vectra 3.2 V6 `03", {
        { 1, "White", 0x019A9A9A },
        { 2, "Star Silver Metallic", 0x037C7A79 },
        { 3, "Light Silver Metallic", 0x03777C7C },
        { 4, "Moonland Gray Metallic", 0x03656467 },
        { 5, "Gray Mica", 0x03656467 },
        { 6, "Green Metallic", 0x03505D42 },
        { 7, "Black", 0x010E0E0E },
        { 8, "Dark Blue Mica", 0x031B0503 },
        { 9, "Nocturno Blue Mica", 0x03230D0B },
        { 10, "Royal Blue", 0x01461C17 },
        { 11, "Rubens Red Mica", 0x03110C25 },
        { 12, "Magma Red", 0x01152370 },
        { 13, "Nepal Yellow Mica", 0x03287E99 },
    } },
    { "vauxhall_vx220_00", "vxhl0005", "Vauxhall VX220 `00", {
        { 1, "Rabiara Red", 0x031E004A },
        { 2, "Calypso Red", 0x0111046B },
        { 3, "Mandarin", 0x03003B7C },
        { 4, "Yellow", 0x0150A8B8 },
        { 5, "British Racing Green", 0x01293424 },
        { 6, "Europa Blue", 0x03441F19 },
        { 7, "Silver", 0x03888888 },
        { 8, "Dolphin Gray", 0x03645757 },
        { 9, "Black", 0x010E0E0E },
    } },
    { "vauxhall_vx220_turbo_00", "vxhl0006", "Vauxhall VX220 Turbo `00", {
        { 1, "Calypso Red", 0x0111046B },
        { 2, "Mandarin", 0x03003B7C },
        { 3, "Brilliant Yellow", 0x0152D6F9 },
        { 4, "Le Mans Green", 0x03297326 },
        { 5, "Petrol", 0x03463307 },
        { 6, "Colmar Blue", 0x019A584B },
        { 7, "Chagall Blue", 0x037F4125 },
        { 8, "Europa Blue", 0x03441F19 },
        { 9, "Switch", 0x039CB9BD },
        { 10, "Moonland Gray", 0x03A09DA3 },
        { 11, "Silver", 0x03888888 },
        { 12, "Sapphire Black", 0x030F0F0F },
    } },
    { "altezza_rs200_98", "toyt0059", "Toyota ALTEZZA RS200 `98", {
        { 1, "Red Mica Metallic", 0x030B035E },
        { 2, "Blue Mica", 0x03582714 },
        { 3, "Dark Green Mica", 0x030D0F07 },
        { 4, "Super Bright Yellow", 0x010098A5 },
        { 5, "Super White II", 0x01A2A6A6 },
        { 6, "Silver Metallic", 0x03858986 },
        { 7, "Dark Gray Mica Metallic", 0x03393939 },
        { 8, "Black", 0x010E0E0E },
    } },
    { "altezza_as200_98", "toyt0061", "Toyota ALTEZZA AS200 `98", {
        { 1, "Super White II", 0x01A2A6A6 },
        { 2, "Silver Metallic", 0x03858986 },
        { 3, "Dark Gray Mica Metallic", 0x03393939 },
        { 4, "Black", 0x010E0E0E },
        { 5, "Red Mica Metallic", 0x030B035E },
        { 6, "Super Bright Yellow", 0x010098A5 },
        { 7, "Dark Green Mica", 0x030D0F07 },
        { 8, "Blue Mica", 0x03582714 },
    } },
    { "altezza_gita_as300_01", "toyt0060", "Toyota ALTEZZA Gita AS300 `01", {
        { 1, "Gold Metallic", 0x034A6466 },
        { 2, "Super Bright Yellow", 0x010098A5 },
        { 3, "Super Red V", 0x01171050 },
        { 4, "Dark Green Mica", 0x0318251D },
        { 5, "Dark Blue Mica", 0x031D0F0E },
        { 6, "Black", 0x010E0E0E },
        { 7, "Dark Gray Mica Metallic", 0x03393939 },
        { 8, "Silver Metallic", 0x03858986 },
        { 9, "White Pearl Crystal Shine", 0x0399A1A2 },
        { 10, "Super White II", 0x01A2A6A6 },
    } },
    { "esso_supra_01", "toyt0035", "Toyota ESSO Ultraflo Supra (JGTC) `01", {
        { 1, "", 0x01C8C8C8 },
    } },
    { "gt_one_race_99", "toyt0018", "Toyota GT-ONE Race Car (TS020, ESSO) `99", {
        { 1, "", 0x010C0087 },
        { 2, "", 0x010A0A0A },
    } },
    { "coupe_27_v6_01", "hydi0001", "Hyundai Coupe FX `01", {
        { 1, "Silver", 0x03848484 },
        { 2, "White", 0x01A6ABAB },
        { 3, "Yellow", 0x010090A3 },
        { 4, "Green", 0x031A3E0E },
        { 5, "Red", 0x01050062 },
        { 6, "Blue", 0x033A1519 },
        { 7, "Mystic Teal", 0x03231400 },
        { 8, "Black", 0x010E0E0E },
    } },
    { "mini_cooper_13i_98", "rov10001", "Mini Cooper 1.3i `98", {
        { 1, "Red / White", 0x01151582 },
        { 2, "Crimson / White", 0x01272782 },
        { 3, "Orange / White", 0x01003298 },
        { 4, "Purple / White", 0x03651140 },
        { 5, "Indigo / White", 0x03531523 },
        { 6, "Green / White", 0x01445A2B },
        { 7, "British Racing Green / White", 0x01202F10 },
        { 8, "Turquoise / White", 0x019CA728 },
        { 9, "Aqua / White", 0x0197911C },
        { 10, "Black / White", 0x01252525 },
    } },
};
// the tables' edits, in the format of vspec.cpp
inline constexpr char kHiddenTables[] = R"(
GENERIC_CAR +vauxhall_calibra_race_94 from opel_calibra_race_94 @0xE:u8=4 @0xF:u8=41 @0x10:u8=45 @0x12:u8=0
GENERIC_CAR +vauxhall_corsa_comf_14_3dr_01 from opel_corsa_comf_14_3dr_01 @0xE:u8=4 @0xF:u8=41 @0x10:u8=45
GENERIC_CAR +vauxhall_tigra_16i_99 from opel_tigra_16i_99 @0xE:u8=4 @0xF:u8=41 @0x10:u8=45
GENERIC_CAR +vauxhall_vectra_32v6_jp_03 from opel_vectra_32v6_jp_03 @0xE:u8=4 @0xF:u8=41 @0x10:u8=45
GENERIC_CAR +vauxhall_vx220_00 from opel_speedster_00 @0xE:u8=4 @0xF:u8=41 @0x10:u8=45
GENERIC_CAR +vauxhall_vx220_turbo_00 from opel_speedster_turbo_00 @0xE:u8=4 @0xF:u8=41 @0x10:u8=45
GENERIC_CAR +altezza_rs200_98 from lexus_is200_rs200_98 @0xE:u8=2 @0xF:u8=39 @0x10:u8=43
GENERIC_CAR +altezza_as200_98 from lexus_is_us_98 @0xE:u8=2 @0xF:u8=39 @0x10:u8=43
GENERIC_CAR +altezza_gita_as300_01 from lexus_is300_sc_us_01 @0xE:u8=2 @0xF:u8=39 @0x10:u8=43
GENERIC_CAR +esso_supra_01 from castrol_supra_01 @0xE:u8=2 @0xF:u8=39 @0x10:u8=43
GENERIC_CAR +gt_one_race_99 from gt_one_race_exxon_99 @0xE:u8=2 @0xF:u8=39 @0x10:u8=43
GENERIC_CAR +coupe_27_v6_01 from tiburon_gt_v6_01 @0xE:u8=9 @0xF:u8=16 @0x10:u8=16
ENGINE +en_mini_cooper_13i_98_a from en_mini_marcos_gt_70_a @0x10:u32=137 @0x14:u32=64 @0x1A:u16=62 @0x1C:u16=960 @0x1E:u16=700 @0x20:u16=790 @0x22:u16=860 @0x24:u16=910 @0x26:u16=940 @0x28:u16=955 @0x2A:u16=960 @0x2C:u16=930 @0x2E:u16=880 @0x30:u16=805 @0x32:u16=700 @0x34:u16=560 @0x36:u16=400
CHASSIS +ch_mini_cooper_13i_98_a from ch_mini_marcos_gt_70_a @0x0:u16=3075 @0x2:u16=1330 @0x4:u16=2035 @0x6:u16=720 @0x8:u16=3075 @0xA:u16=1330 @0xC:u16=720
DEFAULT_PARTS +df_pt_mini_cooper_13i_98 from df_pt_mini_marcos_gt_70 @0x28:u32=0x46823DE2 @0x58:u32=0x481B76C2
GENERIC_CAR +mini_cooper_13i_98 from mini_marcos_gt_70 @0xE:u8=4 @0xF:u8=47 @0x10:u8=51 @0x12:u8=0 @0x0:u32=0x4E3A0536 @0x8:u32=16800 @0xC:u16=1998
)";
