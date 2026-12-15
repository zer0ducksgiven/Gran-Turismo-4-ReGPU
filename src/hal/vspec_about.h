#pragma once
// What Vspec says about a car on its page in the showrooms and in the garage's car view: our own words, about facts that
// are widely published. The long ones go as deep as Gran Turismo 5's, which were read on the Gran Turismo Wiki for what
// they cover; none of that wording is used, nor Spec II's, as those texts are other people's (docs/VSPEC-PLAN.md, Car descriptions). ASCII only. A text may serve several models when every word fits them all.
struct CarAbout
{
    const char* cars; // the labels, with a space between
    const char* line; // scrolls along the bottom of the garage's car view
    const char* text; // the showrooms' Description window: some 1,200 characters at most
};
inline constexpr CarAbout kAbout[] = {
    { "_2000_gt_67", "Japan was known for small, sensible cars when Toyota showed the 2000GT in Tokyo in 1965. Yamaha helped to develop it and "
        "gave its 2.0-liter straight-six a twin-cam head. Fewer than 360 were made, nearly all by hand, so few people ever saw one on the road. Many more saw the "
        "open-top version made for the James Bond film You Only Live Twice.",
        "In the mid-1960s the world knew Japan for small, sensible cars. The 2000GT, first shown in Tokyo in 1965, was neither. It was a low, long-nosed coupe "
        "that could be parked next to anything from Italy or Britain without apology.\n\n"
        "Yamaha helped to develop it and built it. The company gave Toyota's 2.0-liter straight-six a twin-cam head, good for about 150 horsepower, and its "
        "experience with pianos shows in the wood of the dashboard. Below the skin is a steel backbone frame, the idea Lotus used in the Elan, with double "
        "wishbones and a disc brake at every wheel. In 1966 a 2000GT ran for three days around the Yatabe test track and came away with a set of world speed "
        "and endurance records.\n\n"
        "None of it came cheap. The car cost far more than Toyota's own Crown sedan, and it was mostly put together by hand. Production stopped in 1970 after "
        "about 350 cars. Many more people saw the two open ones that Toyota prepared for the James Bond film You Only Live Twice." },
    { "_300sl_coupe_54", "The doors open upward for a practical reason: the tubular frame runs so high along the sides that ordinary doors would not fit. "
        "That frame came from the 300 SL racing car that won Le Mans in 1952. The road car added fuel injection straight into the cylinders, a rarity in 1954, and was "
        "one of the fastest cars money could buy.",
        "The 300 SL began as a racing car. It won Le Mans and the Carrera Panamericana in 1952, and the American importer Max Hoffman was sure he could sell a "
        "road version. Mercedes listened, and showed it in New York in February 1954.\n\n"
        "The famous doors are a solution, not a decoration. The frame is a cage of thin steel tubes, light and very stiff, but it runs high along both sides "
        "where ordinary doors would go. So the doors were hinged in the roof. Getting in still means climbing over a wide sill, and the steering wheel tips out "
        "of the way to help. The windows do not roll down, which makes for warm summers.\n\n"
        "The 3.0-liter straight-six leans well over to one side to keep the hood low. It has fuel injection straight into the cylinders, a first for a "
        "four-stroke production car, and around 215 horsepower. With the right gearing it could reach about 150 mph, more than any other car on sale. Mercedes "
        "built 1,400 coupes by 1957, when an open roadster took over." },
    { "alpine_a110_16s_73", "A light fiberglass body on a steel backbone, with a Renault engine hung out behind the rear wheels. The little Alpine was made for "
        "twisting mountain roads, and in 1973 it won the first World Rally Championship for makers, ahead of much larger companies.",
        "Jean Redele sold Renaults in Dieppe and raced them in the mountains, and he named his company after the Alpine Rally. The A110 of 1962 is his "
        "best-known car: a steel backbone, a fiberglass body barely waist high, and a Renault engine hung out behind the rear wheels.\n\n"
        "Every few years the engine grew. The 1600S has a tuned 1.6-liter four from the Renault 16 family with about 138 horsepower. That does not sound like "
        "much until you read the weight, which is around 1,600 pounds. The late cars also took their rear suspension from the newer A310, with double wishbones "
        "in place of swing axles, and lost some of the old habit of biting back in the middle of a corner.\n\n"
        "On snow and narrow mountain roads, little could stay with it. Alpines won at Monte Carlo in 1971 and took the first three places there in 1973. That "
        "second year was also the first of the World Rally Championship for makers, and the small factory from Dieppe won it. Production ended in 1977, after "
        "more than 7,000 cars." },
    { "_1100_standard_type11_49", "An air-cooled flat-four behind the rear wheels, no radiator to freeze and very little to go wrong. The Beetle put much of postwar "
        "Germany on the road and then did the same around the world. The last of more than 21 million was built in Mexico in 2003.",
        "Ferdinand Porsche designed this car in the 1930s as a people's car for the German state. Ordinary Germans paid into a savings plan for one, and none "
        "of them received it. War came, and the new factory built military vehicles instead.\n\n"
        "In 1945 the plant lay in ruins under British control, and no foreign car maker wanted it. A British officer, Major Ivan Hirst, had the workers clear "
        "the rubble and start building the car for the occupation forces, who needed transport. From there it never really stopped. In 1949 the first two went "
        "to America.\n\n"
        "The recipe is simple. A 1.1-liter flat-four with 25 horsepower sits behind the rear wheels, cooled by air, so there is no radiator to leak or freeze. "
        "Torsion bars take care of the springing, and top speed and cruising speed are much the same thing, a little over 60 mph. In 1972 it passed the Ford "
        "Model T as the most-produced car in the world. The last of more than 21 million was built in Mexico in 2003." },
    { "beat_91 beat_f_92 beat_z_93", "A mid-engined roadster small enough for Japan's kei class. Where its rivals used turbochargers, the Beat gets its 63 "
        "horsepower from 656 cc by revving past 8,000 rpm. Keep the needle high and it feels far quicker than the figures say.",
        "Japan's kei cars must fit a small box: in 1991, no more than 3.3 meters long, 1.4 meters wide and 660 cc. Most makers filled it with a little "
        "hatchback. Honda filled it with a mid-engined roadster.\n\n"
        "The three-cylinder engine sits just behind the seats and drives the rear wheels through a five-speed gearbox. Rival kei sports cars leaned on "
        "turbochargers. Honda did without and gave each cylinder a throttle of its own, as on a racing engine. The result is 63 horsepower at 8,100 rpm, close "
        "to a hundred per liter, and a reason to use all of every gear.\n\n"
        "The rest of the car was taken just as seriously. It weighs 760 kg, carries a little more than half of that at the back, has struts and a disc brake at "
        "every corner, and wears larger wheels behind than in front. It is not fast in a straight line. It is a car in which an ordinary road at ordinary speed "
        "is good fun, which is harder to build. About 33,600 were made, most of them in the first years." },
    { "cappuccino_91 cappuccino_95", "Engine in front, drive to the rear and a turbocharger in between: the Cappuccino is a full-size sports car idea at kei car size. "
        "The roof comes off in panels that stow in the trunk, so it can be a coupe, a T-top, a targa or an open roadster.",
        "Three small sports cars appeared in Japan's kei class in the early 1990s. The Honda Beat and the Autozam AZ-1 put their engines in the middle. "
        "Suzuki's Cappuccino kept to the classic plan, with a long hood, the engine in front and the drive going to the rear wheels.\n\n"
        "That engine is a 657 cc three-cylinder with twin cams and a turbocharger. It makes 63 horsepower, the most that Japan's makers allowed themselves in "
        "this class, and has to move only about 700 kg. The weight is split almost evenly between front and rear, and there is a disc brake at every wheel. The "
        "version from 1995 has a lighter all-aluminum engine.\n\n"
        "The roof is the clever part. It comes apart in three pieces that stow in the trunk. Take out two and it is a T-top, take out all three and it is a "
        "targa. Then the rear window and its frame fold down behind the seats, and it is a full roadster. Suzuki built more than 26,000 before the last one in "
        "the late 1990s." },
    { "charger_440_rt_70", "This is the last year of the Charger shape that arrived in 1968, with a chrome bumper that loops around the whole grille. Under the hood "
        "of the R/T sits a 440 cubic inch V8, 7.2 liters of it, with enough torque to make the rear tires the weakest part of the car.",
        "Dodge needed an answer to the fast, good-looking coupes of the mid-1960s, and the first Charger, a big fastback, was only half of one. The second, for "
        "1968, got it right: a narrow waist, a grille like a dark slot with the headlights hidden in it, and a rear window set between two long buttresses. For "
        "1970 the front bumper became a chrome loop around the whole face.\n\n"
        "R/T stands for Road/Track. It brought stiffer suspension, bigger brakes and the 440 Magnum, a 7.2-liter V8 with 375 horsepower by the generous way of "
        "counting of the time. Buyers could ask for three two-barrel carburetors, the Six Pack, or go all the way to the costly 426 Hemi. Few did. The ordinary "
        "440 had all the torque that the tires of the day could use, and then some.\n\n"
        "The same body went racing on the big ovals. There the rear window and grille upset the air, so Dodge built the Charger Daytona of 1969 with a pointed "
        "nose and a towering wing. In 1970 one became the first stock car to lap a closed course at over 200 mph." },
    { "cobra_67", "Texan racer Carroll Shelby took a light British roadster from AC and fitted an American V8. It worked so well that he did it again with Ford's "
        "7.0-liter 427. That needed a new chassis, coil springs and much wider fenders. The result has few comforts and needs a careful right foot.",
        "Carroll Shelby had won Le Mans as a driver when a bad heart ended his racing. In 1961 he heard that AC Cars in England was losing the engine supplier "
        "for its light roadster. He found a small V8 at Ford, put the two together, and the Cobra was born.\n\n"
        "It was quick enough to worry Ferrari, but rivals did not stand still. Shelby's reply was Ford's 427, a 7.0-liter engine from stock car racing. An "
        "early test with a big engine in the old frame showed that the car could not cope. So the chassis was drawn again with thicker tubes, the transverse "
        "leaf springs gave way to coils, and the body swelled over much wider tires.\n\n"
        "The new car was ready too late to be approved for the 1965 world championship, and some of the racers became street cars, the S/C. As a road car it "
        "has few comforts and no manners to speak of. It weighs no more than a small sedan and has well over 400 horsepower. Roughly 300 of the big-block cars "
        "were built by 1967. Copies of it outnumber them many times over." },
    { "corvette_convertible_54", "The first Corvettes were not the muscle cars the name brings to mind. They had a straight-six and a two-speed automatic, and only 300 were "
        "made in 1953. What was new was the body, all of it fiberglass. The V8 that made the Corvette's name arrived in 1955.",
        "American soldiers came home from Europe with a taste for small sports cars, and nearly all the ones they could buy were foreign. Harley Earl, head of "
        "design at General Motors, thought his company should build one. His car was a star of the Motorama show in New York in January 1953, and by June it "
        "was in production.\n\n"
        "To save time the body was made of fiberglass, a new material for a car built in any number. Under it was a short chassis made mostly from ordinary "
        "Chevrolet parts. The engine was a 3.9-liter straight-six, tuned to 150 horsepower and named Blue Flame, with a two-speed automatic behind it. The "
        "first year's 300 cars were built largely by hand, all of them white with a red interior.\n\n"
        "For 1954 production moved to St. Louis, new colors arrived and more than 3,600 were made. Many of them waited a long time for a buyer. It was too slow "
        "for the sports car crowd and too bare for everyone else, and the Corvette came close to being canceled. A V8 in 1955 and an engineer named Zora "
        "Arkus-Duntov turned it around." },
    { "corvette_coupe_63", "The Sting Ray was a new start for the Corvette: hidden headlights, independent rear suspension and a coupe body for the first time. The "
        "bar that splits the rear window was dropped after one year because it blocked the view, and that makes the 1963 car the one collectors want.",
        "The shape came from a racing car. Bill Mitchell, the new head of design at General Motors, had his own Stingray racer in 1959, and Larry Shinoda "
        "turned its sharp-edged body into a road car. For 1963 the Corvette was new almost from end to end, and for the first time there was a coupe.\n\n"
        "Zora Arkus-Duntov saw to what was underneath. The wheelbase lost four inches and more of the weight moved to the rear. The solid back axle was "
        "replaced with independent suspension, sprung by a single leaf that lies across the car. Headlights that turn out of sight keep the nose clean. The "
        "engine is a 327 cubic inch V8, 5.4 liters, from 250 horsepower up to 360 with fuel injection.\n\n"
        "The spine that runs down the roof and through the rear window was Mitchell's favorite detail. Duntov hated it, because it stood right in the middle of "
        "the mirror. It was gone in 1964. So the split window marks a single year, some 10,600 coupes, and what was once a nuisance is now the reason people "
        "pay more for this one." },
    { "delta_hf_integrale_evo_91", "It began as a family hatchback. With a turbocharger, four-wheel drive and ever wider fenders, the Delta took the World Rally Championship "
        "for makers six years in a row, from 1987 to 1992. The Evoluzione is the widest of the line, built so that the rally car could have more wheel travel.",
        "The Delta of 1979 was a neat family hatchback drawn by Giorgetto Giugiaro. Nothing about it suggested rallying. Then the very fast Group B cars were "
        "banned after the accidents of 1986, and the world championship passed to cars based on ordinary production models. Lancia had just given the Delta a "
        "turbocharged 2.0-liter engine and four-wheel drive. It was the right car at the right moment.\n\n"
        "It won the makers' title in 1987 and did not let go of it until after 1992, six in a row. Juha Kankkunen and Miki Biasion became world champions in "
        "it. Rivals caught up, Toyota most of all, so Lancia kept changing the road car to suit the rally team: more valves, more power, and more of the drive "
        "sent to the rear wheels.\n\n"
        "The Evoluzione of 1991 is where that led. The track is wider, and the fenders are swollen to cover it. The hood is full of vents, there is an "
        "adjustable wing over the rear window, and the engine makes about 207 horsepower. The shape is still a family hatchback's, if you squint." },
    { "stratos_73", "Most rally cars start life as road cars. The Stratos was the other way around, drawn for rallying from the first line, with a very short wheelbase and a "
        "Ferrari Dino V6 behind the seats. It won the makers' title three times running, from 1974 to 1976. About 500 were built.",
        "In 1970 Bertone showed a wedge-shaped car so low that the driver got in through the windshield. It was only a show car, but it caught the eye of "
        "Lancia, whose rally team needed something to follow the aging Fulvia. The Stratos that came out of it was one of the first cars designed from the "
        "start to win rallies.\n\n"
        "Marcello Gandini drew the body. The cabin is a strong steel center section, and the fiberglass nose and tail lift up whole, so that mechanics can "
        "reach everything at the side of a road. The wheelbase is a mere 2.18 meters. That makes the car turn in an instant, and it turns just as fast when you "
        "did not mean it to. Behind the seats sits the 2.4-liter V6 of the Ferrari Dino, with about 190 horsepower for roughly a ton of car.\n\n"
        "It won the makers' championship in 1974, 1975 and 1976, and private teams were still winning with it years later. The rules asked for 500 road cars, "
        "and historians still argue over whether Lancia built quite that many. Look inside the doors: the deep bins are there to hold a helmet." },
    { "elise2000_00", "Lotus built the Elise around a tub of aluminum pieces glued together, a structure light enough for two people to lift. Low weight does the rest: "
        "it needs neither a large engine nor wide tires to be quick on a winding road. It is named after a little girl, the granddaughter of the company's chairman.",
        "Lotus was short of money in the mid-1990s and could not afford a complicated car. That suited the company well. The Elise of 1996 went back to the "
        "thinking of Colin Chapman, its founder, who held that a car should have nothing it can do without.\n\n"
        "Its secret is the tub. Sections of aluminum are pressed out like window frames and glued together with epoxy, and the result weighs about 68 kg. A "
        "fiberglass body goes on top, and a 1.8-liter engine from Rover sits behind the seats. The first cars weighed around 725 kg, so 118 horsepower was "
        "enough to embarrass much bigger machines, and the steering needs no power assistance.\n\n"
        "The second series arrived in 2000 with sharper styling, a lower sill to climb over and revised suspension. General Motors shared in the work, and its "
        "Opel Speedster uses a version of the same chassis. Later models took engines from Toyota, and one of those finally brought the car to America. The "
        "name came from Elisa, the granddaughter of Romano Artioli, who ran the company when the first car was made." },
    { "elan_s1_62", "Colin Chapman's answer to every question was less weight, and the Elan shows why. A slim steel backbone carries a fiberglass body, a twin-cam "
        "four and independent suspension at every wheel. Its steering is still held up as an example, and its spirit lives on in the Mazda Miata.",
        "Lotus had made a beautiful coupe, the Elite, with a body and frame all of fiberglass. It was costly to build and lost money on every sale. For its "
        "next car Lotus wanted an open two-seater that would pay its way, and a fiberglass shell without a roof is not easily made stiff enough to carry "
        "itself.\n\n"
        "The answer was folded sheet steel. The backbone runs down the middle of the car and forks at the front to hold the engine. It carries all the loads, "
        "and the body just rides on top. Power comes from a Ford four with a twin-cam head designed for Lotus, about 105 horsepower in a car of around 1,400 "
        "pounds, and each wheel has its own suspension and disc brake.\n\n"
        "The way it steers became the standard by which others were judged. Gordon Murray, who designed the McLaren F1, has said that he was sorry not to have "
        "matched the steering of the Elan. Mazda's engineers studied one before they built the Miata. The pop-up headlights are raised by vacuum from the "
        "engine, and on an old one they may wink at you." },
    { "miata_us_89", "By the late 1980s the small open sports car had almost died out. Mazda brought it back with an engine in front, drive to the rear, pop-up "
        "headlights and a top you can drop with one hand. None of it was new, and all of it worked every morning. No two-seat sports car has sold more.",
        "In the 1960s Britain and Italy filled the roads with small open two-seaters. By the 1980s safety rules, rust and neglect had finished nearly all of "
        "them. An American journalist named Bob Hall told Mazda that someone should build one again. Mazda later hired him, and the idea went with him to "
        "California.\n\n"
        "The team there argued for the old layout: engine in front, drive to the rear, two seats and a simple folding top. The engineers in Hiroshima had a "
        "phrase for what they were after, the rider and the horse as one. They saved weight everywhere and tied the gearbox to the differential with an "
        "aluminum frame, so that the car answers the throttle without a moment's slack.\n\n"
        "The engine is a 1.6-liter twin-cam four with 116 horsepower for a little over 2,100 pounds. That was never the point. The point was the short gear "
        "lever, the light steering and the sky. It went on sale in 1989 and buyers stood in line for it. Other makers soon built roadsters of their own, but "
        "none has sold as many. Mazda passed a million in 2016." },
    { "nsx_90 acura_nsx_91", "Honda set out to build a mid-engined sports car that anyone could drive every day. It was the first car in regular production with an all-aluminum body "
        "structure. Ayrton Senna drove the prototypes and asked for more stiffness, and he got it. The VTEC V6 revs to 8,000 rpm.",
        "Exotic cars of the 1980s came with conditions. They were hot, hard to see out of, heavy to drive and often in the workshop. Honda, then winning nearly "
        "everything in Formula 1, asked why a mid-engined sports car should be any of those things.\n\n"
        "The answer took years of work. The NSX was the first car in regular production with a body structure made all of aluminum, which saved about 140 kg "
        "over steel. The cabin sits well forward under a low roofline, said to be inspired by the canopy of an F-16 fighter, and the view out is superb. The "
        "3.0-liter V6 has titanium connecting rods and VTEC, Honda's system of changing the valve timing at high revs. It makes about 270 horsepower and runs "
        "to 8,000 rpm.\n\n"
        "Ayrton Senna tried a prototype at Suzuka and told the engineers that it felt a little fragile. They took it to the Nurburgring and made it half as "
        "stiff again. The finished car could run with a Ferrari 348 and was as easy to live with as an Accord. The makers of exotic cars took note." },
    { "nsx_r_92", "For the first Type R, Honda's engineers went through the NSX looking for weight. Sound insulation, air conditioning and the normal seats all went, and "
        "about 260 pounds went with them. The engine's moving parts were balanced to racing standards. The red badge says the rest.",
        "The NSX was praised for being easy to live with. A group of Honda's engineers wondered what would happen if that were not the goal. The Type R, sold "
        "only in Japan from November 1992, was their answer, and the first Honda to carry the red badge.\n\n"
        "The work began with a pair of scales. Out went the sound insulation, the air conditioning, the stereo and the spare wheel. Light racing seats from "
        "Recaro replaced the leather ones, lighter forged wheels went on, and even the gear knob was made of titanium. Altogether the car lost about 120 kg. "
        "The engine is rated the same as before, but its moving parts were balanced with the care of a race shop, and it picks up revs faster.\n\n"
        "The body was braced, and the springs and dampers were made much firmer. It is loud and it is stiff. On a circuit it is another car altogether. Fewer "
        "than 500 were made by 1995, and the idea went on to the Integra and the Civic." },
    { "r32_skyline_gtr_89 r32_skyline_gtr_91", "Sixteen years after the last one, Nissan brought the GT-R name back for a car made to win. It has a 2.6-liter twin-turbo six and "
        "four-wheel drive that sends power forward only when the rear tires need help. In Japan's touring car championship it won all 29 races it entered.",
        "Nissan had not used the letters GT-R since 1973. They came back in 1989 on a car with one purpose, to win touring car races under the Group A rules. "
        "Everything about it follows from that, including the odd engine size of 2.6 liters, chosen to put a turbocharged car in the class where Nissan wanted "
        "it.\n\n"
        "The RB26 is a straight-six with two turbochargers and a throttle for each cylinder. Nissan quoted 276 horsepower, the limit that Japan's makers had "
        "agreed on, and few believed it. The drive goes to the rear wheels until they begin to slip. Then a computer closes a clutch and passes some of the "
        "torque forward, within a fraction of a second. All four wheels steer. A driver of modest skill could suddenly be very fast.\n\n"
        "On the track there was no contest. In Japan's championship the GT-R entered 29 races in four seasons and won them all. It won the 24 hours of Spa and "
        "twice at Bathurst, where the crowd booed. Australian writers borrowed a name for it from a film monster: Godzilla. The name stuck." },
    { "r33_skyline_gtr_95 r33_skyline_gtr_96 r33_skyline_gtr_97", "Longer and wider than the R32 before it, the R33 was steadier at high speed, and Nissan went to the Nurburgring to prove "
        "it. The company announced a lap of just under eight minutes, remarkable for a four-seat coupe in the mid-1990s. The twin-turbo RB26 engine carries over.",
        "Following the R32 was a thankless job. The new Skyline was a roomier car, so the GT-R of 1995 grew too. It is longer, wider and about 100 kg heavier, "
        "and many fans made up their minds before they had driven it.\n\n"
        "They might have looked at the stopwatch. The longer wheelbase made the car calm at speeds where the old one was nervous. The body was stiffer, the "
        "battery moved to the trunk for balance, and the four-wheel drive became quicker to react. The V-spec model adds a rear differential that shares out "
        "the torque from one side to the other. The twin-turbo RB26 carried on, still officially at 276 horsepower but with more torque.\n\n"
        "Nissan took it to the Nurburgring and announced a lap of 7 minutes 59 seconds, some 21 seconds better than the R32. Hardly any road car had gone under "
        "eight minutes there, and this one had room for four and a trunk. The company also built a GT-R LM for Le Mans, where it finished tenth overall in "
        "1995. Time has been kind to the R33." },
    { "r34_skyline_gtr_99", "The last Skyline to be called GT-R is shorter than the R33 and stiffer too. A six-speed gearbox was new, and so was the screen on top of the "
        "dashboard, which shows boost, temperatures and more. Production ended in 2002, and the next GT-R did without the Skyline name.",
        "The complaints about the size of the R33 had been heard. For the R34 the engineers took the body in again, with a shorter nose and wheelbase, and "
        "spent their effort on stiffness and on the air flowing under and over the car. It looks as if it was cut from a block.\n\n"
        "The RB26 engine had its third and last outing in a Skyline, with new turbochargers and better response. A six-speed gearbox from Getrag took the place "
        "of the old five-speed. The V-spec has panels under the body and a carbon fiber diffuser at the back, rare things on a road car in 1999. On top of the "
        "dashboard is a screen that shows boost, oil temperature, how much torque goes to the front wheels and more.\n\n"
        "A little under 12,000 were built before the summer of 2002, when new emission rules ended the RB26. The next GT-R arrived in 2007 as a model of its "
        "own. This is the last one with Skyline in its name." },
    { "kpgc10_skyline_gtr_70", "The first GT-R was a plain four-door sedan with a racing engine. This shorter coupe followed in 1970 with the same 2.0-liter six, which has twin "
        "cams and 24 valves and owes a lot to Nissan's R380 race car. Between them the two took about 50 race wins in Japan.",
        "In 1966 Nissan merged with Prince, a smaller company with brilliant engineers. They brought the Skyline with them, and also the R380, a racing car "
        "that had beaten Porsche at Fuji. In 1969 the two came together. A close relative of the R380's engine went into the plain Skyline sedan, and the GT-R "
        "was born.\n\n"
        "The engine, called S20, was far ahead of its time. It is a 2.0-liter straight-six with two camshafts, four valves for every cylinder and three "
        "twin-choke carburetors, and it makes about 160 horsepower at 7,000 rpm. It needed an expert to keep it in tune, and few owners ever heard it at its "
        "best. The coupe came in 1970, 70 mm shorter between the wheels and lighter. Look at the rear fenders, where the neat crease of the normal car is cut "
        "away and wider arches are simply bolted on.\n\n"
        "It did its talking on Sundays. In less than three years the GT-R collected about 50 wins in Japan, most of them in an unbroken run, with drivers such "
        "as Kunimitsu Takahashi and Motoharu Kurosawa. Every GT-R since has had that to live up to." },
    { "rx7_spiritr_a_02", "The rotary sports car's farewell. In 2002 Mazda ended the RX-7 with a run of 1,500 called Spirit R. The Type A is the one for drivers, with two light "
        "bucket seats, no rear seats and bigger brakes. The twin-turbo engine has two rotors, no pistons and about 276 horsepower.",
        "A rotary engine has no pistons. A three-sided rotor turns inside a chamber and does the work of intake, compression, power and exhaust as it goes "
        "around. It is small, smooth and happy to rev. Many companies bought the rights to it. Mazda was the one that made it last, and won Le Mans with it in "
        "1991.\n\n"
        "That year the third RX-7 appeared, known by its code FD. The twin-rotor engine is so compact that it sits low and behind the front axle, which gives "
        "almost perfect balance. Two turbochargers work one after the other, the first for low revs and the second to join in later. The body has hardly a "
        "straight line on it, and the whole car weighs about 1,300 kg.\n\n"
        "Sales in most other countries ended in the 1990s, but Japan kept refining it. When stricter emission rules came for it in 2002, Mazda said goodbye "
        "with 1,500 cars called Spirit R. The Type A is the purest, with two Recaro seats, no rear seats, larger drilled brakes, special dampers and 276 "
        "horsepower. The buyers knew just what they were getting: the last." },
    { "impreza_22b_98", "Subaru had 40 years of cars and three World Rally titles in a row to celebrate, so it built the rally car for the road. The 22B has the wide "
        "fenders, the two-door body and a flat-four enlarged to 2.2 liters. Japan's 400 were sold almost at once.",
        "By the end of 1997 Subaru had won three makers' titles in the World Rally Championship in a row, and 1998 was the company's 40th birthday. The rally "
        "car of the day had wide hips, two doors and a big wing. Fans asked if they could have one. The 22B was the answer.\n\n"
        "It starts as a two-door Impreza, but its fenders make it 80 mm wider, after Peter Stevens's design for the rally car. The flat-four was bored out to "
        "2.2 liters. It is still rated at 276 horsepower, but the extra torque arrives early. Bilstein dampers, a twin-plate clutch and a center differential "
        "that the driver can adjust complete the list. The paint is the team's blue, and the wheels are gold.\n\n"
        "Japan received 400, and they were gone almost at once. A few dozen more were made for Britain and Australia. As for the name, 22 stands for the size "
        "of the engine. And in the base-16 numbers that computer people use, 22B is 555, the sponsor on the side of the rally cars. Subaru has never quite said "
        "whether that was an accident." },
    { "lancer_evo6_tommi_gsr_00", "Tommi Makinen won the World Rally Championship four times in a row for Mitsubishi, from 1996 to 1999. This is the company's thank-you: an "
        "Evolution VI with a new front bumper, a quicker turbocharger and a ride height set for tarmac.",
        "Tommi Makinen grew up on a farm in Finland and was a champion at plowing before he was one at rallying. Between 1996 and 1999 he won four world titles "
        "in a row for Mitsubishi, something no rally driver had done before. The company thanked him by putting his name on the last of the sixth Evolution.\n\n"
        "This is more than a set of stickers. The front bumper is a new design with a cleaner flow of air. The turbocharger has a titanium turbine that spins "
        "up sooner, so there is less waiting. The suspension sits 10 mm lower and has been set up for tarmac, with a brace across the front struts and quicker "
        "steering. Power stays at the agreed 276 horsepower from a 2.0-liter four, sent to all four wheels, with a rear differential that can push more torque "
        "to one side in a corner.\n\n"
        "White wheels and Recaro seats are part of the package, and buyers could order the stripes of the rally car too. It was also a farewell. The Evolution "
        "VII that followed was based on a larger Lancer, and for many people this one is still the best of them." },
    { "trueno_gt_apex_83", "While most of the Corolla family went to front-wheel drive, the AE86 coupes kept drive to the rear. A light body, a 1.6-liter twin-cam that loves "
        "to rev and a tail that slides on request made it the car a generation learned to drift in. The Trueno is the one with pop-up headlights.",
        "In 1983 the Corolla went over to front-wheel drive, like almost every other small car. For the coupes Toyota used much of the old underpinnings and "
        "left the drive at the rear. It was the simple way to do it, and it made the car immortal.\n\n"
        "The model code is AE86. Its engine, the 4A-GE, is a 1.6-liter four with two camshafts and 16 valves. It is rated at 128 horsepower and loves to rev. "
        "The car weighs about 940 kg. There is nothing exotic below, just struts at the front and a solid axle at the back. But it tells the driver exactly "
        "what it is doing, and it will hold a slide for as long as you like.\n\n"
        "One of those drivers was Keiichi Tsuchiya, who practiced on mountain roads at night and later became known as the Drift King. He made sliding an art "
        "and the AE86 its instrument. A comic about a tofu delivery boy in a black and white Trueno did the rest in the 1990s. The Trueno has the pop-up "
        "headlights, and its twin, the Levin, has fixed ones. Both were cheap used cars for years. They are not any more." },
    { "levin_gt_apex_83", "The Levin is the Trueno's twin with fixed headlights. Both are AE86s: rear-wheel drive, 1.6 liters, twin cams and not much weight. It was never the "
        "fastest car on the mountain, but few teach the basics of balance as well.",
        "Toyota sold the same small coupe through two chains of dealers in Japan and gave it two faces. The Sprinter Trueno has pop-up headlights. The Corolla "
        "Levin has fixed ones and a plainer look that many racers preferred. The name is an old English word for lightning.\n\n"
        "Under the hood the two are the same. The 4A-GE is a 1.6-liter twin-cam four with 16 valves and 128 horsepower. It had been designed with help from "
        "Yamaha and was modern in every way. The chassis was not. It kept the drive to the rear wheels and a solid axle on coil springs, at a time when the "
        "ordinary Corolla had gone to front-wheel drive.\n\n"
        "That mix proved ideal. The car is light, at about 940 kg, the engine asks to be worked, and the tail follows the driver's right foot. It raced and "
        "rallied all over the world, beat far larger cars to a European touring car title for Toyota, and became the school in which a generation of Japanese "
        "drivers learned to slide. It was never the fastest car on the mountain. It was the one that taught you the most on the way down." },
    { "quattro_82", "Before 1980, four-wheel drive was mostly for trucks and farm tracks. Audi joined it to a turbocharged five-cylinder in a coupe, and rallying was never the same again. "
        "The quattro won the makers' title in 1982 and 1984, and took Michele Mouton to the first world rally win by a woman.",
        "In the winter of 1977 an Audi engineer named Jorg Bensinger was testing in the snow of Finland. He noticed that a humble military vehicle, the "
        "Volkswagen Iltis, walked away from much more powerful cars. It had four-wheel drive. Why not, he asked, put that in a fast road car?\n\n"
        "Until then such systems were heavy and meant for farm tracks, with a few rare exceptions such as the Jensen FF. Audi's trick was a hollow shaft inside "
        "the gearbox. Through it the drive could go forward and back without a separate transfer case, and the result was light enough for a coupe. The quattro "
        "was shown in Geneva in 1980 with a turbocharged 2.1-liter five-cylinder engine, 200 horsepower and a sound like nothing else.\n\n"
        "Rallying changed within a few seasons. On gravel and snow the Audi could put down power that others could only turn into noise. It won the makers' "
        "title in 1982 and 1984, and Hannu Mikkola and Stig Blomqvist became world champions. In 1981 Michele Mouton drove one to the first win by a woman in a "
        "world championship rally. Soon no one could win without driving all four wheels." },
    { "gt350_r_65", "The Mustang was a good-looking coupe. Carroll Shelby made it a racing car. The G.T. 350R has a tuned 289 V8, plastic windows, a fiberglass front apron and "
        "nothing inside that a racer would not miss. Fewer than 40 were built, and they won their class in American club racing three years running.",
        "The Mustang was the car of 1964. It sold by the hundreds of thousands, but people who knew sports cars did not take it seriously. Ford asked Carroll "
        "Shelby to change their minds. The way to do it was to beat the Corvettes in the production classes of the Sports Car Club of America.\n\n"
        "The rules asked for a hundred cars, so Shelby's small team in California took plain white fastbacks, threw out the rear seats and reworked the "
        "suspension. The name is said to come from the number of paces between two of the workshops. Most were sold for the street. The R model was for racers "
        "only.\n\n"
        "It has a 289 cubic inch V8, 4.7 liters, taken apart and rebuilt by hand, with around 350 horsepower. There is a fiberglass apron at the front with a "
        "large opening for air, plastic in place of the side glass, a bigger fuel tank and a cabin with almost nothing left in it. Ken Miles drove one in its "
        "first race in February 1965 and won, after a jump that put all four wheels in the air. Some 35 were built, and the model took its national class title "
        "three years running." },
    { "mclaren_f1_gtr_long_97", "The McLaren F1 was drawn as a road car, yet it won Le Mans outright in 1995. To keep up with newer rivals the 1997 racer grew a longer nose and "
        "tail for more downforce. BMW's V12 still sits behind the central driving seat, and that year the car won its class at Le Mans.",
        "Gordon Murray never meant the McLaren F1 to race. He wanted the best road car ever made, with the driver in the middle, a body of carbon fiber and a "
        "6.1-liter V12 that BMW built specially for it. But customers with ideas of their own asked for a racing version, and in 1995, at its first attempt, "
        "the F1 GTR won Le Mans outright.\n\n"
        "Then Porsche and Mercedes arrived with cars that were racers first and road cars mostly on paper. McLaren had to answer. For 1997 the GTR was given a "
        "much longer nose and tail, wider fenders and a bigger wing, all to press it harder onto the road. It lost weight, and the engine was brought down to "
        "6.0 liters. A sequential gearbox replaced the old one. People soon called it the long tail.\n\n"
        "It was nearly enough. The cars fought Mercedes all year in the FIA GT Championship and won five of the eleven races. At Le Mans one came home second "
        "overall and first in its class. Ten were built, and a few road cars with the same body so that it could be approved. It was one of the last times that "
        "a car born for the road ran so close to the front." },
    { "ford_gt_05 ford_gt_no_stripe_05", "From 1966 to 1969 the Ford GT40 won Le Mans four times in a row. The Ford GT is a tribute to it, with the same outline drawn larger so that "
        "modern drivers fit. A supercharged 5.4-liter V8 behind the seats makes 550 horsepower. Only about 4,000 were built.",
        "In the early 1960s Henry Ford II tried to buy Ferrari. Enzo Ferrari walked away at the last moment, and Ford decided to beat him at Le Mans instead. "
        "It took three years and a great deal of money. In 1966 the GT40 came home first, second and third, and it went on to win the next three years as well.\n\n"
        "For the company's hundredth birthday in 2003 Ford brought the shape back. Camilo Pardo's design looks like the old car until the two stand side by "
        "side. The GT40 was named after its height of 40 inches. This one is almost four inches taller, and longer and wider too, so that people of normal size "
        "can sit in it. Even the doors that cut into the roof are there.\n\n"
        "Nothing under the skin is old. The frame is made of aluminum sections, some of them formed by liquid under pressure. The 5.4-liter V8 behind the seats "
        "has a supercharger and makes 550 horsepower, which goes to the rear wheels through a six-speed manual gearbox with no traction control to tidy up "
        "after the driver. It will pass 200 mph. Ford built just over 4,000 in two model years." },
};
