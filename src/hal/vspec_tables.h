#pragma once
// Vspec's own changes to GT4's tables (the format: vspec.cpp). Our numbers, from the plan (docs/VSPEC-PLAN.md), not
// another mod's data.
inline constexpr char kVspecTables[] = R"(
# "1000 Miles!": a third of the distance (GT4: 25, 25, 95, 99 and 35 laps)
RACE eur1000mile_0400 laps=8
RACE eur1000mile_0401 laps=8
RACE eur1000mile_0402 laps=32
RACE eur1000mile_0403 laps=33
RACE eur1000mile_0404 laps=12
# Formula GT championship: fifteen races of some 300 km are 4,600 km, next to the endurance races; a third of it (GT4: 60, 127, 74, 77, 62, 23, 78, 113, 76, 85, 64, 15, 64, 67, 53 laps)
RACE ex_formula_1500 laps=20
RACE ex_formula_1501 laps=20
RACE ex_formula_1502 laps=42
RACE ex_formula_1503 laps=25
RACE ex_formula_1504 laps=26
RACE ex_formula_1505 laps=21
RACE ex_formula_1506 laps=8
RACE ex_formula_1507 laps=26
RACE ex_formula_1508 laps=38
RACE ex_formula_1509 laps=25
RACE ex_formula_1510 laps=28
RACE ex_formula_1511 laps=21
RACE ex_formula_1512 laps=5
RACE ex_formula_1513 laps=21
RACE ex_formula_1514 laps=22
RACE ex_formula_1515 laps=18
)";
