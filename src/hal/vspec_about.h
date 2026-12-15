#pragma once
// What Vspec says about a car on its page in the showrooms and in the garage's car view: our own words, about facts that
// are widely published. Not from Gran Turismo 5, the Gran Turismo Wiki or Spec II, whose texts are other people's
// (docs/VSPEC-PLAN.md, Car descriptions). ASCII only. A text may serve several models when every word fits them all.
struct CarAbout
{
    const char* cars; // the labels, with a space between
    const char* text;
};
inline constexpr CarAbout kAbout[] = {
    { "_2000_gt_67", "Japan was known for small, sensible cars when Toyota showed the 2000GT in Tokyo in 1965. Yamaha helped to develop it and "
        "gave its 2.0-liter straight-six a twin-cam head. Fewer than 360 were made, nearly all by hand, so few people ever saw one on the road. Many more saw the "
        "open-top version made for the James Bond film You Only Live Twice." },
    { "_300sl_coupe_54", "The doors open upward for a practical reason: the tubular frame runs so high along the sides that ordinary doors would not fit. "
        "That frame came from the 300 SL racing car that won Le Mans in 1952. The road car added fuel injection straight into the cylinders, a rarity in 1954, and was "
        "one of the fastest cars money could buy." },
    { "alpine_a110_16s_73", "A light fiberglass body on a steel backbone, with a Renault engine hung out behind the rear wheels. The little Alpine was made for "
        "twisting mountain roads, and in 1973 it won the first World Rally Championship for makers, ahead of much larger companies." },
    { "_1100_standard_type11_49", "An air-cooled flat-four behind the rear wheels, no radiator to freeze and very little to go wrong. The Beetle put much of postwar "
        "Germany on the road and then did the same around the world. The last of more than 21 million was built in Mexico in 2003." },
    { "beat_91 beat_f_92 beat_z_93", "A mid-engined roadster small enough for Japan's kei class. Where its rivals used turbochargers, the Beat gets its 63 "
        "horsepower from 656 cc by revving past 8,000 rpm. Keep the needle high and it feels far quicker than the figures say." },
    { "cappuccino_91 cappuccino_95", "Engine in front, drive to the rear and a turbocharger in between: the Cappuccino is a full-size sports car idea at kei car size. "
        "The roof comes off in panels that stow in the trunk, so it can be a coupe, a T-top, a targa or an open roadster." },
    { "charger_440_rt_70", "This is the last year of the Charger shape that arrived in 1968, with a chrome bumper that loops around the whole grille. Under the hood "
        "of the R/T sits a 440 cubic inch V8, 7.2 liters of it, with enough torque to make the rear tires the weakest part of the car." },
    { "cobra_67", "Texan racer Carroll Shelby took a light British roadster from AC and fitted an American V8. It worked so well that he did it again with Ford's "
        "7.0-liter 427. That needed a new chassis, coil springs and much wider fenders. The result has few comforts and needs a careful right foot." },
    { "corvette_convertible_54", "The first Corvettes were not the muscle cars the name brings to mind. They had a straight-six and a two-speed automatic, and only 300 were "
        "made in 1953. What was new was the body, all of it fiberglass. The V8 that made the Corvette's name arrived in 1955." },
    { "corvette_coupe_63", "The Sting Ray was a new start for the Corvette: hidden headlights, independent rear suspension and a coupe body for the first time. The "
        "bar that splits the rear window was dropped after one year because it blocked the view, and that makes the 1963 car the one collectors want." },
    { "delta_hf_integrale_evo_91", "It began as a family hatchback. With a turbocharger, four-wheel drive and ever wider fenders, the Delta took the World Rally Championship "
        "for makers six years in a row, from 1987 to 1992. The Evoluzione is the widest of the line, built so that the rally car could have more wheel travel." },
    { "stratos_73", "Most rally cars start life as road cars. The Stratos was the other way around, drawn for rallying from the first line, with a very short wheelbase and a "
        "Ferrari Dino V6 behind the seats. It won the makers' title three times running, from 1974 to 1976. About 500 were built." },
    { "elise2000_00", "Lotus built the Elise around a tub of aluminum pieces glued together, a structure light enough for two people to lift. Low weight does the rest: "
        "it needs neither a large engine nor wide tires to be quick on a winding road. It is named after a little girl, the granddaughter of the company's chairman." },
    { "elan_s1_62", "Colin Chapman's answer to every question was less weight, and the Elan shows why. A slim steel backbone carries a fiberglass body, a twin-cam "
        "four and independent suspension at every wheel. Its steering is still held up as an example, and its spirit lives on in the Mazda Miata." },
    { "miata_us_89", "By the late 1980s the small open sports car had almost died out. Mazda brought it back with an engine in front, drive to the rear, pop-up "
        "headlights and a top you can drop with one hand. None of it was new, and all of it worked every morning. No two-seat sports car has sold more." },
    { "nsx_90 acura_nsx_91", "Honda set out to build a mid-engined sports car that anyone could drive every day. It was the first car in regular production with an all-aluminum body "
        "structure. Ayrton Senna drove the prototypes and asked for more stiffness, and he got it. The VTEC V6 revs to 8,000 rpm." },
    { "nsx_r_92", "For the first Type R, Honda's engineers went through the NSX looking for weight. Sound insulation, air conditioning and the normal seats all went, and "
        "about 260 pounds went with them. The engine's moving parts were balanced to racing standards. The red badge says the rest." },
    { "r32_skyline_gtr_89 r32_skyline_gtr_91", "Sixteen years after the last one, Nissan brought the GT-R name back for a car made to win. It has a 2.6-liter twin-turbo six and "
        "four-wheel drive that sends power forward only when the rear tires need help. In Japan's touring car championship it won all 29 races it entered." },
    { "r33_skyline_gtr_95 r33_skyline_gtr_96 r33_skyline_gtr_97", "Longer and wider than the R32 before it, the R33 was steadier at high speed, and Nissan went to the Nurburgring to prove "
        "it. The company announced a lap of just under eight minutes, remarkable for a four-seat coupe in the mid-1990s. The twin-turbo RB26 engine carries over." },
    { "r34_skyline_gtr_99", "The last Skyline to be called GT-R is shorter than the R33 and stiffer too. A six-speed gearbox was new, and so was the screen on top of the "
        "dashboard, which shows boost, temperatures and more. Production ended in 2002, and the next GT-R did without the Skyline name." },
    { "kpgc10_skyline_gtr_70", "The first GT-R was a plain four-door sedan with a racing engine. This shorter coupe followed in 1970 with the same 2.0-liter six, which has twin "
        "cams and 24 valves and owes a lot to Nissan's R380 race car. Between them the two took about 50 race wins in Japan." },
    { "rx7_spiritr_a_02", "The rotary sports car's farewell. In 2002 Mazda ended the RX-7 with a run of 1,500 called Spirit R. The Type A is the one for drivers, with two light "
        "bucket seats, no rear seats and bigger brakes. The twin-turbo engine has two rotors, no pistons and about 276 horsepower." },
    { "impreza_22b_98", "Subaru had 40 years of cars and three World Rally titles in a row to celebrate, so it built the rally car for the road. The 22B has the wide "
        "fenders, the two-door body and a flat-four enlarged to 2.2 liters. Japan's 400 were sold almost at once." },
    { "lancer_evo6_tommi_gsr_00", "Tommi Makinen won the World Rally Championship four times in a row for Mitsubishi, from 1996 to 1999. This is the company's thank-you: an "
        "Evolution VI with a new front bumper, a quicker turbocharger and a ride height set for tarmac." },
    { "trueno_gt_apex_83", "While most of the Corolla family went to front-wheel drive, the AE86 coupes kept drive to the rear. A light body, a 1.6-liter twin-cam that loves "
        "to rev and a tail that slides on request made it the car a generation learned to drift in. The Trueno is the one with pop-up headlights." },
    { "levin_gt_apex_83", "The Levin is the Trueno's twin with fixed headlights. Both are AE86s: rear-wheel drive, 1.6 liters, twin cams and not much weight. It was never the "
        "fastest car on the mountain, but few teach the basics of balance as well." },
    { "quattro_82", "Before 1980, four-wheel drive was mostly for trucks and farm tracks. Audi joined it to a turbocharged five-cylinder in a coupe, and rallying was never the same again. "
        "The quattro won the makers' title in 1982 and 1984, and took Michele Mouton to the first world rally win by a woman." },
    { "gt350_r_65", "The Mustang was a good-looking coupe. Carroll Shelby made it a racing car. The G.T. 350R has a tuned 289 V8, plastic windows, a fiberglass front apron and "
        "nothing inside that a racer would not miss. Fewer than 40 were built, and they won their class in American club racing three years running." },
    { "mclaren_f1_gtr_long_97", "The McLaren F1 was drawn as a road car, yet it won Le Mans outright in 1995. To keep up with newer rivals the 1997 racer grew a longer nose and "
        "tail for more downforce. BMW's V12 still sits behind the central driving seat, and that year the car won its class at Le Mans." },
    { "ford_gt_05 ford_gt_no_stripe_05", "From 1966 to 1969 the Ford GT40 won Le Mans four times in a row. The Ford GT is a tribute to it, with the same outline drawn larger so that "
        "modern drivers fit. A supercharged 5.4-liter V8 behind the seats makes 550 horsepower. Only about 4,000 were built." },
};
