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
    { "falcon_xr8_race_00",
        "A 5.0-liter Ford V8 in a Falcon sedan, built to fight Holden on Australia's touring car stage. The 2000 XR8 raced in the V8 Supercars, where two makes "
        "and one rulebook kept every race close.",
        "In Australia at the turn of the century, V8 Supercar racing was the touring car show everyone watched. Two sedans fought for the crowd, the Holden "
        "Commodore and the Ford Falcon, and Holden had been winning most of the arguments. Ford of Australia built its race car on the big AU Falcon sedan, "
        "aimed squarely at the Commodore.\n\n"
        "The rules did much of the engineering. Both makes ran a 5.0-liter V8 and rear drive, under a rulebook meant to keep the two close, so no one could "
        "simply out-build the other. Power was somewhere near 600 horsepower. What separated winners was setup, tires and pit stops, plus a lot of nerve.\n\n"
        "The race that mattered most was Bathurst, the long Mount Panorama event that every team in Australia wants most. Holden had the upper hand in those "
        "years, and the Falcon's job was to wear that down. Ford fans took the defeats the way fans of any underdog do, by coming back the next year." },
    { "ac_427_sc_66",
        "The Cobra with the big Ford 427 under the hood. Shelby's S/C was a street-legal version of a race car, with more than 400 horsepower pushing a car "
        "about as heavy as a small sedan.",
        "In 1961 Carroll Shelby, a Texan who had won Le Mans as a driver, heard that AC Cars of England was about to lose the engine for its light roadster. He "
        "talked Ford into supplying a new small-block V8, and the Cobra followed. It was fast, and soon it was fast enough to be chased by Ferrari.\n\n"
        "Then Shelby needed more. Ford's 427 was a 7.0-liter engine from stock car racing, and the original frame could not take it. The chassis was redrawn "
        "with larger tubes, coil springs replaced the old transverse leaf springs, and the body bulged out over wide tires. It looked, fairly, like a car with "
        "a grudge.\n\n"
        "The racing version missed the 1965 homologation deadline, and several cars went to private owners as S/C models, short for Semi-Competition. They have "
        "little in the way of comfort, and the driver is expected to supply the manners. A few hundred big-block cars were built, and the copies made since "
        "then outnumber them many times over." },
    { "amemiya_aspara_rx7_04",
        "A rotary race car for Japan's GT300 class, run by the tuner who knows the Wankel best. In 2004 RE Amemiya rebuilt its RX-7 around a new chassis and a "
        "three-rotor engine, and fought for the title.",
        "RE Amemiya is a Japanese shop that has spent decades on Mazda's rotary engines. It entered a heavily modified FD3S RX-7 in the JGTC in 1995, in the "
        "lower GT300 class where small teams could race against factory-backed ones. The company kept coming back, and it often beat bigger names.\n\n"
        "For 2004 the car was rebuilt as a purpose-made racing machine with a new body and a shorter wheelbase, and the body sat lower. The usual two-rotor 13B "
        "gave way to the three-rotor 20B. The series forced all engines to breathe through an intake restrictor, and a rotary hates that, since it has little "
        "torque down low. So the engine was tuned to pull in the middle of the rev range instead of just at the top.\n\n"
        "The car won pole position in the second round of 2004 and stayed in the title fight until the last race, finishing second in the standings. Success "
        "brought weight penalties, which slowed it down, but nobody doubted the speed." },
    { "_190e_evo2_dtm_92",
        "A small Mercedes sedan turned into a touring car. The 190 E 2.5-16 Evolution II was built so that Mercedes could race in the DTM, the German series "
        "where road-car shapes fought with racing hardware.",
        "Mercedes had to sell road cars to be allowed to race. The 190 E was the smallest Mercedes sedan, and a 2.5-liter sixteen-valve version was developed "
        "with Cosworth for competition. Evolution models followed, each a limited road car built so that the racing version could use a new part.\n\n"
        "The Evolution II is the last of them and the most extreme. It has a wide body kit with a big adjustable wing, which was a lot for a car with a "
        "three-pointed star on the hood. The racing engine was a high-revving four of around 2.5 liters, delivering more than 360 horsepower to the rear "
        "wheels. The cars were light and the grip was high.\n\n"
        "In 1992 AMG ran it for Mercedes-Benz against BMW and Audi in some of the closest touring car racing ever seen. Klaus Ludwig took the drivers' title "
        "that year." },
    { "clk_gtr_race_98",
        "A Mercedes that began as a sports car and ended as a rule-bending monster. The CLK-GTR was built to race in the FIA GT championship in 1997 and 1998, "
        "with a body that wore the CLK name and little else of the road car.",
        "It came together fast. Mercedes wanted to enter the new GT series, and AMG built a carbon-fiber monocoque with a long, low body and a V12. The engine "
        "was a 6.0-liter, over 600 horsepower, and it was set in the middle of the car, behind the driver. Under the CLK shape was a pure prototype with two "
        "seats. Few spectators minded the disguise.\n\n"
        "Porsche's 911 GT1 and the McLaren F1 GTR were already racing, so Mercedes had to catch up fast. Rules required a road version, so a handful of CLK-GTR "
        "road cars were made to qualify the type. Le Mans itself was harder: the big GT cars were fast but fragile there, and Mercedes did not win the 24 Hours "
        "with this generation.\n\n"
        "In 1997 the CLK-GTR won the FIA GT championship for Mercedes. For 1998 the car was developed again as the CLK LM, with a V8, and Mercedes won the "
        "title once more." },
    { "amuse_carbonr_04",
        "A Nissan Skyline GT-R that traded its all-wheel drive for a diet. Amuse of Japan changed almost every body panel of the R34 to carbon fiber, and then "
        "took out a driveshaft, too.",
        "Amuse is a Japanese tuning shop that likes light cars. When it turned to the R34 Skyline GT-R, the goal was less weight rather than more power. Only "
        "the roof and the pillars of the original body stayed. Every other panel was replaced by carbon fiber, the windows beside and behind the driver became "
        "polycarbonate, and the interior was stripped.\n\n"
        "The body was widened by about two inches on each side, with an underbody shaped to make downforce. The biggest change is under the car. The front "
        "driveshaft was removed, so the famous four-wheel-drive GT-R becomes rear drive. All of this took about 500 kg off, down to 1,120 kg.\n\n"
        "The result is a Skyline that corners on its lightness more than on its grip. It set lap records at circuits around Japan and made a clear point, one "
        "that tuners had made before: when you want a car to be faster, the first thing to try is taking things out." },
    { "amuse_s2000_gt1_04",
        "A Honda S2000 turned into a one-seat-feeling track weapon. Amuse worked with Polyphony Digital on a carbon-fiber body that is wider than the standard "
        "car, and added a turbo for good measure.",
        "The S2000 is a rear-drive Honda roadster with a 2.0-liter engine that revs to 9,000 rpm. It is an excellent starting point for a tuner, and Amuse has "
        "been one of the best-known S2000 tuners in Japan. In this project the company teamed up with the makers of Gran Turismo, who drew a new body with "
        "fenders like a formula car.\n\n"
        "Everything but the doors is new carbon-fiber. The front fenders are wide and hollow, with large ducts behind the tires to let air from the nose escape "
        "through the sides and press the front of the car down. Wider tires fit under the flares, and the car sheds about 150 kg compared with a stock S2000.\n\n"
        "Under the hood the engine gets a turbo, a lightweight stainless exhaust and a lot more power than Honda ever offered, though sources differ on exactly "
        "how much. The car was shown at the Tokyo Auto Salon, and for most of us it is best known from this game." },
    { "amuse_s2000_circuit_04",
        "Amuse takes a street S2000 and puts it on a strict diet. The R1 keeps the stereo and the air conditioning, and saves weight by changing what the parts "
        "are made of.",
        "Honda's S2000 is a light roadster with a high-revving 2.0-liter four. Amuse, a Japanese tuner with a long record in circuit racing, saw little to fix "
        "in the layout. So the R1 is more about getting rid of mass than adding power.\n\n"
        "The hood, the roof, the trunk lid and the wing are now carbon composite. A thin-walled stainless manifold carries the exhaust, and lighter wheels and "
        "seats complete the list. The total saving comes to about 110 kg. The engine keeps its basic form, with a new computer program to suit the new exhaust.\n\n"
        "Amuse also set up the suspension so that the car is not nervous when fitted with ordinary tires, and it is meant to be driven near its limit without "
        "drama. If you cross that limit it does not bite. That makes it a good car for learning where your own limits are." },
    { "amuse_s2000_04",
        "A mildly tuned S2000 from the Japanese shop that knows the car best. The changes are a front lip, a freer exhaust and coilover springs, and the car "
        "stays a Honda roadster.",
        "The S2000 came out in 1999 to mark Honda's fiftieth birthday as a car maker. It is a rear-drive two-seater with a 2.0-liter four that makes about 240 "
        "horsepower and spins to 9,000 rpm, which is a lot of revs for a car with no turbo. The chassis is stiff and the car is short, so it responds quickly "
        "to the driver's hands.\n\n"
        "Amuse is the tuner that took this recipe and went further. This street version is the gentle end of the range: a lip under the nose to calm the air, a "
        "less restrictive exhaust, and firmer coilover suspension that drops the car a little.\n\n"
        "None of it makes the S2000 a different car, only a keener one. It is a sensible first step for the owner who wants to feel the difference without "
        "losing the road manners, and it makes a good base for the stronger Amuse cars." },
    { "arta_garaiya_03",
        "A mid-engine Japanese sports car, built from the beginning to be raced in the GT300 class. The ARTA team ran the Garaiya in 2003 managed by Aguri "
        "Suzuki, who once drove in Formula 1.",
        "The Garaiya came from ASL, the Autobacs Sportscar Laboratory. Autobacs is a large Japanese chain of auto parts stores, and the company wanted a real "
        "car of its own. It was unveiled in December 2001, and plans for the race program followed soon.\n\n"
        "The racing car uses a frame of welded steel tubes under carbon-fiber panels. Where the road car used a naturally aspirated Nissan SR20VE four, the "
        "racer has the turbocharged version. A'PEXi, the tuning company, looked after the development. It had to move the radiator early on to follow the "
        "rules, and later moved it to the front.\n\n"
        "In 2003 Morio Nitta and Shinichi Takagi drove, and the car finished its first race. The season ended without a win, but a small new car made a good "
        "impression among big names. It stayed with ARTA for several seasons." },
    { "garaiya_02",
        "Japan's parts-store chain decided to make a car. The Garaiya is a compact mid-engine coupe from ASL, with Nissan hardware for the drivetrain.",
        "Autobacs is best known as a seller of tires and accessories. Its Autobacs Sportscar Laboratory worked with Kikuo Kaira, the man behind Tommykaira, and "
        "the result was first shown in 2002 at the Tokyo Auto Salon. The aim was an exotic-looking sports car that an ordinary person could drive.\n\n"
        "The Garaiya is short and low. The body sits on an extruded aluminum structure, with square steel tubes forming the front and rear subframes. The "
        "engine sits behind the seats: a Nissan SR20VE with two liters, four cylinders and variable valve timing, and roughly 200 horsepower. The six-speed "
        "manual sends it to the rear wheels.\n\n"
        "It was meant to go on sale during 2002. In practice almost no ordinary customers ever received one, and the car is better remembered through its race "
        "version, which ran in the JGTC. As a road car, it remains a curiosity from a company that thought it could do what the big manufacturers do." },
    { "tt_dtm_02",
        "Audi returned to the DTM in 2000 with a TT. The TT-R looks like the small coupe from the showroom and shares almost nothing with it under the skin.",
        "The old DTM ended in 1996. When the series was revived in 2000, Audi came back with a race car dressed as the TT, run by Abt Sportsline. The rules "
        "were new as well: rear-wheel drive only, naturally aspirated 4.0-liter V8s, and a ban on most engine work, so every car had around 450 horsepower.\n\n"
        "Audi, whose pride was in quattro four-wheel drive, ran with just two driven wheels here. Inside the TT shape sat a completely reworked chassis, with "
        "the engine at the front and a layout designed for racing. The look of the road car was there for the customers; the racing was done by something else.\n\n"
        "In 2002 the Abt Audis took first and second at the opening round at Hockenheim, and Laurent Aiello won the drivers' championship, ahead of Mercedes "
        "and Opel. The following year six cars ran, from three teams, but the results did not match 2002." },
    { "acura_cl_types_01 acura_cl_types_03",
        "A front-drive luxury coupe from Honda's American brand, with a 3.2-liter V6 and the sort of handling a larger rear-drive coupe might envy. Acura built "
        "the CL for buyers of the BMW 3 Series coupe.",
        "Acura is Honda's premium brand and began in the United States in 1986. The CL was aimed at buyers who wanted a two-door with comfort and speed, a way "
        "to take on the BMW coupes and the Mercedes CLK. The second-generation car arrived for 2001, and Type-S was the sportiest version.\n\n"
        "The 3.2-liter V6 has a single camshaft per bank, and the Type-S version has more compression and 260 horsepower, sent to the front wheels through a "
        "five-speed automatic that can be shifted by hand. A six-speed manual joined it for 2003. The platform is shared with the TL sedan and the Accord. "
        "Double wishbone suspension on all four corners keeps the car planted, so it feels more like a rear-drive car than the layout suggests.\n\n"
        "Sold only in North America, the CL was a handsome, quiet and quick coupe. Production ended after the 2003 model year." },
    { "acura_dnx_02",
        "A show car from Acura, the premium brand of Honda in America. The DN-X was a concept, meant to test opinion, and it never reached a showroom.",
        "Carmakers build concept cars to see what the public thinks of an idea before they spend money on it. Acura, formed in 1986 to sell Honda's more "
        "expensive cars in the United States, used its show cars to explore where the brand might go next. The DN-X is one of those experiments, finished in "
        "the style of the early 2000s.\n\n"
        "A concept like this is usually a single hand-built car. The body is made for the stage lights, and the details a customer would need, such as the full "
        "range of equipment and the regulations, matter less than the shape. For that reason, no figures here would be reliable, and this description does not "
        "offer any. In the game it is a car for looking at and for driving in a way the real one never was.\n\n"
        "What it shows is that Acura wanted to be known as more than a maker of comfortable sedans. Some ideas from concept cars like it found their way into "
        "later Acura models, and the car itself stayed on the show floor." },
    { "acura_hsc_04",
        "Honda's sports car concept for a world after the NSX. It is a low, mid-engine coupe with a V6, shown at motor shows in 2003 and 2004 to see whether "
        "the world wanted a new halo car.",
        "The HSC stands for Honda Sports Concept. It was first shown at the Tokyo Motor Show in 2003, and it showed up again under the Acura name at the "
        "Detroit show. The NSX had been on sale since 1990, and many people hoped Honda would build a successor. The HSC was a very public hint.\n\n"
        "The styling is aggressive: a wide, low nose with fixed headlights, a sharp waistline and a distinctive rear end that sets it apart from the NSX. A V6 "
        "sits in the middle, driving the rear wheels, and Honda said little else about what it would make. A concept like this is a single hand-built car, so "
        "its figures are claims, and a customer could not check them.\n\n"
        "It stayed a concept. Honda did not put it on sale, and the NSX remained the company's only mid-engine sports car. The HSC is here to remind us of what "
        "might have come next, and it is a fine thing to drive in a game." },
    { "acura_integra_typer_01",
        "The Integra Type R is a front-drive coupe that Honda tuned until it was nearly a race car. It is one of the best-handling cars of its type, and the "
        "American version arrived in 1997.",
        "Honda's performance badge, Type R, began with the NSX. For the Integra, the company took the regular coupe and went through it piece by piece. The "
        "chassis was stiffened with extra welding, the body was lightened and the suspension was firmed up. A helical limited-slip differential helps the front "
        "wheels to pull out of corners instead of spinning.\n\n"
        "The engine is the heart of it. The 1.8-liter four was hand-finished, with ported and polished intake passages, and produces about 195 horsepower in "
        "the American car. That is a lot from a small engine, and it comes with a high redline of around 8,400 rpm and a howl that fans learn to love.\n\n"
        "Owners tend to praise the car for the way it communicates. The front tires tell you what they are doing, and the gearbox is short and quick. It is "
        "often named as a high point of front-wheel-drive design, and the later cars have had to live up to it." },
    { "acura_nsx_32l_97",
        "The NSX, with the larger engine that arrived for 1997. Honda wanted a mid-engine sports car that could be driven daily, and with the 3.2 and a "
        "six-speed manual it was easier to love.",
        "In 1990 Honda showed the world something unexpected: a mid-engine exotic from Japan that started every morning and did not overheat. Its body and "
        "chassis were aluminum, the first for a mass-production car. Honda's engineers also took advice from the racing driver Ayrton Senna, who tested "
        "prototypes.\n\n"
        "For 1997 the V6 grew from 3.0 to 3.2 liters and a six-speed manual gearbox replaced the five-speed. Power was around 290 horsepower, which does not "
        "sound like much against European rivals, but the car was light, and the engine, with its VTEC valve control, is happy at high revs. The suspension is "
        "double wishbones at all corners, and the pop-up headlights give the nose its low shape.\n\n"
        "The NSX showed that a supercar could be reliable and comfortable, and the European makers took notice. Every one was assembled by hand in Japan." },
    { "acura_nsx_32l_04",
        "The NSX after its midlife update. The car kept its aluminum body and mid-mounted V6 but got fixed headlights in place of the pop-up units. A rare "
        "exotic that works every day.",
        "Honda built the first NSX to show what a supercar could be if it were made by engineers who cared about everyday use. The aluminum monocoque and the "
        "VTEC V6 behind the seats made it light and sweet to drive, and it was assembled by hand in a small factory in Japan.\n\n"
        "Its 3.2-liter engine makes about 290 horsepower, and drives the rear wheels through a six-speed manual or an automatic. For the 2002 model year the "
        "car had a facelift, and the pop-up headlights gave way to fixed lamps under a clear cover. The nose was reshaped and the wheels were enlarged, with "
        "some minor changes to the suspension.\n\n"
        "The NSX never sold in large numbers, but it changed expectations. A new GT-style supercar had to be easy to drive at low speed, and few of its "
        "European rivals had thought of that before 1990. Honda has shown ideas for a successor, such as the HSC concept, but the NSX is still the only car of "
        "its kind from the company." },
    { "acura_rsx_s_04",
        "Honda's Integra was sold in America as the Acura RSX. The Type-S was the fast one, a front-drive coupe with a free-revving 2.0-liter engine and a "
        "six-speed gearbox.",
        "In Japan the same car kept the Integra name and came as the Type R, a sharper model that never went to America. The United States received the Type-S "
        "instead. It is the car for buyers who want sport without giving up daily comfort, and a little less raw than the Japanese version.\n\n"
        "The engine is the K20A, a 2.0-liter four with Honda's VTEC valve control, and it makes 200 horsepower. That is lower than the Type R's output of about "
        "217, and higher than the cheaper models. It also needs revs: the power comes near the top of the range, so the driver has to work the six-speed manual "
        "to get the best from it.\n\n"
        "The RSX replaced the earlier Integra in America, and its hatchback body is practical as well as sporty. It earned a reputation as a car that works "
        "equally well for the commute and a day on a circuit." },
    { "_147_20_twinspark_02",
        "A small Alfa Romeo with two spark plugs per cylinder. The 147 won European Car of the Year for 2001, and the 2.0 Twin Spark was the version most "
        "people bought.",
        "Alfa Romeo showed the 147 at the Turin Motor Show in 2000. It replaced the 145 and the 146, and it took the platform of the larger 156, shortened for "
        "a hatchback. It looked fresh, with a long nose and a triangular grille, and it was the sort of small car that people bought because they liked it.\n\n"
        "The Twin Spark engine is a 2.0-liter four, and the name tells you about it: two plugs in each cylinder, which helps it burn the fuel cleanly and "
        "quickly. It makes about 148 horsepower and has plenty of torque from low revs, so the driver is not forced to hunt for the right gear. A "
        "semi-automatic gearbox called Selespeed was an option.\n\n"
        "Europeans took to it quickly. The front suspension was double wishbones, which suited the nimble character, and the rear used struts. It is a car that "
        "rewards a driver who likes corners and does not mind a little noise from the engine." },
    { "_147_gta_02",
        "A small Alfa hatchback with a big V6 shoehorned in. The 147 GTA carried the spirit of Alfa's old GTA label and put a 3.2-liter six under a hood that "
        "was never meant for it.",
        "GTA stands for Gran Turismo Alleggerita, a badge Alfa first used on a lightweight 1960s coupe. Alfa brought it back for a hot version of its small "
        "hatchback, shown in 2002. The 147 is a front-drive car with a short nose, and the engine of choice was the old Alfa V6 in its 3.2-liter size, with "
        "around 246 horsepower.\n\n"
        "It all had to fit. The body was widened to cover wide 225-section tires, and the springs and brakes were changed to cope with the weight over the "
        "front wheels. A six-speed manual was offered, along with the semi-automatic Selespeed.\n\n"
        "The result was one of the quickest hot hatches of its day, near 150 mph, and a noisy, lovable one. Drivers got a V6 note that few small cars can "
        "match, and a front end that pulled hard at the wheel when you pushed it. Alfa fans forgave the faults. It was a car with a soundtrack." },
    { "_155_v6ti_dtm_93",
        "A family sedan from Alfa Romeo turned into a DTM winner. In 1993 the 155 V6 TI took the German touring car series by surprise, with four-wheel drive "
        "and a V6 engine.",
        "The road 155 was a conventional sedan, built on the Fiat Tipo platform. The race version is something else. Alfa Romeo joined the DTM in 1993, the "
        "German series that had been the field of Mercedes, BMW and Audi, and its engineers built a 2.5-liter V6 racing engine that revved to well over 10,000 "
        "rpm.\n\n"
        "The rules allowed four-wheel drive, so Alfa used it, and the car had the traction to leave the rear-drive cars behind at the start. The bodywork grew "
        "wings and splitters, and a thick chin spoiler, and the 155 gained a hard stance low to the ground. Its V6 made over 400 horsepower.\n\n"
        "Nicola Larini won the 1993 championship in it, with Alessandro Nannini a factory teammate, a result that surprised many. It stays on record as a "
        "season in which a Fiat-based family sedan beat the German giants at home." },
    { "_156_25v6_98",
        "An Alfa Romeo sedan that made people look twice. The 156 of 1997 was named Car of the Year in Europe and had a 2.5-liter V6 for those who wanted the "
        "full Alfa soundtrack.",
        "Alfa Romeo had a rough time in the early 1990s, and the 156 was the car that turned it around. It was designed by Walter de Silva, with a low nose, a "
        "sharp shoulder line and rear door handles hidden in the pillar, so that the four-door body looked like a coupe. It took the European award for 1998.\n\n"
        "The 2.5-liter V6 is an old design, from the 1970s, which has been revised and fitted with four valves per cylinder. It makes about 190 horsepower and "
        "sounds as good as anything in the class. Power goes to the front wheels, and double wishbones at the front keep the steering lively. A semi-automatic "
        "Selespeed gearbox came later in the car's career.\n\n"
        "Alfa did well with the 156 in touring car racing, too, a pleasing result for a family sedan. It is not the most refined car in its class, but it is "
        "quite likely the most interesting." },
    { "_166_25v6_24v_s_98",
        "Alfa Romeo's big executive sedan, the successor to the 164. The 166 had a V6 under the hood and a gearbox that let you change gear yourself if you "
        "wished.",
        "Alfa Romeo has long sold large sedans with more character than the German competition, and rather less reliability. The 166 arrived in 1998 as the "
        "follow-up to the 164. Its nose carries the familiar shield grille, and its body is wide, with a long wheelbase and a lot of room for the passengers.\n\n"
        "The 2.5-liter V6 gives about 190 horsepower and drives the front wheels. The Sportronic gearbox is an automatic with a manual mode, so the driver can "
        "choose the gears by pushing the lever. A wide range of engines was offered across the car's life, but the V6 is the one that sounds like an Alfa "
        "should.\n\n"
        "The car handles better than most large front-drive sedans because of its carefully set suspension. Few were sold compared with the BMW 5 Series and "
        "the Mercedes E-Class, which gave the 166 a certain charm. Owners who wanted a spacious sedan that would still make them smile at a back road would "
        "choose it." },
    { "alfa_gt_32_v6_24v_04",
        "A coupe from Alfa Romeo with a Bertone shape and one of the last Alfa V6 engines of the old Busso family. The GT shares its underpinnings with the 147 "
        "and the 156.",
        "Alfa's older coupe, the GTV, had been getting on in years, and the GT of 2003 replaced it. The body came from Bertone, the design house that had also "
        "drawn the Giulia Sprint GT of the 1960s. It has a long hood, a sloping roof and a hatch at the back, a 2+2 shape that carries a surprising amount of "
        "luggage.\n\n"
        "Under the hood is the 3.2-liter V6, in the same family as the old Busso engine, with around 240 horsepower. It drives the front wheels through a "
        "six-speed manual gearbox. Independent suspension at all four corners lets it corner with real composure, even when the road is bumpy.\n\n"
        "The GT is a coupe for a driver who values character over outright grip, and for someone who likes to hear a V6 sing. Alfa also sold it with "
        "four-cylinder petrol and diesel engines, but the six was the one for enthusiasts." },
    { "gtv_30v6_v24_01",
        "The 916-series GTV is the Alfa Romeo coupe that started life as a Pininfarina design, with a wedge profile and a V6 under the hood. It put sporting "
        "style ahead of practicality.",
        "Alfa unveiled the GTV, and its open sister the Spider, at the Paris show in 1994. The base was a front-drive platform from Fiat's Tipo, so it was not "
        "designed for sports driving, but the engineers did a lot with it. The result was a 2+2 coupe with a low nose, small rear seats and a sharp tail that "
        "looked like nothing else on the road.\n\n"
        "The 3.0-liter V6 with 24 valves makes around 220 horsepower, and has the metallic howl that Alfa V6s are known for. It drives the front wheels through "
        "a six-speed manual gearbox. The GTV handles with great agility but can be demanding when pushed hard.\n\n"
        "In the world of small coupes, the GTV was a favorite of people who care more about looks and sound than lap times. It sold in small numbers, and it "
        "has stayed in the range for nearly a decade with few changes, a sign that the shape was a hit. It is the sort of car that owners forgive for almost "
        "anything." },
    { "giulia_sprint_gta_65",
        "The lightweight Giulia that took touring car racing apart. The A in GTA means Alleggerita, or lightened, and the aluminum body panels saved weight "
        "where it counted.",
        "Alfa Romeo introduced the Giulia Sprint GT in 1963, a pretty coupe by Bertone with a twin-cam four that Alfa made famous. Giulia GTA was the factory's "
        "response to a market that raced what it bought. The car was built from the Sprint GT, with a body in thin aluminum, plastic windows and a stripped "
        "interior.\n\n"
        "The engine is the Alfa 1.6-liter twin-cam, with two spark plugs in each cylinder and a stronger setup in the engine. In road trim it makes about 115 "
        "horsepower, which is plenty for a car this light, and the tuned racing versions were far stronger. Autodelta, the racing arm of Alfa, prepared the "
        "cars for competition.\n\n"
        "GTAs won touring car races across Europe through the second half of the 1960s, including the European Touring Car Championship. Those results made the "
        "model famous, and the letters became a badge that Alfa would use again on its fastest cars for decades." },
    { "giulia_sprint_s_63",
        "A beautiful coupe with a wind-cheating nose and an engine from the Giulia. Bertone's Speciale is one of the most elegant Alfas of the 1960s, and one "
        "of the slipperiest.",
        "Alfa Romeo showed a Giulietta coupe with a low, rounded, aerodynamic body by Bertone in 1957, and it reached customers in 1959. When the Giulia "
        "replaced the Giulietta, the Sprint Speciale followed it in 1963 with a larger engine. Franco Scaglione was the designer who sculpted the body.\n\n"
        "Its smooth form was shaped to cut drag, with a low nose and a tail that tapers away. Under the hood is the 1.6-liter twin-cam four, with a little over "
        "100 horsepower. Underneath it uses the same layout as the Giulia sedans, with a live rear axle on coil springs. Because the car cuts through the air "
        "so easily, it can go faster than the figures suggest, and 125 mph was possible.\n\n"
        "It was a low-volume car built partly by hand, and expensive. Its looks were far ahead of its time, and it is still admired in the same breath as cars "
        "costing far more." },
    { "spider_duetto_66",
        "Alfa's open two-seater with a tail like a cuttlefish bone. The Duetto of 1966 was drawn by Pininfarina, and it stayed in production in one form or "
        "another for nearly thirty years.",
        "When Alfa Romeo needed a replacement for the Giulietta Spider, it went to Pininfarina, and the result was a lean, rounded roadster with a tapering "
        "rear end. The Italians called it osso di seppia, the cuttlebone. The name Duetto came from a public naming contest, and, as a name, it stuck.\n\n"
        "The mechanical part is the familiar Alfa recipe. The 1.6-liter four-cylinder has two overhead camshafts and runs on a pair of carburetors, delivering "
        "about 109 horsepower. It drives the rear wheels through a five-speed manual gearbox, and the car has disc brakes all around. It is a light car, and "
        "you can feel the chassis through the thin steering wheel.\n\n"
        "The Duetto got a boost in fame when it appeared in the film The Graduate in 1967, with Dustin Hoffman at the wheel. Later versions kept the shape with "
        "rubber bumpers and a tall tail, but the first cars remain the purest." },
    { "alfa_spider_30v6_01",
        "An open Alfa with a V6 that sounds like nothing else at the price. The Spider of the 1990s mixes a wedge shape, front-wheel drive and a three-liter "
        "engine, and it is as Italian as it looks.",
        "The Spider and its closed sister, the GTV, debuted at the Paris show in 1994, designed at Pininfarina. They shared a platform with the Fiat Tipo and "
        "were front-drive, which let some purists sniff, but that did not stop Alfa from tuning the cars to be fun. The engine sits across the car, ahead of "
        "the front wheels, and the whole car looks like it is moving even when it is parked.\n\n"
        "The V6 is a development of an engine that goes back to the 1970s. In its 3.0-liter 24-valve form it makes about 220 horsepower, and it has a rasp at "
        "high revs that owners tend to describe in poetic terms. The steering is quick, and the front end turns in keenly, though the power has to be managed "
        "with care.\n\n"
        "The Spider was never the sharpest sports car on sale, and some of its details do not stand scrutiny. It is a car that gets bought for its looks and "
        "sound, and a lot of owners say they are happy with that trade." },
    { "a310_1600ve_73",
        "Alpine's follow-up to the little A110. The A310 kept the rear-engine layout and the fiberglass body, but traded the rounded old shape for a wedge with "
        "a hatchback, and a Renault engine.",
        "Alpine was a small firm in Dieppe, in northern France, started by Jean Redele, who raced Renaults. Its A110 was a rally winner, and the A310 took over "
        "from it in 1971. The new car was longer and heavier, a 2+2 shaped inside Alpine by Michel Beligond. It had a sharply cut nose with six headlights "
        "behind a glass cover.\n\n"
        "Like the A110 before it, the A310 has a steel backbone chassis and a plastic body. The 1600 engine is a four of about 1.6 liters from the Renault 16, "
        "as used in the A110, with two carburetors and the VE name. It is mounted at the rear, behind the rear axle. The car has plenty of grip, but the weight "
        "behind the axle is something to respect on a wet road.\n\n"
        "The first cars were slower than their looks. A V6 developed by Peugeot, Renault and Volvo arrived in 1976 and made the A310 the quick GT it was meant "
        "to be. Alpine then built it until the mid-1980s. The 1600 is the rarer and slightly purer version." },
    { "db7_vantage_coupe_00",
        "The DB7 with a V12 under the hood. The Vantage gave Aston Martin a twelve-cylinder road car, and it was built in a plant of its own at Bloxham, not in "
        "the old Newport Pagnell works.",
        "The DB7 arrived in 1993, and a hit was needed: Aston Martin had been a tiny maker of hand-built coupes for years, and Ford, which owned it, wanted a "
        "car it could sell in real numbers. The DB7 was designed by Ian Callum, and many consider it among the best-looking coupes of the decade. It shared its "
        "underpinnings with the Jaguar XJS, which made it more affordable to build.\n\n"
        "In 1999 the Vantage version added a 5.9-liter V12 with around 420 horsepower. The cars were built at Bloxham, and offered with either a six-speed "
        "manual or a five-speed automatic gearbox.\n\n"
        "The Vantage has a soft ride and a loud engine, closer in spirit to a grand tourer than a sports car. Its place in the story is as the car that put "
        "Aston Martin on its feet before the DB9 and the modern range followed." },
    { "db9_03",
        "The DB9 replaced the DB7 with an aluminum body and a V12 that makes 450 horsepower. It was the first car built at Aston Martin's new factory in "
        "Gaydon, England.",
        "Aston Martin had spent the late 1990s learning how to build cars in larger numbers, and the DB9 was the first one designed that way from the start. "
        "The shape came from the studio of Ian Callum and Henrik Fisker, with a long nose, a short tail and an oval grille that marks the brand. It was shown "
        "in 2003 and replaced the DB7 when sales began in 2004.\n\n"
        "Underneath is a bonded aluminum structure that is light and stiff, with a 5.9-liter V12 mounted behind the front axle. Weight balance is close to even "
        "front to rear. Power goes to the rear wheels through a six-speed automatic that the driver can also shift by hand.\n\n"
        "The DB9 is a quick, long-legged car that works as a grand tourer and still feels like an Aston in its details. It is hand-assembled, comfortable on "
        "long drives, and sounds better than most cars at any price." },
    { "v8_vantage_99",
        "The big, heavy, supercharged V8 Vantage was Britain's answer to the question of how fast a luxury coupe could be. By the late 1990s it was among the "
        "quickest cars made in England.",
        "The coupe came out of the Newport Pagnell factory, where Aston Martin had been building cars by hand since the 1950s. Its shape goes back to the "
        "Virage of 1988, a large and imposing car with an upright grille and a body made from aluminum panels beaten over a steel frame. The Vantage had a "
        "stiffer chassis, larger brakes and flared fenders.\n\n"
        "Its 5.3-liter V8 has an old design from the 1960s, but it was developed with two superchargers, and the output was 550 horsepower, rising to 600 in "
        "the V600 version. The car weighs well over 1,700 kg, so it needs every bit of that. In a straight line it could keep up with many Italian sports cars "
        "of the day, and it was happier on a fast road than a tight one.\n\n"
        "The car was expensive and slow to build, and it is a reminder of how the old Aston Martin worked: a team of craftsmen finishing a few cars each week "
        "with great care. It was the last of its kind before the modern Aston Martins arrived." },
    { "vanquish_04",
        "Aston Martin's first new flagship of the 21st century, with a V12 and a gearbox operated by paddles. The Vanquish also appeared in a James Bond film, "
        "though it was called the Vanish there.",
        "Ian Callum drew the shape. The body is aluminum over a carbon fiber and aluminum structure, which gave it high stiffness for a front-engine grand "
        "tourer. It was the last model built at Newport Pagnell, the old factory where Aston had made cars by hand for decades.\n\n"
        "The 5.9-liter V12 makes 460 horsepower, and 520 in the later Vanquish S. The car has a six-speed gearbox, a manual unit with automated shifting, "
        "controlled by paddles on the steering wheel. In its day this was a technology associated with Formula 1 and Ferrari. The gearbox had a reputation for "
        "being fussy at low speeds, but at speed the car was impressive.\n\n"
        "The Vanquish sold well for an Aston Martin, and it became the car that made the brand into something more than a maker of old-fashioned coupes. It "
        "stayed in production until 2007." },
    { "a2_14_02",
        "An Audi built from aluminum before most small cars even had a cup holder. The A2 is a tall, narrow five-door hatchback that weighs less than a family "
        "car should.",
        "Audi showed the A2 in 1999 as a statement about what a small car could be. The idea was to cut weight to save fuel without losing safety, and aluminum "
        "was the tool. The body is a space frame of aluminum, like the larger A8, with panels hung on it. It is a rare case of a costly material used in a "
        "small car.\n\n"
        "The shape is tall and smooth, with a sloping tail and a flat underside. The air slips past it more easily than most cars of this size, which helps "
        "economy. The 1.4-liter four-cylinder petrol engine is a modest unit, but in a car that weighs under a thousand kilos it is enough for ordinary "
        "driving.\n\n"
        "The A2 never sold in the numbers that Audi hoped for. It cost too much for a small car, and its odd looks put some buyers off. But it was ahead of its "
        "time in how it was built, and it kept a loyal following." },
    { "a3_32_quattro_03",
        "A compact hatchback with a six-cylinder engine and four-wheel drive. The 3.2 quattro was Audi's hottest A3, and it came with a gearbox that changes "
        "gear without a clutch pedal.",
        "The A3 of the early 2000s was a premium small car, closely related to the Volkswagen Golf. For 2003 Audi put its most powerful engine in it: a "
        "3.2-liter VR6, a narrow-angle V6 that sits crosswise under the hood, making about 250 horsepower. The same engine went into a Golf with a different "
        "badge.\n\n"
        "The car sends power to all four wheels through a Haldex clutch, which can send torque to the rear when the front wheels slip. The six-speed DSG "
        "gearbox uses two clutches and shifts without a pause. Bigger wheels and a lower stance let the driver know that this is no ordinary A3.\n\n"
        "It is quick, with a fast launch and a lot of traction in wet weather, and it keeps the small size and quality of the standard A3. It sounds good, too. "
        "For people who wanted to carry a family and still win a drag race, there was nothing else quite like it from Audi." },
    { "a4_dtm_04",
        "Audi's factory touring car for 2004, built on a sedan body. After a few years of working with a private team, the company decided to go racing itself "
        "with a 4.0-liter V8.",
        "The DTM changed its rules for 2004 and allowed only cars based on four-door sedans, so Audi's TT-R had to go. Its replacement was the A4. It inherited "
        "much from the TT, including the 4.0-liter V8 at about 450 horsepower, and its parts had the same reliability, but the rest was reworked.\n\n"
        "The V8 sits as far back in the car as the rules would allow, and the driver sits further back too, to improve weight distribution. Audi also used what "
        "it had learned at Le Mans with the R8 in the details. Six cars were prepared and given to two teams: Abt, which had run the TT-R, and Joest, who ran "
        "the R8 at Le Mans. Its rivals that year were the Mercedes C-Class and the Opel Vectra.\n\n"
        "The A4 finished third in its first race, and won the third round of the season with Abt. Mattias Ekstrom of the Abt team took the drivers' title that "
        "year." },
    { "lemans_quattro_03",
        "A concept car from Audi that grew out of its Le Mans winner. It was shown at the Frankfurt show in 2003, with a twin-turbo V10 behind the seats, as a "
        "hint of a road car.",
        "Audi had won the Le Mans 24 Hours three years in a row from 2000 with its R8 prototype, and the company wanted to turn the fame into a road car. The "
        "Le Mans quattro was the answer, a sports car with a body of aluminum and carbon fiber that looked like a prototype for the road. Audi owned "
        "Lamborghini, and the car was widely thought to use parts of the Gallardo, though Audi never said so.\n\n"
        "The engine is a 5.0-liter V10 with two turbochargers and direct fuel injection, making about 600 horsepower, and drives all four wheels. Audi's "
        "figures promised a top speed above 200 mph. The shape, with its bold air intake behind the doors, carries over into the R8 road car.\n\n"
        "Show-goers loved it, and Audi let it be known that a road version was a serious idea. It is a car that people remember mostly for what it promised." },
    { "nuvolari_quattro_03",
        "A large four-seat coupe with a V10, named for a driver who won races before the war. Audi showed the Nuvolari quattro at Geneva in 2003 as a hint of a "
        "grand tourer it might build.",
        "Tazio Nuvolari was one of the great drivers of the 1930s, and he drove Auto Union Grand Prix cars at the end of the decade. Audi counts Auto Union "
        "among its ancestors, so it used his name for this concept. The car was a statement that the company could build a luxury coupe, long and low, with "
        "room for four adults.\n\n"
        "The 5.0-liter V10 is a twin-turbocharged unit with direct fuel injection, and gives about 590 horsepower. Power goes to all four wheels. The "
        "suspension is adjustable in height, so the car can sit low at speed and rise for bad roads. Inside, the colors are beige and black, with LED lighting "
        "in place of conventional bulbs.\n\n"
        "It stayed a concept. Audi did not build it, but its shape pointed toward the A5 coupe that followed a few years later. It was a stylish way to show "
        "that Audi had ambitions above the ordinary executive sedan." },
    { "pikespeak_quattro_03",
        "Audi's SUV concept, shown at Detroit in 2003 and named after the famous hill climb in Colorado. It was a preview of a big Audi SUV that did not yet "
        "exist.",
        "BMW, Mercedes and Volkswagen all had SUVs for American buyers by the early 2000s, and Audi had none. The Pikes Peak quattro was the answer, shown at "
        "the Detroit show in 2003. Its name looks to the Colorado mountain where Michele Mouton won the hill climb for Audi in 1985 in a quattro rally car.\n\n"
        "The tall, wide body sits on large wheels, with adjustable air suspension to raise or lower the ride height. Under the hood is a twin-turbo V8 related "
        "to the one in the RS 6, and power goes to all four wheels through the quattro system. It was meant to suggest that an SUV could be fast and also be a "
        "real Audi.\n\n"
        "Show visitors liked it, and Audi took the response as a sign that a big SUV could carry the brand, even if the maker was known for sedans and wagons. "
        "The concept is remembered for its muscle and for the Colorado name." },
    { "r8_race_01",
        "The Audi prototype that won at Le Mans in 2000, 2001 and 2002. The R8 is an open-cockpit racer with a turbocharged V8, and it set a new standard for "
        "reliability as well as speed.",
        "Audi went to Le Mans in 1999 with a pair of open R8R cars and a closed R8C, and the cars were quick enough to finish well. For 2000 the open car was "
        "reworked as the R8. The structure is a carbon-fiber tub, and behind the driver sits a 3.6-liter V8 with two turbochargers and direct fuel injection, "
        "which drives the rear wheels.\n\n"
        "Direct injection was the key. It let the engine use less fuel than its rivals, so the car stopped for fuel less often. Over 24 hours that matters as "
        "much as horsepower. The R8 was also built to last, and in many races it ran almost without trouble.\n\n"
        "The R8 won in 2000, 2001 and 2002 for the Joest team, a hat-trick for one crew. Audi then stepped away from running its own cars, and customer teams "
        "won again in 2004 with Goh and in 2005 with Champion Racing. It is a car with a record that is hard to argue with." },
    { "rs4_01",
        "Audi's fast wagon of the late 1990s. The RS 4 took the A4 Avant and added a twin-turbo V6, wide fenders and a hard-working suspension, and it came in "
        "a body most people would ignore.",
        "RS is a badge that Audi gives to the cars built by its high-performance branch, quattro GmbH. The RS 2 had been the first, built with Porsche, and the "
        "RS 4 followed it in 1999. It looks like the sporting A4 wagon, but with fenders that are wider by more than an inch to cover big 18-inch wheels.\n\n"
        "The engine is a 2.7-liter V6 with five valves per cylinder and two turbochargers, developed with Cosworth. It makes about 380 horsepower, much more "
        "than the S4 of the same period. A six-speed manual is the only gearbox, and quattro all-wheel drive sends the power to the road. The chassis got "
        "stiffer and the suspension was reworked to cope.\n\n"
        "It can cover ground faster than many sports cars while carrying four adults and a week of luggage, and it does so with little drama. That is the whole "
        "point of the car, and it has been copied many times since." },
    { "rs6_avant_02 rs6_02",
        "A family car with a twin-turbo V8 and four-wheel drive. The RS 6 took the A6 and turned it into one of the fastest cars in its class, with enough "
        "space for the luggage.",
        "Audi's quattro GmbH built the first RS 6 on the big A6 platform. It was the follow-up to the RS 4, and it was aimed at rivals such as the BMW M5 and "
        "the Mercedes E 55 AMG while still looking like something a family would drive. Wider fenders, large wheels and a deep nose are the main clues.\n\n"
        "The engine is a 4.2-liter V8 with two turbochargers, and it makes around 450 horsepower. It drives all four wheels through a five-speed automatic "
        "gearbox with manual shifting. In a straight line the RS 6 can reach about 60 mph in under five seconds, and it has an electronically limited top speed "
        "of 155 mph.\n\n"
        "The suspension links the dampers diagonally with hydraulic lines, a system Audi called Dynamic Ride Control, so the body stays flat and calm when "
        "pushed. It is not a light car and does not feel like one, but it feels immensely strong. People who wanted a sports sedan with an air of "
        "understatement had reason to take it seriously." },
    { "s3_02",
        "A small Audi with a turbo and four-wheel drive. The S3 is the one for the driver who wants a hot hatch that works in all weather, and does not need to "
        "be shown off.",
        "The first A3 appeared in 1996, based on the Volkswagen Golf, and the S3 came a few years later as the sporty version. The shape is the same as the "
        "ordinary A3, but a few details give it away: bigger wheels, a lowered stance and aluminum-look mirror housings.\n\n"
        "Under the hood is the 1.8-liter turbo four, which had been developed for Audi's larger cars and gives the S3 over 200 horsepower. The car drives all "
        "four wheels through a Haldex clutch, so it can send power to the rear when the front tires start to slide. The gearbox is a six-speed manual, and the "
        "brakes are bigger than on the base car.\n\n"
        "The S3 is a car for all conditions. It is quick off the line in the rain, and it feels solid on a long trip. It is not the most exciting car in the "
        "class, since the quattro system adds weight, but it is calm and capable, and it holds up well against rivals." },
    { "s4_03",
        "An Audi sports sedan with a V8, taken from the larger cars and put into the A4. The S4 of 2003 had a smooth 4.2-liter engine and a six-speed manual "
        "gearbox.",
        "Earlier S4s had relied on turbochargers, and this one went another way. The new car used a 4.2-liter V8 with five valves per cylinder, and it produced "
        "about 340 horsepower. This engine is naturally aspirated, so the power rises evenly as the revs climb, and the sound is rich.\n\n"
        "Power goes to all four wheels through quattro, and the S4 comes with a six-speed manual or an automatic. The body is the usual A4 with a few extra "
        "touches, such as large wheels, different bumpers and aluminum-look mirror housings. It is understated enough to be easily overlooked.\n\n"
        "The S4 is quick, comfortable and never in a hurry to show off. Compared with the RS 4 that came before, it gives up some brute force, but it makes up "
        "for it with a smoother ride and a more usual engine. It was well suited for drivers who wanted quattro and a V8 in a sedan of reasonable size." },
    { "s4_98",
        "The S4 of the 1990s was the sport version of the A4, and it earned its reputation with a twin-turbo V6 and quattro. It was fast but never loud about "
        "it.",
        "Audi's A4 replaced the 80 in the mid-1990s, and the S4 followed in 1997. The look was neat, with larger wheels, slightly different bumpers and more "
        "aggressive exhausts. Few passersby would have noticed that this was something special.\n\n"
        "Its engine is a 2.7-liter V6 with two turbochargers, delivering about 265 horsepower. The power is carried by the quattro all-wheel-drive system, with "
        "a six-speed manual gearbox. Acceleration is strong, particularly in the middle of the rev range where the two turbos work together. The all-wheel "
        "drive makes the S4 stable on wet and snowy roads.\n\n"
        "At that time, it was the quickest A4 and a rival to BMW's M3. It was also a car for people who preferred comfort over harshness, and enjoyed doing "
        "something fast without telling everyone. It was available as a sedan and a wagon, and set the stage for the RS 4 that followed." },
    { "tt_00",
        "A rounded little coupe from Audi that arrived in 1998 and looked like nothing else on the road. The TT drew on Bauhaus ideas, and it became a hit "
        "before it was even in production.",
        "Audi showed the TT as a concept at the Frankfurt show in 1995. The final car stayed close to it: a clean circle for the roof, simple surfaces and a "
        "cabin of brushed aluminum. Freeman Thomas and Peter Schreyer led the design team. The car is based on the Golf platform, so it drives the front "
        "wheels, or all four with the quattro system.\n\n"
        "The 1.8-liter turbocharged four produces between about 180 and 225 horsepower, depending on version. The quattro model uses a Haldex clutch to help "
        "with traction. Early cars attracted a lot of attention for being unstable at high speed, and Audi responded with a small spoiler and electronic "
        "stability control, which fixed the problem.\n\n"
        "The TT earned a loyal following. It is a comfortable coupe that is more fun than a Golf and less demanding than a traditional sports car. Drivers buy "
        "it for the look, and stay for the grip." },
    { "tt_coupe_32_03",
        "The TT with a six-cylinder engine and a gearbox with two clutches. For 2003 Audi gave its coupe the same 3.2-liter VR6 used in the Golf R32, and it "
        "drove all four wheels.",
        "The first TT had been a success for its design, but sports car fans found it a little soft. The 3.2 quattro was the answer, aimed at drivers who "
        "wanted more than looks. It looks much like the ordinary car, with a deeper front bumper, bigger air intakes and large wheels that fill the arches.\n\n"
        "The engine is a VR6, which is a very narrow V6 with a single head, fitted across the car. It makes about 250 horsepower and delivers a rasping note. "
        "The DSG gearbox, with its two clutches, gives quick changes without a break in power, and the Haldex quattro sends power to the rear when the front "
        "tires slip.\n\n"
        "The engine sits ahead of the front axle, so the car prefers grip to agility. But it is quick and sure-footed, and it showed that the small coupe could "
        "have real performance. For many drivers it was the version to have." },
    { "autounion_v16_typec_sl_37",
        "A silver racing car with the engine behind the driver, from the days when Germany's Grand Prix cars were state projects. The Type C Streamline was "
        "built for fast circuits like Avus in 1937.",
        "In the 1930s Mercedes-Benz and Auto Union raced for national pride, and the Silver Arrows dominated Grand Prix racing. Auto Union's cars were the work "
        "of Ferdinand Porsche, and they had a feature that was strange for the time: the engine sat behind the driver, as in a modern race car.\n\n"
        "The engine is a supercharged 6.0-liter V16, which gave about 520 horsepower in 1937. The Type C is the version from that season. The Streamline body "
        "was a closed, smooth shape that cut drag on the very fast Avus circuit in Berlin, where it could top 200 mph on the long straights.\n\n"
        "The car is hard to drive. The engine sits behind the driver, the tires are narrow, and the power is huge. The driver had to master it with careful "
        "throttle control. Drivers such as Bernd Rosemeyer, who was killed during a record attempt in 1938, showed what it could do. The car belongs to a "
        "period when speed was running ahead of safety." },
    { "a112_abarth_79",
        "A tiny Italian hatchback in the Abarth black-bonnet uniform. The A112 Abarth weighed about 700 kg and had enough bite to make it the favorite of young "
        "Italian drivers in the 1970s.",
        "The A112 came out in 1969 from Autobianchi, a brand owned by Fiat, and it was a small, boxy front-drive car about as big as a Japanese kei car. Its "
        "engine and gearbox came from the Fiat family, and the shape was simple and practical. Four adults could fit, if they were friendly.\n\n"
        "In 1971 the Abarth version arrived. The Abarth shop, the famous tuner from Turin, took the engine and enlarged it, first to about one liter and then "
        "to 1,050 cc, and the output grew to 70 PS. That is not much by today's standards, but with 700 kg to push, it is lively. The car reached around 100 "
        "mph, and the matte-black hood gave it a menacing look.\n\n"
        "Italian drivers liked it, and it dominated the sports hatchback class of its time. Some of them raced it in one-make series. It remains a good example "
        "of how a little more power and a few good details can turn a plain car into a cult object." },
    { "blitz_r34_d1_04",
        "A drift car built from a four-door Skyline. Blitz, a Japanese parts maker, entered the D1 Grand Prix with a sedan nobody else would use, and in 2004 "
        "it started winning.",
        "D1 is Japan's professional drifting series, where judges score the angle, speed and style of a slide instead of lap times. Blitz first turned up with "
        "tuned cars that could not win. For 2004 it built something special, based on the R34 Skyline sedan, and put it in the hands of Ken Nomura, known as "
        "Nomuken for his clouds of tire smoke.\n\n"
        "The body was stripped of everything not needed for drifting, then given a roll cage and carbon fiber panels that took about 250 kg off. A large fuel "
        "tank sits at the back of the trunk, so the team could shift the weight by changing the fuel load. The engine, an RB-series inline-six, gets a bigger "
        "displacement, individual throttle bodies and a large turbo, for about 440 horsepower.\n\n"
        "The sedan's heavy body was a handicap at first, and Blitz kept improving the car. The first D1 victory came in 2004. Nomuken's tire smoke made the car "
        "a favorite with the crowd." },
    { "_120d_04 _120i_04",
        "A small BMW hatchback with rear-wheel drive. The 1 Series reached the market in 2004, and its engine sits up front and sends power to the back, which "
        "is unusual in this class.",
        "BMW made no secret of doing things its own way here. Most rivals, such as the Golf, drive the front wheels, but the 1 Series goes against the trend "
        "with a long hood, a cab set back and a layout that divides the weight almost evenly between the front and rear axles.\n\n"
        "Both cars here have a 2.0-liter four-cylinder engine and a six-speed manual gearbox, and the body is a five-door hatchback. Much of the front "
        "suspension is made from aluminum, to save weight where it affects steering most. The steering is quick and clear, and the car responds to the driver's "
        "inputs like a larger BMW.\n\n"
        "The 1 Series was not the cheapest or the roomiest small car, and the shape of the rear end drew criticism. But for driving enthusiasts there was no "
        "other hatchback quite like it, and BMW sold it in large numbers across Europe." },
    { "_2002_turbo_73",
        "Often called the first turbocharged production car in Europe. BMW fitted a turbo to its small 2002 sedan in 1973, and got a quick car with a short "
        "career and a lot of character.",
        "The 2002 was a compact two-door sedan that had already made BMW's reputation as a maker of sporting cars. The tii version had fuel injection, and the "
        "Turbo took it a step further. The company wanted a car to show what forced induction could do for a small engine.\n\n"
        "A KKK turbocharger was added to the 2.0-liter four, raising the output to around 170 horsepower, which is about 40 more than the tii. The suspension "
        "and brakes were upgraded, and the car had spoilers and special trim. The word turbo was printed backward on the front spoiler, so drivers ahead would "
        "read it in their mirrors.\n\n"
        "The timing was poor. The fuel crisis of 1973 made a thirsty, fast sedan an awkward proposition. The turbo was also temperamental, with a sudden rush "
        "of power. BMW stopped building it after a year, and only about 1,700 were made. It lives on in the reputation of the turbocharged BMWs that followed." },
    { "_320i_etcc_03",
        "A BMW sedan prepared for the European Touring Car Championship. The 320i was beaten by the Alfa Romeo 156 for its first seasons, and then a rule "
        "change gave it the speed it needed.",
        "The series was based on four-door sedans with fairly modest changes to the road car, within the Super Touring rules. In 2000 and 2001 the E46-based "
        "320i could not match the Alfa Romeo 156 or the Hondas, and BMW won no championship in that time. The Alfa was simply faster in a straight line.\n\n"
        "In 2002 the rules were adjusted to take away the Alfa's top-speed advantage, and that changed everything. The cars kept rear-wheel drive and a "
        "sequential gearbox. The body was widened and fitted with a large wing and a deep splitter.\n\n"
        "In 2003 BMW won the manufacturers' title, and used the lessons in the World Touring Car Championship that followed. Alex Zanardi, who had lost both "
        "legs in a crash, came back to racing in a 320i at Monza that year, with hand controls. It is a good example of a family sedan turned into a racing "
        "machine." },
    { "_330i_05",
        "The 3 Series of 2005 was a new generation with a new look. The 330i, with the big six, was the strong one, and still a comfortable sedan for every "
        "day.",
        "BMW's E90 3 Series arrived in 2005 as the fifth generation, bigger than the car it replaced, which had to be separated from the new 1 Series below it. "
        "The styling, by Chris Bangle's team, has sharp creases and a pair of headlights that give the face a hard stare. People reacted strongly to it, and "
        "many have changed their minds since.\n\n"
        "The 3.0-liter straight-six was the big news. It now has Valvetronic, a system that controls the air with valve lift instead of a throttle plate, "
        "giving crisp response and lower fuel use. It makes about 255 horsepower. Power goes to the rear wheels, and the weight is shared almost equally "
        "between the two axles.\n\n"
        "Struts at the front and a multilink arrangement at the rear form the suspension, and the car is both stable and agile. The 330i showed BMW had not "
        "lost its touch in a class that included the Mercedes C-Class and the Audi A4." },
    { "m_coupe_98",
        "The BMW Z3 with a hardtop and an M3 engine. The M Coupe was oddly shaped, fast and well loved by those who bought it, and it is nicknamed the clown "
        "shoe.",
        "The Z3 was a small roadster that BMW built at its plant in Spartanburg, South Carolina, the first BMW made in the United States. The coupe came later, "
        "as a hatchback with a fixed roof, and the M version was the car for people who wanted an M3 in a smaller package.\n\n"
        "Under the long hood sits a 3.2-liter six from the M3, producing over 300 horsepower in its European form. The coupe body is much stiffer than the "
        "roadster, because the roof forms part of the structure, and it is short, with a wide track and bulging fenders. It has a manual gearbox and rear-wheel "
        "drive, with a limited-slip differential.\n\n"
        "The M Coupe is nothing like an ordinary BMW to look at, and it is not meant to be. It is quick, a bit tail-happy in the wet, and loud. Some people saw "
        "in it the spirit of the old Shelby Cobra, and that comparison has followed it ever since." },
    { "m3_csl_03",
        "A lighter, sharper M3 built in small numbers. CSL stands for Coupe Sport Leichtbau, and it means the car went on a diet that took out about 100 kg.",
        "The E46 M3 was already a fine car, but BMW's M division saw room to improve. The CSL was named after an earlier lightweight coupe from the 1970s, and "
        "it did the same job: shed weight, add power, and make a track-ready car with a license plate.\n\n"
        "The roof is carbon fiber, which lowers the center of gravity, and the body gets thinner glass and lighter trim. Inside, there are bucket seats and "
        "little sound deadening. The 3.2-liter six was tuned to about 360 horsepower, with a new intake system, and drives the rear wheels through an automated "
        "six-speed gearbox that shifts in a fraction of a second.\n\n"
        "The CSL is quick and communicative, and it is loud inside. It was built in limited numbers, and it is still held up as one of the high points of the "
        "M3 line. It also has a few quirks, such as a hard ride and a lot of drivetrain noise, and fans accept these as part of the bargain." },
    { "m3_gtr_alms_01",
        "An M3 that raced with a V8 instead of the usual six. In 2001 the M3 GTR took the fight to Porsche in North America's GT class, and won several races.",
        "BMW's racing in North America ran through Team PTG, a private team that prepared an E46 M3 for the GT class of the ALMS, the series that runs beside "
        "Le Mans. The standard six was a fine engine, but BMW wanted more, and the answer was to build a new V8 of about 4.0 liters for the race car, with a "
        "much louder voice and over 400 horsepower.\n\n"
        "The body is the M3 coupe with carbon-fiber bumpers and spoilers that grow larger, and a raised hood with a vent to cool the engine. Inside the shell "
        "the car is a pure racer: a cage, a sequential gearbox, slick tires and a stripped interior. BMW also built a few road versions.\n\n"
        "The car won races during 2001 and was a regular at the front of its class. Its stay was short, but it left a sharp record, and its engine went on to "
        "power the road version that followed." },
    { "m3_gtr_str_03",
        "The road-going M3 GTR, with a V8 taken from the race car. It was one of the strangest cars BMW's M division built, and only a handful were ever made.",
        "The racing M3 GTR had a V8 because the rules gave the engineers freedom with the engine. Racing rules asked for a road-going version of a race car, so "
        "BMW built a few road-legal copies for customers, and the result was a very special version of the M3.\n\n"
        "The 4.0-liter V8 produces about 375 horsepower in street form, less than the race version, which has more than 440. The bumpers and the large rear "
        "wing are made of carbon fiber, and the hood has a raised section to make room for the V8. It looks like a regular M3 that has been working out, and a "
        "stance that is lower and wider than the standard coupe.\n\n"
        "Almost no one saw one of these cars in the wild, because so few were built. It remains a footnote in BMW history, remembered for being an M3 with an "
        "engine it was never supposed to have." },
    { "m3_04",
        "The M3 of the early 2000s. It has a six-cylinder engine that revs to 8,000 rpm, a body that looks like any 3 Series coupe, and a reputation as one of "
        "the best driver's cars of its time.",
        "BMW's M division has built an M3 for every generation of the 3 Series since the 1980s. This one is based on the E46 car, which arrived in 1998, and "
        "the M3 version followed in 2000. The body is the familiar coupe, with a bulge in the hood, flared fenders and four exhaust pipes at the rear.\n\n"
        "The 3.2-liter engine makes about 340 horsepower and peaks near 8,000 rpm, the highest rev limit of any production M3 until then. It has an individual "
        "throttle for each cylinder, a design borrowed from racing. The gearbox is a six-speed manual, or an automated version called SMG that changes gear "
        "with paddles.\n\n"
        "BMW's engineers liked to say that the suspension should always be faster than the engine, and the M3 shows it. It rides well enough for a commute, and "
        "when pushed it responds with confidence. For many drivers, this is the M3 that set the standard for the rest of the class." },
    { "m5_05",
        "A family sedan with a V10 engine. The 2005 M5 puts about 500 horsepower into a car that looks like a regular 5 Series, and revs to over 8,000 rpm.",
        "BMW's M division has been making fast sedans since the 1980s, and the one based on the E60 5 Series appeared in 2004. The big news was the engine: a "
        "5.0-liter V10 with individual throttle bodies and variable valve timing, which revs to 8,250 rpm. The engine makes 500 horsepower, and it keeps "
        "pulling until it reaches the limit.\n\n"
        "The gearbox is a seven-speed SMG, a manual transmission that is shifted by hydraulics and electronics. It has a number of modes, from slow and smooth "
        "to as fast as the clutch can manage, and a launch control feature. Power goes to the rear wheels only, and the car weighs about 1,750 kg, so the "
        "electronics help keep things in order.\n\n"
        "The M5 is a car of contradictions: it can cross a continent in comfort, and it can also be a very fast car on a track. The V10 sounds like nothing "
        "else in the class. Rivals such as the Mercedes E 55 AMG are strong, but few can match its eagerness at the top of the rev range." },
    { "v12_lmr_99",
        "The BMW prototype that won Le Mans in 1999. It had a V12 engine, a carbon-fiber body built with the help of the Williams F1 team, and the sort of "
        "reliability that wins long races.",
        "In 1998 BMW teamed up with Williams to build a race car for Le Mans, called the V12 LM. It was an open two-seater with a big naturally aspirated V12, "
        "and it did not go well: two cars retired within four hours because of a suspension fault. The team went back to the drawing board.\n\n"
        "The result was the V12 LMR. The aerodynamics were improved, and the suspension was fixed. The car won the Sebring 12 Hours in March 1999, a good test "
        "run. In June two cars were entered at Le Mans, and the one driven by Joachim Winkelhock, Pierluigi Martini and Yannick Dalmas took the overall "
        "victory.\n\n"
        "The other car led for much of the race before it had to retire. In 2000 the LMR ran in the American series that runs beside Le Mans, and won two "
        "races. It was a short career, but the Le Mans win made it a lasting entry in the records." },
    { "z4_30i_03",
        "BMW's new roadster for 2003, with a controversial shape and a smooth straight-six. The Z4 replaced the Z3, and it was a more serious sports car than "
        "its predecessor.",
        "The Z4 was drawn by Chris Bangle's design team, and it had creased and sculpted surfaces that were unlike anything BMW had done before. Some people "
        "loved it and others didn't, but nobody ignored it. Like the Z3, it was built in South Carolina, for sale on both sides of the Atlantic.\n\n"
        "The 3.0-liter inline-six makes about 230 horsepower and drives the rear wheels. It is a smooth and torquey engine, and with a six-speed manual it "
        "gives lively performance. The body is stiffer than that of the Z3, with a lower center of gravity, and the front and rear axles carry nearly the same "
        "weight. The suspension is firm but comfortable.\n\n"
        "What it gave drivers was the engagement the Z3 had lacked, with sharper turn-in and more grip. It is a roadster for someone who likes to drive, and "
        "who wants a car with a bit of an attitude." },
    { "buick_gnx_87",
        "The last Grand National, with a hand-built turbo V6 and a lot of black paint. Buick made only 547 GNXs, and they were quicker than the Corvettes of "
        "the day.",
        "In the 1980s Buick had a surprising reputation: its Regal Grand National was one of the fastest cars on sale in America, and it came from a company "
        "known for comfortable family cars. In 1987 it was due to be retired, and Buick decided to give it a send-off. The car was called the GNX, for Grand "
        "National Experimental.\n\n"
        "The work was done by ASC and McLaren, who knew a lot about turbos. The 3.8-liter turbo V6 was fitted with a ceramic-wheel turbocharger and a bigger "
        "intercooler, and a revised computer. The factory rated it at 276 horsepower, which many observers thought was low. Under the black body the rear "
        "suspension was revised to cope.\n\n"
        "It reached 60 mph in about 4.7 seconds and covered the quarter mile in 13.4 seconds, times that matched exotic cars. Every car was numbered, and "
        "owners tend to keep them in good shape. The GNX remains the most sought-after Buick of its era." },
    { "buick_special_62",
        "Not a factory car at all, but a show-winning custom built from an old Buick. The Special Bu'Wicked took the Gran Turismo award at the SEMA show in "
        "2003, and its builders are listed as Ted and Sue Richardson.",
        "The Buick Special was a modest two-door coupe in 1962, with handsome lines and little in the way of speed. A car like this would have been sold to "
        "families. For the project, the car was rebuilt from the frame up, with every mechanical part restored or replaced.\n\n"
        "The new frame came from Art Morrison, a respected maker of chassis for hot rods. A roll cage is built into the cabin and attached to it. The engine is "
        "a 455-cubic-inch Buick V8 with aluminum heads and a centrifugal supercharger, and it works with a six-speed manual gearbox and a Ford-style rear axle. "
        "Power figures were not published here, so none are given.\n\n"
        "SEMA is the big trade show for the American performance and custom business, held in Las Vegas every year. A prize there means that the car has been "
        "built to a high standard. This one shows that an old, gentle coupe can be made into a serious machine without losing its looks." },
    { "exp_speed8_03",
        "Bentley's winner at Le Mans in 2003, the company's first victory there in over seventy years. The Speed 8 is a closed prototype built on the know-how "
        "of Audi, a sister company in the Volkswagen Group, which owns Bentley.",
        "Between 1924 and 1930 Bentley took five victories at the great French endurance race, in the days of the Bentley Boys, and then left racing. When the "
        "company came back in 2001 as part of Volkswagen Group, the task was to rebuild the name in a hurry, and it called on Audi's racing know-how to do it. "
        "The car was designed and run from England, with help from Joest, the team behind Audi's wins.\n\n"
        "The Speed 8 has a carbon-fiber structure with a roof, unlike the open Audi R8, and it uses a twin-turbocharged V8 of about 4.0 liters from the Audi "
        "family. It is painted dark green, as Bentley racers were in the 1920s, and built to run for twenty-four hours.\n\n"
        "In 2003 the Speed 8s finished first and second at Le Mans. The winning crew was Tom Kristensen, Rinaldo Capello and Guy Smith. It was Bentley's first "
        "victory in the race since 1930, and the team retired the car soon after." },
    { "patent_motor_wagen_886",
        "The first car in the history books, with a single-cylinder engine behind the seat. Karl Benz applied for a patent on his Motorwagen in 1886, and it "
        "carried a driver at about the speed of a trotting horse.",
        "Karl Benz had been building stationary gas engines in Mannheim, and he wanted a vehicle that was designed around its engine, not a carriage with an "
        "engine added. The Motorwagen is a light three-wheeler with a tubular steel frame, a single wheel at the front and wire wheels with solid rubber tires. "
        "Benz applied for the patent on January 29, 1886.\n\n"
        "The engine is a four-stroke single, mounted horizontally at the back, with a large flywheel that spins flat. It makes less than one horsepower, uses "
        "an electric ignition with a coil, and cools by evaporating water. A leather belt turns the drive to the rear wheels. The top speed is about 10 mph.\n\n"
        "The first long trip was made in 1888 by Benz's wife, Bertha, who drove with her two sons from Mannheim to Pforzheim without telling her husband. She "
        "bought fuel from a pharmacy, cleared a fuel line with a hat pin and asked a blacksmith to fix a chain. It proved that a car could go further than the "
        "test track." },
    { "motor_carriage_886",
        "The Daimler Motor Carriage was a horse carriage with an engine fitted. Gottlieb Daimler and Wilhelm Maybach made it in 1886, the same year Karl Benz "
        "patented his car, and the two inventors worked separately.",
        "Daimler and his partner Maybach ran a small workshop at Cannstatt, near Stuttgart, and they were working on a light, fast gasoline engine that could "
        "be fitted to anything. They had already put one in a wooden motorcycle in 1885. In 1886 they took a four-wheeled horse carriage and installed an "
        "engine in it instead of a horse.\n\n"
        "The result looks just like a horse-drawn carriage, with four wheels and a bench seat, and no horse. The engine is a small, upright single-cylinder, "
        "running at much higher speeds than the slow gas engines of that time. It sits at the back and drives the rear wheels through a belt and gearing. Top "
        "speed was a bit above 10 mph.\n\n"
        "Where Benz designed a whole new vehicle, Daimler took an existing one and changed how it moved, and both ideas turned out to be right. Within a "
        "decade, the two inventors' companies were selling cars, and in 1926 they merged to form Daimler-Benz." },
    { "cusco_impreza_03",
        "A four-door Subaru built to race in a class meant for coupes. The Cusco Impreza ran in the GT300 class of Japan's national GT series in 2003, and it "
        "was allowed by special permission.",
        "Subaru had dropped the Impreza coupe, and the GT rules were written for two-door cars, so a sedan should not have qualified. Cusco, a Japanese tuner "
        "and parts maker, and Carroser, the race preparation shop, asked Japan's motorsport authorities for approval to run the four-door car. The request was "
        "granted.\n\n"
        "The work went into the chassis, body, suspension and aerodynamics, much of it using Cusco parts, while Subaru Tecnica International, the company's "
        "racing division, tuned the engine for strong acceleration out of corners and for durability. For 2003 the rules freed the gearbox location, so the car "
        "moved to a transaxle that combined the gearbox and rear differential in one unit. That improved the balance.\n\n"
        "Its flat-four boxer engine sits low in the car, which helps the center of gravity. With drivers Katsuo Kobayashi and Tatsuya Tanigawa, the car "
        "collected points in several races in 2003." },
    { "cien_dmv_02",
        "Cadillac's show car that looked like a Le Mans prototype with license plates. The Cien appeared in Detroit in 2002 with a V12, and it was never put "
        "into production.",
        "Cadillac had spent years as a maker of large, soft sedans, and the Cien was a signal that the company wanted to change its image. It was shown at the "
        "Detroit show in 2002, and the name is Spanish for one hundred, from Cadillac's centennial. The wedge shape with sharp edges looked like a cross "
        "between a racing car and a stealth fighter.\n\n"
        "The engine is a 7.5-liter V12 called the XV12, quoted at 750 horsepower. It would shut off some of its cylinders to save fuel when the car was "
        "cruising, which was unusual at the time. The body and structure are made of carbon composite, and the wheels are huge, 19 inches in front and 21 at "
        "the rear.\n\n"
        "It was a concept car, built to show an idea, and the figures are claims, not tested numbers. Cadillac used its sharp-edged styling on later cars, and "
        "the Cien itself stayed on the show stand. Nobody could buy one, but plenty of people wanted to." },
    { "c12_03",
        "A Corvette rebuilt by Callaway into a different car. The C12 has its own body panels, a tuned V8 and the sort of price tag you would expect on a "
        "European exotic.",
        "Callaway is a company from Old Lyme, Connecticut, with a long history of improving Chevrolets, and it was known for turbocharged Corvettes in the "
        "1980s. The C12 took the C5 Corvette as a starting point, and went much further than before. It was announced in 1999 and went on sale in 2000.\n\n"
        "The Corvette's chassis is strong, and Callaway kept it, but the body is new. The shapes are smoother and more European, and it looks quite unlike a "
        "Corvette. The LS1 V8 is tuned to about 430 horsepower, with a six-speed manual gearbox, large Alcon brakes and 19-inch wheels. Inside, it has its own "
        "trim.\n\n"
        "Every C12 was built to order, so it was expensive. The performance was impressive, with a top speed of around 190 mph, and Callaway claimed it as the "
        "fastest convertible of its day. It is a rare chance to see an American company showing its own ideas of how a sports car should look." },
    { "caterham_7_fb_02",
        "A tiny British sports car with a motorcycle engine. The Caterham Seven Fire Blade takes the 1950s Lotus Seven idea and fits it with the engine from a "
        "Honda superbike, and it weighs less than 400 kg.",
        "The Seven started as a Lotus design in 1957: a light frame, an open body and not much else. Caterham took over production in the 1970s and kept the "
        "car going. Several engines have been fitted over the years, and the Fire Blade is the most extreme.\n\n"
        "Its engine comes from the Honda Fireblade, a 900 cc four-cylinder motorbike, and it makes around 140 horsepower. It is small and light, and fits near "
        "the front bulkhead. With a car weighing under 400 kg, the weight-to-power ratio is better than that of most supercars.\n\n"
        "The Fire Blade has no roof, no doors worth the name and not much of anything else. What it does have is speed and response. It turns as soon as you "
        "think about it, and it sounds like a motorbike at full throttle. It is a car that shows how well lightness works." },
    { "chaparral_2d_race_67",
        "A white Texas racer built to take on Europe's endurance cars. The Chaparral 2D appeared in 1966, with a closed body, and it won the 1000 km race at "
        "the Nurburgring that year.",
        "Chaparral was the team of Jim Hall and Hap Sharp, two Texans, and its cars were famous for innovation. The 2D was based on the 2A, which had been "
        "built to American rules. To race in the world championship for sports prototypes, the car needed a new body, with different lights and a spare tire. "
        "Closed coupe styling gave it a graceful shape.\n\n"
        "The engine is a Chevrolet small-block V8 of 327 cubic inches. The suspension and the fiberglass chassis are carried over from the 2A, and the car has "
        "an automatic gearbox, with no clutch pedal. It is low and light, and was fast for its time.\n\n"
        "At the 1000 km of the Nurburgring in 1966, Phil Hill and Jo Bonnier drove it to victory against Ferrari and Porsche. Later Chaparrals added the famous "
        "high wing. It is a reminder that American teams could show up in Europe and win." },
    { "chaparral_2j_race_70",
        "A Can-Am car with a vacuum cleaner on the back. The 2J used a second engine to drive fans that sucked the car onto the track, and the rules makers "
        "banned the idea after one season.",
        "Jim Hall, a Texas oilman and racing driver, liked to try things no one else had thought of. The Can-Am series had almost no limit on power or design, "
        "so in 1970 his team built the 2J, a boxy car with skirts around the underside. A pair of fans at the rear pulled air out from beneath the car, and the "
        "pressure difference pushed it into the road.\n\n"
        "The fans were driven by their own two-stroke engine, a snowmobile unit, while a big Chevrolet V8 of about 690 horsepower drove the wheels. Sliding "
        "skirts of tough plastic sealed the gap with the ground. The car could take corners far faster than anything else, and it was widely nicknamed the "
        "sucker car.\n\n"
        "It took pole positions by large margins over the McLaren team that had been dominant. But it was fragile, and in the races the 2J broke often. For "
        "1971 the sanctioning body ruled that engines could be used only to move the car, and that was the end of it. The idea came back in racing years later." },
    { "camaro_irocz_88",
        "A one-off Camaro that a GM design chief had styled after the Ferrari F40. It was a show car that never went on sale, and it began as a test mule.",
        "The IROC-Z was a special Camaro named after the International Race of Champions, a series where drivers raced identical cars. It arrived in 1985 and "
        "was a regular part of the lineup. In 1987 GM used one as an experiment, and then it was moved to the design studio, where it served as a color sample "
        "car.\n\n"
        "Chuck Jordan, who was then the head of design at GM, decided to see what would happen if the aerodynamic ideas of the F40 were applied to an ordinary "
        "Camaro. The result has swollen fenders, a spoiler like the Ferrari's and big 18-inch wheels. The interior is retrimmed in leather from Italy.\n\n"
        "It became Jordan's own car, and a showpiece for the studio, appearing at special events. The Camaro on the showroom floor continued on its way with "
        "little change. It is a reminder that the people who design cars in Detroit have always had a taste for the exotic." },
    { "camaro_race_00",
        "A Camaro turned into a race car with a composite body. It keeps the big V8 of the road car and tunes it hard, with about 400 kg less weight to carry.",
        "The Camaro has been a regular on American race tracks ever since it was launched in 1966 to take on the Ford Mustang. This version is based on the "
        "fourth-generation car, the Camaro SS, with the 5.7-liter V8 that also drives the Corvette. Most of the racing parts are well known from the Trans-Am "
        "and other series.\n\n"
        "In race trim the engine is tuned to well over 500 horsepower. The body is a new composite shell that cuts the weight to about 1,160 kg, nearly 400 kg "
        "less than the road car. The fenders are widened to fit larger tires, and there are racing spoilers at the front and rear.\n\n"
        "The result is a car that goes fast in a straight line and corners with a lot of grip. It is not as refined as the European GT cars of the same period, "
        "but it makes up for that in power and noise, and the engine sounds wonderful at full throttle." },
    { "camaro_ss_00",
        "The fourth-generation Camaro with the same aluminum V8 as the Corvette, and a version tuned by SLP. It was the fast end of the last Camaro for a long "
        "time.",
        "The Camaro SS badge returned in 1996. It was not designed by General Motors. A tuner called SLP Engineering, who had built the Pontiac Firehawk, "
        "developed it, and General Motors sold it through its dealers. In 1998 the Camaro got a facelift, and the engine changed to the LS1, the 5.7-liter "
        "aluminum V8 from the new Corvette.\n\n"
        "The result was around 320 horsepower, plenty for a car that weighs about 3,400 pounds. SLP added a ram-air hood, functional scoops, a rear spoiler and "
        "a stiffer suspension. For buyers who wanted more, there were options such as larger Brembo brakes. The rear wheels do the driving, and the car has a "
        "six-speed manual or a four-speed automatic.\n\n"
        "The Camaro SS was cheap compared with its rivals and fast in a straight line. Its interior was plain and its handling was only average. Chevrolet "
        "stopped building the car in 2002, and the nameplate went away for years." },
    { "camaro_ss_69",
        "The Camaro in its best-loved year. The SS package turned a stylish coupe into a muscle car, and the 1969 body was restyled with a more aggressive "
        "nose.",
        "Chevrolet launched the Camaro in autumn 1966, as a 1967 model, because the Ford Mustang was selling very well. Both cars were sold as a base car that "
        "a buyer could dress up as they liked, from a plain six-cylinder coupe to a powerful V8. The Super Sport package, known as SS, was the sporty choice, "
        "and it carried a bigger engine.\n\n"
        "Engines for the SS included a 350-cubic-inch V8 and a 396-cubic-inch big-block, with different tunes. In 1969 the body was restyled with a more "
        "muscular look, a flatter nose and a bulge on the fender. The SS had a special grille and a hood with fake vents, plus stripes.\n\n"
        "The Camaro was cheaper than the Corvette and nearly as fast in a straight line, and many people bought them. The 1969 car has become a favorite of "
        "collectors. Its sheer simplicity, a pushrod V8 with a manual gearbox, is a large part of the appeal." },
    { "camaro_z28_302_69",
        "The Camaro built to go racing. Chevrolet designed the Z28 so that it could meet the rules of the Trans-Am series, and it used a 302-cubic-inch V8 that "
        "was made to fit the class limit.",
        "Chevrolet wanted the Camaro to beat the Mustang in showrooms, and racing was the way to do it. Trans-Am, a series for pony cars, limited engines to "
        "five liters. The Z28 was the production car that made the racing version eligible: it had a 302 cubic inch V8, which was a 327 block with a "
        "short-stroke crank.\n\n"
        "The engine made about 290 horsepower by the factory's rating, and a good deal more in racing form. It was a high-revving unit with a solid lifter cam. "
        "The road car could be fitted with front disc brakes and a cowl induction hood that fed cool air to the carburetor, and it wore racing stripes.\n\n"
        "Roger Penske's team ran Camaros in Trans-Am with Mark Donohue as the driver, and the car became one of the great Trans-Am racers. Z28 stayed on as the "
        "name of the performance Camaro for decades. Buyers did not always know what they had, but those who did were getting a race car with a license plate." },
    { "camaro_z28_coupe_97",
        "The fourth-generation Camaro Z28, with a 5.7-liter V8 and a six-speed gearbox. It is a fast, cheap rear-drive coupe from a time when few such cars "
        "were left.",
        "Chevrolet redesigned the Camaro for 1993, with a smoother shape and a lower nose. Underneath, many of the parts were old, and the car still had a "
        "solid rear axle. But the structure was good and the engine was strong, so the car proved faster than it looked.\n\n"
        "The Z28 uses the LT1, a 5.7-liter small-block V8 that came from the Corvette, with about 285 horsepower. A six-speed manual was standard, and the car "
        "had four-wheel disc brakes and a limited-slip differential. The base Camaro had a V6 with much less power. For 1997 there was a 30th Anniversary "
        "package, with orange stripes.\n\n"
        "The car came as a coupe or a convertible. It was often compared with the Pontiac Firebird, which shared much of its structure. As an inexpensive way "
        "of getting a V8, rear-wheel drive and a real manual gearbox, it had few rivals." },
    { "chevelle_ss_454_ls6_70",
        "The Chevelle SS with the LS6 engine, among the strongest muscle cars of the year it was built. Its 454 cubic inch V8 had a rating of 450 horsepower, "
        "which was the highest Chevrolet had ever published.",
        "Chevrolet introduced the Chevelle in 1964 as a mid-size family car. Its SS version started as an appearance package. In 1965 it became a real "
        "performance car with a 396-cubic-inch V8, and from then on the Chevelle SS was meant to be fast.\n\n"
        "For 1970 the big engines were larger: 402 and 454 cubic inches. The 454 came in two tunes. The LS5 had 360 horsepower, and the LS6 was rated at 450, "
        "with a higher compression ratio, a hotter camshaft and a bigger carburetor. In the real world it probably made more.\n\n"
        "The LS6 Chevelle was quick on the street and in drag racing. The rating of 450 hp was the highest of any engine in a car sold in America in its day. "
        "Emission rules soon cut power, and the high-compression engines went away. That makes the 1970 car a peak of the muscle car era." },
    { "corvette_cr5_00",
        "Chevrolet's factory racing Corvette, built to take on Europe at Le Mans. The C5-R began in 1999 and showed that an American car could win in the GT "
        "class against the Vipers and Porsches.",
        "Zora Arkus-Duntov, the engineer many call the Corvette's father, had always wanted to see a factory racing version of the car on the world stage. In "
        "1998 Chevrolet announced that it would be going GT racing in 1999, and the C5-R was the car. It was built by the Pratt and Miller shop, with the "
        "racing team led by Doug Fehan.\n\n"
        "It follows the shape of the C5 Corvette, but the panels are carbon fiber and the frame is stiffened. The engine began with the standard small-block "
        "and was bored and stroked to nearly 7.0 liters. Its power was around 600 horsepower. The suspension, brakes and gearbox were all made for endurance "
        "racing.\n\n"
        "It raced in the American series beside Le Mans and at Le Mans itself, and in the early 2000s it won the GTS class at Le Mans several times. Rivals "
        "included the Viper GTS-R and the Porsche 911 GT2. It was a great success for a car built on a road car's shape." },
    { "corvette_gs_96",
        "The final Corvette of the C4 generation, and the one with the sharpest small-block engine. It was named after a racing car from the 1960s and came "
        "only in blue with white stripes.",
        "The C4 Corvette appeared in 1984, and over the next twelve years it improved a great deal, with new engines and better brakes. In 1996 the C5 was "
        "rumored to be coming soon, and Chevrolet brought out a last special edition. It was called the Grand Sport, after the lightweight racing Corvettes of "
        "1963.\n\n"
        "The engine is the LT4, a 5.7-liter V8 based on the LT1 but with better heads, a hotter camshaft and a higher rev limit. It makes 330 horsepower and "
        "likes to rev. All Grand Sports have a manual gearbox. The paint is a special metallic blue with a white stripe and red marks on one fender, in the "
        "style of the old racers.\n\n"
        "Chevrolet built about a thousand. Most are coupes, and a smaller number are convertibles. Many were kept as collectibles, and the Grand Sport is "
        "regarded as the best of its generation." },
    { "corvette_l46_350_69",
        "A Corvette Stingray with the small-block 350 and an engine rating of 350 horsepower. It is an example of how a lighter engine can produce a car that "
        "feels better to drive than the big-block cars.",
        "The third-generation Corvette arrived for 1968, and its shape was based on the Mako Shark II show car, with a long nose and a curved rear end. In 1969 "
        "the Stingray name came back, and the small-block engine grew from 327 to 350 cubic inches.\n\n"
        "The L46 was the strongest small-block that year, with a rating of 350 horsepower. It is a conventional pushrod V8 with a four-barrel carburetor. The "
        "big-block option was more powerful, but the small-block weighs much less over the front wheels. As a result the car turns in quicker and feels more "
        "balanced.\n\n"
        "It is a car with a split personality. The shape is flamboyant and the engine is a classic. Its body is fiberglass, as every Corvette has been since "
        "1953, and the interior is a cozy two-seat cockpit. Drivers who preferred handling to straight-line speed often picked the 350, and the L46 was one of "
        "the better choices that year." },
    { "corvette_z06_race_63",
        "The racing option on the 1963 Sting Ray, available for a single year. Fewer than 200 were built, and with its big fuel tank and hard-working brakes it "
        "was meant to win in SCCA racing.",
        "The 1963 Corvette Sting Ray, with the new coupe and its split rear window, was an instant hit. The 1963 car was the first Corvette with independent "
        "rear suspension, and the split window lasted only that one year. The Z06 package took it further, just for the coupe. Z06 was simply the order code on "
        "the form. It included stiffer springs, bigger brakes and a 36-gallon fuel tank that took up much of the trunk. The package added a lot to the price of "
        "the car.\n\n"
        "The best engine was the fuel-injected 327 with about 360 horsepower. Chevrolet wanted to win in the SCCA Production class, and the Z06 was the tool "
        "for it.\n\n"
        "Many of these cars were raced hard, and some have been modified over the years to keep them competitive in historic racing. The Z06 name came back on "
        "the C5 Corvette decades later." },
    { "corvette_z06_00",
        "The fixed-roof Corvette made into a track car. The Z06 of 2001 had a stronger engine, a stiffer chassis and a manual gearbox only, and it ranked among "
        "the quickest cars on sale.",
        "The C5 Corvette was a big improvement on the old one, and the hardtop model that followed the convertible was a still stiffer car. Chevrolet saw that "
        "a lot of buyers liked the Z51 handling package and the manual gearbox, and it decided to go further with a limited model. It borrowed the name Z06 "
        "from the racing option on the 1963 Sting Ray.\n\n"
        "The LS6, a development of the aluminum 5.7-liter V8, gave the Z06 about 385 horsepower at first, and later versions made more. The car has stiffer "
        "suspension, wider tires, lighter parts, a titanium exhaust and a different alignment, and a six-speed manual gearbox is the only choice. It weighs "
        "about 3,100 pounds.\n\n"
        "Few cars at the price could keep up with it. It was a real sports car, and it reached over 170 mph. The Z06 stayed in the range until the C6 arrived, "
        "gaining power along the way." },
    { "corvette_zr1_90",
        "The ZR-1 was the Corvette with a Lotus-designed engine. Its 32-valve V8 made 375 horsepower, and it was the most advanced engine in an American car at "
        "the time.",
        "By the late 1980s the Corvette's body looked fine, but GM wanted a car that would impress the world. It turned to Lotus, which was owned by General "
        "Motors at the time, to design a new DOHC four-valve engine. The result was the LT5, which went into the Corvette for 1990.\n\n"
        "The LT5 had the same displacement as the standard engine, 5.7 liters, but its block is aluminum and it has four valves per cylinder and two camshafts "
        "per bank. It made 375 horsepower, against 245 for the regular car. It was built by hand at a plant in Stillwater, Oklahoma, by Mercury Marine. The "
        "body gets wider rear fenders and a new tail.\n\n"
        "The ZR-1 was very costly, almost twice the price of the standard Corvette, and GM barely made a profit on it. But for those who wanted an American car "
        "with a European engine and a lot of speed, it was a revelation. A Corvette could now outrun many exotic cars." },
    { "ssr_03",
        "A retro pickup with a retractable hardtop, built as a showpiece rather than a work truck. The SSR is a strange combination of 1940s style and modern "
        "power.",
        "Chevrolet's first all-new truck after the war, from the late 1940s, was a best-seller. When GM wanted to celebrate its pickup history, designers "
        "imagined what a hot-rodder might do with one. The SSR started as a concept car and then went on sale with the show car's looks largely intact.\n\n"
        "It has a rear-drive layout with a frame, and the engine is a 5.3-liter Vortec V8 with an aluminum block, giving about 300 horsepower. Large 20-inch "
        "wheels fill the arches, and the hardtop folds away behind the seats at the push of a button. A rigid cover keeps the rest of the bed clean, so it "
        "works like a trunk.\n\n"
        "The SSR was never meant to carry much, and the price was high. It was a car for people who wanted a conversation starter. Hot rodders had been "
        "converting old pickups for many years, and the SSR was unusual in that it came straight from the factory." },
    { "silverado_sst_02",
        "A concept pickup with Corvette hardware, shown by Chevrolet in 2002. It was a response to the Ford Lightning, and never went into production.",
        "High-performance pickups were a small, noisy niche in America, and Ford's SVT Lightning had made the biggest impression. Chevrolet's answer was the "
        "Silverado SST, a concept truck that borrowed ideas from its sports car. It was built to show that a pickup could be as fast as a sports car, and that "
        "its owner could still carry a load of lumber.\n\n"
        "The engine is a 6.6-liter V8 from the heavy-duty Vortec line, tuned to about 480 horsepower. It uses a six-speed manual gearbox from the Corvette. "
        "Instead of the usual leaf springs, there is an air suspension that can adjust the ride height, and all four brakes are vented discs with "
        "rack-and-pinion steering.\n\n"
        "Chevrolet built a milder Silverado SS for sale in 2003, but the concept itself stayed unsold. The company felt that other makers, such as Dodge, had "
        "the high end of the market covered." },
    { "_300c_05",
        "A big, square-shouldered Chrysler with a Hemi V8, rear-wheel drive and a face that was hard to miss. The 300C won North American Car of the Year for "
        "2005, and it reached the street looking nearly the same as the concept that had been shown.",
        "Chrysler had spent years making soft, forgettable sedans, and the 300 was a break from that. It arrived in 2004 with a tall, flat-sided body, a heavy "
        "chrome grille and small windows, all of which looked tough and expensive. The shape came straight from the show car, and few carmakers manage that.\n\n"
        "The platform is shared with the Dodge Magnum and Charger. The cheaper 300s have V6 engines, but the 300C gets the 5.7-liter Hemi V8, which can switch "
        "off half its cylinders when cruising to save fuel. Power goes to the rear wheels, a layout that Chrysler had abandoned for years. Many of the "
        "suspension parts come from the Mercedes E-Class, a product of the Daimler-Chrysler merger.\n\n"
        "The car sold in large numbers, and it brought back an idea of what an American sedan could look like. Its nose is often compared to those of expensive "
        "British cars. It was heavy and soft in the corners, but it was a good cruiser, and it sounded like a proper V8." },
    { "crossfire_04",
        "Chrysler's two-seat coupe built on Mercedes mechanicals. The Crossfire was assembled in Germany by Karmann, and the engine and chassis came from the "
        "SLK.",
        "The Crossfire started as a show car, and the public liked it enough that Chrysler decided to build it. This happened while Chrysler was part of "
        "Daimler-Chrysler, so the engineers could use parts from the Mercedes shelf. The production car followed in 2003, after a development period of just "
        "two years.\n\n"
        "Underneath is the SLK 320: the 3.2-liter V6 of about 215 horsepower, the gearbox, the rear axle, the suspension and the wheelbase are the same. "
        "Chrysler used larger wheels, 18-inch in front and 19-inch at the rear. The body is stiffer than the SLK, and its aerodynamics are better. It was built "
        "by Karmann, a German coachbuilder, which also made the roadster that came a year later.\n\n"
        "The car's best-known feature is a sharp line running down each side, and a tapering tail. It is quick and well balanced, but the cabin is snug and the "
        "rear view limited. For many drivers the point was to own an unusual coupe with Mercedes hardware under it." },
    { "pt_cruiser_00",
        "A small Chrysler wagon with the shape of a 1930s sedan. The PT Cruiser was a hit in the United States, and it started a small fashion for retro-styled "
        "cars.",
        "Chrysler's designers wanted something with the character of an old hot rod, but in a package that anyone could drive. The result is a tall wagon with "
        "a long nose, round fenders and a grille that looks like it belongs to a gangster movie. It uses the platform of the compact Neon, which kept the cost "
        "low and the car easy to build.\n\n"
        "In America the PT Cruiser had a 2.4-liter four-cylinder engine with about 150 horsepower. In Europe and Japan the engine was a 2.0-liter. Nobody "
        "bought it for speed. The car was bought for the way it looks and the way it feels when you sit in it: upright, with a good view out and a lot of space "
        "for luggage.\n\n"
        "Owners formed clubs, and a whole business grew around the car, with special editions every year. Later versions included turbocharged cars and a "
        "convertible. The PT Cruiser is a case of a retro car that people loved for its shape and its sense of humor." },
    { "prowler_02",
        "A factory hot rod with a V6 engine and an aluminum frame. The Prowler of 1997 to 2002 was Chrysler's attempt at a modern 1930s roadster, and nobody "
        "else was doing anything quite like it.",
        "The idea started with a show car called the Howler, and the public loved it enough that it went into production nearly unchanged. Plymouth was "
        "supposed to sell it, but the Plymouth brand ended in 2001, and the last Prowlers carried a Chrysler badge. The car has bare front wheels, a long "
        "pointed nose and a short tail.\n\n"
        "The chassis is made of aluminum, and has no part in common with other Chrysler cars. The engine is a 3.5-liter V6 from the Chrysler range, with around "
        "250 horsepower in later cars. It sits up front, and a transaxle at the rear drives the rear wheels. Weight is only about 1,300 kg, and the car can go "
        "from standstill to 60 mph in about six and a half seconds, with a top speed near 145 mph.\n\n"
        "The Prowler was fun but impractical. It had very little trunk space, and a trailer was offered to carry the luggage. The last cars were painted a "
        "special deep red, and the car became a collectible." },
    { "_2cv_typea_54",
        "A French car designed around a few clear rules. The 2CV had to carry a farmer, a sack of potatoes and a basket of eggs across a plowed field without "
        "breaking anything.",
        "Citroen began work on a small peasant car in the 1930s, but war stopped the project. Pierre Boulanger, the company's boss, set the requirements: it "
        "should be like an umbrella on four wheels, and drive a basket of eggs across a field. The 2CV was finally shown at the Paris Salon in 1948, and a "
        "country that had little money for cars wanted it badly.\n\n"
        "The first engine was an air-cooled flat twin of 375 cc, with only a few horsepower. The 2CV name came from the tax rating, deux chevaux fiscaux. The "
        "suspension is soft and has long travel, linked front to rear, which makes the car rock and lean on corners but never feel harsh. The roof is fabric, "
        "and the seats can be taken out for a picnic.\n\n"
        "It stayed in production for more than forty years, until 1990, and for most of that time it was almost unchanged. It is not fast. Its ride is superb." },
    { "c3_16_02",
        "A small Citroen with a rounded body, shown in 2001. The C3 is a hatchback built for style, with a nod to the old 2CV, and the 1.6 is the one with the "
        "semi-automatic gearbox in this game.",
        "Peugeot and Citroen developed a new small-car platform together, and the C3 was the first car to use it. Its body has a tall roof and a short rear "
        "with a rounded shape, a design that favors looks over luggage space. The hint of the old 2CV was intended. It is about as long as a Peugeot 206 but "
        "taller, so there is room to sit comfortably.\n\n"
        "The 1.6-liter four-cylinder engine makes around 108 horsepower, and the C3 weighs about a ton. A five-speed semi-automatic gearbox, which Citroen "
        "calls SensoDrive, does the clutch work and can be shifted by the driver. The suspension has struts at the front and a twist beam at the back, and the "
        "steering is electrically assisted.\n\n"
        "The C3 is not a sports car, but the engine and gearbox let it behave like a lively hatchback. It was a hit in France, and it showed that Citroen could "
        "still build cars with personality." },
    { "c5_v6_exclusive_03",
        "Citroen's large sedan with a V6 and a suspension that floats. The C5 replaced the Xantia in 2001 and kept the hydraulic ride that has made Citroens "
        "different for decades.",
        "Until the late 1990s, Citroen gave its cars names. Under a new system the company used a letter C and a number, and the C5 was the car for the middle "
        "of the market. It is larger than the Xantia, and its design is smoother and more restrained than the old Citroen shapes.\n\n"
        "The suspension is the real story. It uses gas-filled spheres and hydraulic fluid in place of steel springs, which gives a floating ride that few "
        "makers have copied. In the C5 it was in its third version, called Hydractive 3, with an electronic brain that adjusts the damping depending on "
        "conditions. The top engine is a 3.0-liter V6.\n\n"
        "The car can cross rough roads with great calm, and in a corner it stays flat. Few drivers who like comfort and distance would complain. It is a car "
        "that rewards patience, and it shows how the French approach to engineering differed from the German." },
    { "xantia_30i_v6_exclusive_00",
        "A Citroen with a V6 engine and the famous hydraulic ride. The Xantia was a family car from France, and in this form it carried enough power for long, "
        "fast trips.",
        "Citroen introduced the Xantia in 1993, with a body styled by Bertone. It replaced the BX as the maker's mid-size car, with a long wheelbase and a "
        "five-door hatchback body. It stayed in production for eight years, which was a very good run, and most of the time Citroen kept improving it.\n\n"
        "The suspension is a variation on the hydro-pneumatic system the company introduced in the 1950s, with computer control. It keeps the body level over "
        "bumps and limits lean in corners, and it makes the car ride better than almost any other car in its class. The 3.0-liter V6, with about 190 "
        "horsepower, was the top engine, and it made the car quick on long roads.\n\n"
        "The V6 Xantia was a gentle car. It never tried to be a sports sedan, and its owners knew it. It carried them quickly and comfortably, and many "
        "remember it as the last of the traditional Citroens." },
    { "xsara_wrc_99",
        "A front-drive Citroen that beat four-wheel-drive rally cars. In 1999 the Xsara Kit Car won rounds of the World Rally Championship even though it was a "
        "smaller, less powerful class of machine.",
        "The WRC was dominated by turbocharged all-wheel-drive cars from Ford, Subaru and Mitsubishi. The Xsara was entered in the F2 class, known as the kit "
        "car category, which was for two-wheel-drive cars with a two-liter engine and few restrictions. Citroen put its efforts into engine power, which was "
        "said to exceed 295 horsepower, and a hydraulic differential.\n\n"
        "Traction was a problem on loose surfaces, so Citroen added traction control. The car was widened and given large aerodynamic parts. On tarmac, where a "
        "light front-drive car could dance, it was exceptionally fast. Philippe Bugalski drove the car to a win at the Rally of Catalunya, and the team "
        "followed it with a one-two on Corsica.\n\n"
        "The results were so surprising that the sport's governing body changed the rules to slow kit cars down. The Xsara's success was one of the great "
        "underdog stories of the year, and it pointed the way to Citroen's later success in the WRC." },
    { "xsara_vtr_03",
        "A sporty small Citroen with a modest engine and a light body. The VTR was a three-door hatchback that was fun to drive, and it was popular in rallying "
        "and club racing.",
        "Citroen introduced the Xsara in 1997 to compete in the family hatchback class against the Golf and the Astra. It came as a three-door coupe, a "
        "five-door hatchback and an estate. The VTR is the sporty trim of the three-door car, with firm springs and good handling.\n\n"
        "The 1.6-liter four-cylinder engine in this car makes about 107 horsepower after a small update in 2000, and it works with a five-speed manual gearbox. "
        "The car weighs about 1,180 kg, and the light weight made the most of the power. The nose was changed in 2000 to match the newer Citroen styling.\n\n"
        "The VTR is not a hot hatch in the sense of having great power, but its balanced handling is a pleasure. Many Xsaras went on to compete in club racing "
        "and rallies, where the cheap parts and sturdy structure were useful. It is a car that gives a lot for little money." },
    { "cizeta_v16t_94",
        "An Italian supercar with sixteen cylinders, drawn by the man who had designed the Countach. The Cizeta V16T was shown in 1988, and it was too strange "
        "and too expensive to sell in numbers.",
        "The story began with Claudio Zampolli, an Italian who sold exotic cars in California, and Giorgio Moroder, the music producer. Their name Cizeta comes "
        "from the spelled-out initials of Zampolli, C and Z. They hired Marcello Gandini, who had styled the Lamborghini Countach and the Lancia Stratos, and "
        "he drew a wedge with pop-up headlights.\n\n"
        "The V16T takes its name from its engine: a sixteen-cylinder, mounted across the car behind the cabin. It was basically two Lamborghini-derived V8s "
        "joined together, displacing about 6.0 liters and making roughly 540 horsepower. Cizeta claimed a top speed over 200 mph. The car is long and wide, and "
        "weighs a good deal.\n\n"
        "A very small number were built in Modena, and the car had a price that matched the effort. The company ended up in trouble in the mid-1990s, but cars "
        "were still made to order for a while. The V16T is best remembered as a bold, flawed attempt to make the most extreme supercar of its time." },
    { "clio_renaultsport_20_02",
        "A hot Clio with a two-liter engine, a wide body and a sharp chassis. The Renault Sport Clio of 1999 gave front-drive hatchbacks a very serious "
        "standard to follow.",
        "Renault had built hot Clios before, the 16V and the Williams, and this was the third in the line. It was the first to carry the RenaultSport badge. "
        "The three-door Clio II was widened over the wheels, given new bumpers and side skirts, and fitted with large alloy wheels from OZ.\n\n"
        "The engine is a 2.0-liter four-cylinder with variable valve timing on the intake side, tuned by MecaChrome for about 170 horsepower. A five-speed "
        "manual gearbox sends the power to the front wheels, and the suspension is a firm setup with struts in front. The car weighs a little over a ton, so it "
        "feels very quick.\n\n"
        "It has a reputation for its agility and its willingness to turn in. The chassis lets the driver play with the rear end in a way few front-drive cars "
        "allow. In Japan the Clio was sold as the Lutecia, and it was a favorite among those who liked European hot hatches." },
    { "clio_sport_v6_00 clio_sport_v6_2_03",
        "A Clio with the engine where the back seat should be. Renault Sport took the small hatchback, fitted a 3.0-liter V6 behind the front seats, and made a "
        "rear-drive car for the road.",
        "Renault wanted the hottest hatchback it could make from the small Clio, but a V6 will not fit under the hood of one. So the engineers put it in the "
        "middle, in place of the rear seats. The engine is the same 3.0-liter V6 that Renault used in its larger Laguna. The car was developed and built with "
        "Tom Walkinshaw's TWR group, in Sweden.\n\n"
        "The body was widened, with big air intakes behind the doors, and the rear wheels are wide, with a longer wheelbase than the standard Clio. The "
        "suspension was redesigned. A six-speed manual drives the rear wheels. With the engine behind the driver, the car is quick to turn, and the driver must "
        "treat the rear end with respect.\n\n"
        "The Clio V6 is a car with a sense of humor. Few people bought one, but those who did have loved it. It is one of the more extreme things that a "
        "manufacturer has done to a small family car." },
    { "clio_sport_race_00",
        "A one-make racing Clio with a V6 in the middle. The Clio V6 Trophy was made for a series in which drivers raced identical cars at famous circuits, and "
        "it was a step up from the usual front-drive Clio Cup.",
        "The Clio Cup is a series of races with identical Clios for beginners and amateurs. Some drivers wanted something more powerful than the usual "
        "front-drive hatchback, and Renault answered with a special car for the Trophy. It is the Clio V6, built for racing, with the engine behind the driver.\n\n"
        "Tom Walkinshaw Racing, a name known from the Formula 1 team Arrows, handled the work. The 3.0-liter V6 sits in the middle, with the wheels widened and "
        "the suspension redesigned for the track. Weight was reduced, and the body gained larger bumpers and a wing. It is stronger than the road car, and with "
        "so much less weight it is quick.\n\n"
        "The races were held at famous circuits across Europe, including Monaco, Estoril and the Nurburgring. They were close and often rough, and the series "
        "grew in popularity. It gave amateur drivers a chance to race a car that behaved like a proper sports racer." },
    { "dmc12_stage2_04",
        "The DeLorean with a tuned engine and a bit more speed. The DMC-12 was a short-lived sports car of the early 1980s with a stainless steel body and "
        "doors that open upward.",
        "John DeLorean was a General Motors executive who left to start his own company. The DMC-12 was built in Northern Ireland, with a chassis engineered by "
        "Lotus and a body styled by Italdesign. The frame is a steel backbone like that of a Lotus. The body is unpainted stainless steel, which gives it a "
        "unique look, and the doors are gull wings that open upward.\n\n"
        "The standard car had a rear-mounted V6 of 2.8 liters made by a French consortium, and made only about 130 horsepower. It looked faster than it was. "
        "DMC went broke in the early 1980s, after building fewer than ten thousand cars. A modern company later took over spare parts and support for the cars, "
        "and it offers a tuning program that raises the engine's power. This is the S2 version.\n\n"
        "The DeLorean is best known from a film of 1985, in which a time machine was built from one. With extra power, it finally has the speed that its shape "
        "promised." },
    { "dome_zero_78",
        "A Japanese wedge that was meant to be the country's answer to the Italian exotics, and was never allowed on the road. The Dome Zero was shown in 1978, "
        "with gull-wing doors and a low, flat body.",
        "Minoru Hayashi, a young race car builder from Kyoto, started the Dome project in 1975 with a team of engineers he had met in racing. His plan was to "
        "make a sports car for the road, which was a bold step for a small workshop. The car debuted at a motor show in 1978 and caused a stir.\n\n"
        "The Zero uses a steel monocoque with a fiberglass body made of flat surfaces. Headlights that fold away and doors that swing up like wings give it an "
        "exotic feel, and the car is very low. The engine is a 2.8-liter six-cylinder from Nissan, with about 140 horsepower, mounted behind the seats.\n\n"
        "Dome applied to the Japanese transport ministry for approval to sell the car, but approval was not given. The company tried to adapt the car for "
        "America, with bigger bumpers, but the plan was dropped when Dome decided to go to Le Mans with a prototype. The Zero never reached customers, and the "
        "name lived on in the race cars that the company built." },
    { "copen_activetop_02 copen_detachabletop_02",
        "A tiny turbocharged roadster from Daihatsu, built to fit the kei class. The Copen has a 659 cc engine, front-wheel drive and a character that is much "
        "bigger than its size.",
        "Japan's kei cars have to stay below a limit in length, width and engine size, and most makers use the rules to build small boxes. Daihatsu showed a "
        "two-seat roadster at the Tokyo show in 1999, and public response was good enough that it went into production in 2002. It is the company's first "
        "sports car in a long time.\n\n"
        "The body is stiff and light for such a small car, and it comes with good suspension, nice details and a steering wheel from MOMO, the Italian maker. "
        "The engine is a four-cylinder with a turbocharger, which delivers the maximum power allowed to a kei car, about 64 horsepower. The weight is under 900 "
        "kg, so it feels lively. Two roofs were offered: the Active Top folds away electrically, while the Detachable Top is lifted off by hand.\n\n"
        "Daihatsu also exported the Copen, to Europe and Australia from 2003. For its size and price, it is an unusually well made little car, and it is a "
        "pleasure on a twisty road." },
    { "mira_tr_xx_avar_97",
        "A kei car that went to war with the Suzuki Alto Works. The Mira TR-XX Avanzato R packed a turbocharged four-cylinder engine into a very small body, "
        "and it was a hot ticket in Japan.",
        "In the mid-1990s the Japanese kei car makers were fighting a power race. Daihatsu sold the Mira, which is known abroad as the Cuore, and in 1994 it "
        "offered the TR-XX Avanzato R as a sporting model. It was meant to beat Suzuki's Alto Works, then the benchmark.\n\n"
        "The engine is a 659 cc four-cylinder with sixteen valves and a turbocharger, an unusual layout in a kei car, since most use three cylinders. A "
        "five-speed manual gearbox was fitted, and there was a limited-slip differential and a better rear suspension with toe-control. Disc brakes at the rear "
        "were added too.\n\n"
        "On a winding road the car revved up quickly and could take most corners in fourth gear. The engine needed a rest after a hard drive, because of the "
        "cooling system's limits. It was a fun time for small cars, as makers kept raising the bar, and the Mira TR-XX is a high point." },
    { "move_cx_2wd_95 move_srxx_2wd_97 move_srxx_4wd_97",
        "Daihatsu's tall kei wagon, built to take on Suzuki's Wagon R. The first Move had four doors from the start and a roomy cabin, all inside the kei size "
        "limits.",
        "The Wagon R was a sensation in Japan in the early 1990s, and the other makers wanted a piece of it. Daihatsu's reply was the Move, launched in 1995. "
        "It stood tall and square, with more space than its size suggested, and it had four doors when the first Wagon R had only three. This was a clever "
        "selling point for families.\n\n"
        "Kei cars like this must stay under a length and width limit, and the Move used its height to win back the room. It was front-engined, with a small "
        "engine that suited the light body, and the rear seats could carry adults without much complaint.\n\n"
        "Suzuki responded by freshening the Wagon R, and Daihatsu then offered the Move with new looks and a lowered, sportier stance. The Move was a strong "
        "seller with young drivers, and it has a place as one of the cars that defined the kei wagon class of the 1990s." },
    { "move_custom_rs_lim_4wd_02",
        "A tall kei wagon with sporty clothes. The third-generation Move Custom was meant to turn heads in Japan, and the RS Limited was its top version.",
        "Daihatsu's Move had been a favorite of young buyers since the 1990s, and the generation that arrived in late 2002 had a full range of models. The "
        "Custom versions had four round headlights, which separated them from the plain Move with its long, slanted lamps. One was a luxury car in miniature, "
        "and the other was a sporty one.\n\n"
        "The RS Limited appeared in 2003 as the top model. It has HID headlights, LED brake lights mounted high up and 15-inch alloy wheels, plus a "
        "column-mounted automatic gearbox. The engines are turbocharged, and the car was offered with front or four-wheel drive. All of them are fairly quick "
        "for kei cars.\n\n"
        "It does not have the pure sporting feel of a small roadster, but it is quick and stable, and it can handle a mountain pass. Young drivers saw it as a "
        "car with style, and many of them modified it." },
    { "midget2_d_type_98",
        "A tiny work truck with a face like a frog. The Midget II of the 1990s was a one-seater with a motorcycle feel, and it could be had in many bright "
        "colors and advertising wraps.",
        "Daihatsu brought back the Midget name in 1996, a quarter of a century after the original disappeared. This time it had four wheels rather than three, "
        "for safety. It was a small cargo hauler for deliveries in narrow streets. A two-seat version came later, and a cargo version with a cab roof was added "
        "in 1997.\n\n"
        "The engine is a 659 cc three-cylinder, mounted under the driver. Power goes to the rear wheels, and the turning radius is only about 12 feet. The car "
        "is only about 110 inches long, and its payload is a modest 150 kg, enough for a day of local deliveries. Round headlights and a spare tire on the nose "
        "give it a cartoon look.\n\n"
        "Many were bought as mobile billboards, because of the personality. Production ended in 2001. The Midget II is a reminder that a truck can be fun." },
    { "midget_mp5_63",
        "A three-wheeled truck from Japan, with a single wheel at the front and a small cab. The Daihatsu Midget was a cheap workhorse for the shops and "
        "workshops of Japan's postwar boom.",
        "In the 1950s and 1960s, Japan was getting back on its feet, and small businesses needed a cheap way to carry goods. The three-wheeler was the answer. "
        "It costs less than a car, takes up little space and can turn in a narrow lane. Daihatsu built the Midget starting in 1957.\n\n"
        "The MP5 of 1963 is one of the later models of the first series. It has a very small engine under the cab, and drives the rear wheels, which sit close "
        "together at the back. The load area is a small steel bed, and the cab is a bare shell with a steering wheel.\n\n"
        "It is a car with no pretensions. It is not quick and it is not safe by modern standards, but it is part of the history of how Japan put its working "
        "people on wheels, one small business at a time. Production of the original Midget ended in 1971, and the name came back later on a four-wheeled "
        "successor." },
    { "storia_cx_2wd_98 storia_cx_4wd_98",
        "A small Daihatsu hatchback that replaced the Charade. In Europe the same car was sold as the Sirion, and Toyota sold it in Japan as the Duet.",
        "Daihatsu had the job of following the popular Charade, and the Storia was its answer in the spring of 1998. It is a compact five-door hatchback, "
        "designed and engineered by Daihatsu, which is a Toyota group company. Toyota also sold the car in Japan under its own name.\n\n"
        "The engine is a small, light DOHC unit with a fuel-injected three-cylinder layout, good for about 59 horsepower and happy to rev. A five-speed manual "
        "gearbox is standard, and a four-speed automatic was on the list. The CX trim adds comfort touches inside, including a steering wheel wrapped in "
        "leather and wood-look panels.\n\n"
        "The Storia is not fast, but it is light and handy. It does everything a small car needs to do and little more, and it does it cheaply. A newer "
        "1.3-liter engine was added in 2000 for those who wanted more speed. The car is a good example of what Japan does well in small cars: simple, honest "
        "and sensibly priced." },
    { "storia_x4_98",
        "The Storia as a rally weapon: a tiny 713 cc four-cylinder with the sound of a motorbike. Daihatsu built the X4 to dominate Japan's small-engine "
        "rallies, and it did.",
        "The standard Storia is a mild hatchback, but Daihatsu's motorsport division saw it as a base for something better. The X4, short for Cross Four, was "
        "designed to win in rallies for cars under one liter. It runs on all four wheels, which sets it apart from the cars it was based on.\n\n"
        "The engine is a 713 cc DOHC four-cylinder that makes over 100 horsepower, which is a huge figure for the size. The X4 has a forged crankshaft and "
        "pistons, a close-ratio gearbox, and a mechanical limited-slip differential at the front and rear. These are details you would expect in a racing car.\n\n"
        "It was built to win, and it did so, beating rivals again and again in the under-1,000 cc class in Japanese rallies. As a road car it is loud and "
        "small, and it is hard to drive slowly. It is a marvelous example of a manufacturer taking a boring car and making it into something unforgettable." },
    { "charger_superbee_426_hemi_71",
        "A big Dodge with a Hemi, built in the last year that Chrysler sold the engine in a road car. The Super Bee is the rarest version of the 1971 Charger, "
        "with only 22 cars built with the 426.",
        "Dodge launched the Super Bee in 1968 as a cheap high-performance model based on the Coronet. It became a favorite of young drivers with little money. "
        "By 1971 safety and emission rules were changing the market, and the Super Bee moved to the new Charger body.\n\n"
        "The standard engine was a 383-cubic-inch V8. A buyer could pay extra for the 440 or the 440 Six Pack, with three two-barrel carburetors, or for the "
        "426 Hemi, the famous engine with domed combustion chambers. 1971 was the final year that the Hemi was sold in a production car, and very few people "
        "ordered one because it cost about a third of the price of the whole car.\n\n"
        "The Super Bee wore an angry bee on its rear and a bold stripe. After 1971 the model was folded into the Charger line, and the Hemi was gone for "
        "decades. Fans cherish the car as a last stand of the old muscle era." },
    { "ram_1500_hemi_4cab_04",
        "A full-size pickup with the Hemi V8 back in it. The Ram 1500 Laramie with the Quad Cab is a work truck with the power of a sports car and the seats of "
        "a family sedan. The 1500 in the name marks the half-ton class.",
        "Dodge revised the Ram 1500 in 2003. The big news was the return of the Hemi, a 5.7-liter OHV V8 with domed combustion chambers, a name that went back "
        "to the 1950s and the muscle cars of the 1960s.\n\n"
        "It makes about 345 horsepower, which is more than the 8.0-liter V10 that the Ram had used before, a cousin of the Viper engine. Hemi pickups became "
        "popular with American buyers, who tend to see a big truck as a kind of sports car that also does the work. The Quad Cab has four full-size doors, with "
        "two rows of seats.\n\n"
        "The Laramie is the high trim level with leather, power seats and fancy wheels. The truck is available in two- and four-wheel drive, and with the big "
        "V8 it is among the quickest full-size trucks of its time. Buyers who needed more could step up to the 2500 and 3500, which also came with a Cummins "
        "diesel." },
    { "srt4_03",
        "A Dodge Neon with a turbo, a serious suspension and a big wing. The SRT-4 was a cheap, fast car that took on the Japanese sport compacts in America.",
        "The Neon was a low-cost compact that Dodge introduced in 1994, and it sold well. In 2003 Dodge's Street and Racing Technology group took the car and "
        "made a performance version. SRT is the badge that this division uses on its fastest cars, including the Viper and the Ram.\n\n"
        "Under the hood is a 2.4-liter four-cylinder with a turbocharger and about 215 horsepower, driving the front wheels. The transmission, the suspension "
        "and the brakes were all revised to cope with the power, and the car sits on 17-inch wheels. The big rear wing and the hood scoop make it clear that "
        "this is not an ordinary Neon.\n\n"
        "It could reach 60 mph in under six seconds and cover a quarter mile in the low 14s. This made it quicker than most rivals and a major force in sport "
        "compact drag racing. It was a car for those who wanted speed in a package they could afford." },
    { "viper_gts_99",
        "The Viper with a roof. The GTS coupe was Dodge's second version of its brutal sports car, with a 450-horsepower V10 and a double-bubble roof that gave "
        "it a new character.",
        "Dodge showed the Viper as a concept in 1989, with Carroll Shelby of Cobra fame taking part, and the road car followed in 1992. It had a loud engine, a "
        "huge hood and a body that reminded people of the Shelby Cobra. It had only a canvas top and plastic side curtains, and some customers found it too "
        "extreme. In 1996 Dodge brought out the closed GTS.\n\n"
        "The V10 engine displaces 8.0 liters and makes 450 horsepower, more than the roadster of that time. The fixed roof makes the body much stiffer, and it "
        "also slips through the air better. The car has strong handling and a six-speed manual gearbox is standard.\n\n"
        "Along with the coupe, Dodge brought out a racing GTS-R. The GTS gave the Viper a more grown-up image without taking away the muscle. It made Dodge a "
        "maker of supercars, whether it meant to or not." },
    { "viper_gtsr_oreca_00 dodge_viper_gtsr_oreca_00",
        "The French team that won with the Viper. Oreca ran Dodge's GTS-R in endurance racing around the world, and by 2000 it was the car to beat in the GT "
        "class.",
        "When Dodge introduced the Viper GTS coupe it also brought out a racing version, the GTS-R, with a plan to enter the big endurance races. It partnered "
        "with Oreca, a French team already known for building and running racing cars. The GTS-R was designed to race at Le Mans and the Nurburgring 24 Hours.\n\n"
        "The car keeps the 8.0-liter V10 of the road car, but tuned to well over 600 horsepower. The class rules limited modifications, so the car was not that "
        "different from the one a customer could buy. The difference was in the preparation, and a private team found it very hard to beat the works cars. "
        "Oreca eventually built the racing cars for customers.\n\n"
        "In 2000 the Oreca Vipers contested the American Le Mans Series against the Corvette C5-R and Porsche. The team had a strong year, and the cars "
        "collected many wins in the GT class on both sides of the Atlantic." },
    { "viper_gtsr_00",
        "A show car previewing the next Viper, built from the racing coupe. The GTS-R Concept of 2000 took lessons from the track and put them into a design "
        "for the road.",
        "Dodge had learned a lot from racing the GTS-R coupe, and it turned out to be a more serious competitor than people had expected. DaimlerChrysler "
        "wanted the next Viper to be a leader. This show car is a closed coupe with the 8.0-liter V10, tuned for the street at close to 500 horsepower.\n\n"
        "It uses the same basic structure as the Viper coupe, but the shape is new, and it points toward the next-generation car. Many of the ideas on the show "
        "car came out again on the new Viper that arrived in 2003. The racing GTS-R of the time was a related car, and it carried on the track.\n\n"
        "Because it is a concept, it is a car about ideas. Nobody could buy it, and its figures are not those of a road-tested model. In the game it works as a "
        "way to try the Viper's look and power with a modern shape." },
    { "viper_srt10_03",
        "A bigger Viper with a bigger engine. The SRT10 of 2003 has an 8.3-liter V10 that makes 500 horsepower, and it kept the Viper's reputation as a car "
        "that does not forgive carelessness.",
        "The first Viper was a rough machine with a long hood and no roof worth the name. In 2003 Dodge redesigned it entirely, with a new frame and "
        "suspension, and called it the SRT10 after the division that built it. The shape was refined, and a folding soft top was a big improvement on the old "
        "roof.\n\n"
        "The V10 grew from 8.0 to 8.3 liters, and power rose from 450 to 500 horsepower. Dodge liked to call the performance triple five hundred, since torque "
        "is about 500 pound-feet as well. A six-speed manual gearbox is the only choice. Forged aluminum wheels measure 18 inches in front and 19 behind, with "
        "tires wide enough for a truck.\n\n"
        "The Viper is a car for drivers who like a challenge. It has little in the way of electronic safety nets, and when the tires break away the car needs a "
        "quick, careful hand. For the right driver there is nothing like it." },
    { "eagle_talon_esi_97",
        "A sporty coupe from Chrysler's Eagle brand, built in Illinois in partnership with Mitsubishi. The Talon ESi is the non-turbo, front-drive version of a "
        "car better known for its turbo models.",
        "In the 1980s Chrysler and Mitsubishi set up a joint factory in Normal, Illinois, called Diamond-Star Motors. It built a sporty coupe that was sold "
        "under three names: the Mitsubishi Eclipse, the Plymouth Laser in earlier years and the Eagle Talon. Eagle was a brand that Chrysler created after "
        "buying American Motors.\n\n"
        "The ESi has a 2.0-liter DOHC four-cylinder engine producing about 140 horsepower. It is a front-wheel-drive car with a five-speed manual gearbox. It "
        "has the same swooping body as the turbo models, the fastest of which had all-wheel drive, but a simpler and lighter drivetrain.\n\n"
        "It does not have the performance of the turbo cars, but it is an attractive coupe with lively handling and low running costs. For people who liked the "
        "look and wanted a coupe that was cheaper, it was a good buy. It is a reminder of how much American drivers took to Japanese-engineered cars." },
    { "fpv_f6_typhoon_04",
        "An Australian Ford sedan with a turbocharged six that keeps up with the V8s. The F6 Typhoon was made by FPV, the company that builds the fast Falcons.",
        "Ford Performance Vehicles, a joint venture between Ford Australia and the British firm Prodrive, makes special versions of the Falcon sedan. "
        "Australians like V8s, so the idea of putting a turbocharged straight-six in a Falcon was a bit of a gamble. The car arrived in 2004 on the BA body.\n\n"
        "The engine is the Falcon's 4.0-liter six with a turbocharger, an intercooler and a lot of work to make it strong. It makes around 350 horsepower and a "
        "huge amount of torque. It drives the rear wheels through a manual gearbox, and the suspension and brakes were upgraded to suit.\n\n"
        "The F6 Typhoon proved that the six could keep pace with the V8s of Holden and its own sibling, the GT. It was quick and refined, and it showed that "
        "Ford could build a performance sedan for the Australian market without a V8." },
    { "fpv_gt_04 fpv_gt_no_stripe_04",
        "Ford's big V8 sedan for Australia, built by FPV. The GT was the model for buyers who wanted the traditional recipe: a V8 up front, rear-wheel drive "
        "and plenty of room.",
        "Ford Performance Vehicles is the Australian company that tunes Falcons for the street, in partnership with Prodrive of England. The GT badge goes back "
        "to the 1960s, when Ford built a special sporting Falcon, and FPV has used it for its V8 cars.\n\n"
        "The engine is a 5.4-liter V8 with around 350 horsepower, in the BA Falcon body. It sends its power to the rear wheels through a manual gearbox. The "
        "car has a sports suspension, large brakes and unique wheels, with a hood scoop and rear spoiler to show what is inside.\n\n"
        "The GT competes with the performance Holdens, and fans of each make argue over it. For many Australians, the V8 sedan is the national car, and the FPV "
        "GT is a hot form of it. Weekend racers and Bathurst fans keep that image alive, in a country that does not like to give up its V8s." },
    { "_500_f_65 _500_l_69 _500_r_72",
        "Italy's tiny people's car of the 1950s and 1960s. The Fiat 500 has an air-cooled engine behind the rear seat, and it is about as small as a car can be "
        "and still carry four.",
        "The Nuova 500 appeared in 1957, designed by Dante Giacosa, who had also drawn the Topolino. Italy was getting richer but most families still could not "
        "afford a full-size car. Fiat made a car that could be bought on a modest salary and parked almost anywhere. It was an instant success, and it stayed "
        "in production until the mid-1970s.\n\n"
        "The engine is a small air-cooled two-cylinder, mounted in the back and driving the rear wheels. There is no radiator and no water to freeze. The car "
        "is under three meters long and weighs only about 500 kg, so even a tiny engine moves it along. Inside there is space for two adults in front and small "
        "ones behind.\n\n"
        "Everyone in Italy seemed to have one, and Abarth turned them into little racers. It is not fast, but it is nimble and brilliantly simple. The car sat "
        "in front of countless apartment blocks, and almost every Italian family knew someone with one." },
    { "barchetta_gd_00",
        "A small Fiat roadster that is all about fun. The Barchetta, whose name means little boat, has front-wheel drive, a 1.8-liter engine and a light body.",
        "Fiat is known for sensible small cars, and the Barchetta was a sporty surprise when it arrived in 1995. It is a two-seat convertible with classic "
        "roadster proportions, and its design recalls the small open sports cars Italy has loved for decades. The shape under the nose looks like the bow of a "
        "boat, which gave it its name.\n\n"
        "The engine is the 1.8-liter four-cylinder from the Punto HGT, with around 130 horsepower. Despite front-wheel drive, the car steers well and has a "
        "taut suspension that limits body roll. It weighs just over a ton and goes from rest to 62 mph in about nine seconds. The small dimensions make it easy "
        "to place on narrow roads.\n\n"
        "The Barchetta was revised in 2003. It is not especially fast, but with the top down it is pure pleasure. It proved that Fiat could still build a car "
        "that made drivers smile." },
    { "coupe_turboplus_00",
        "A front-wheel-drive Fiat coupe with a five-cylinder turbo and a shape nobody could ignore. The Coupe, with its odd headlights, was one of the fastest "
        "front-drive cars of the 1990s.",
        "Fiat's Coupe appeared in 1993, and it was a surprise. It had curved fenders, a strong shoulder line and headlights that looked like eyes. Chris "
        "Bangle, later famous as BMW's design chief, drew the body when he worked at the Fiat design center. The interior was done by Pininfarina.\n\n"
        "The first engines were four-cylinder, but in 1997 the car gained a five-cylinder with twenty valves. The turbo version makes about 220 horsepower and "
        "plenty of torque. The Turbo Plus is the sporty trim, and it is the only one with a six-speed gearbox. It has a limited-slip differential and big "
        "brakes. A front-drive car with this much power is a handful, but Fiat managed it well.\n\n"
        "It was one of the quickest front-drive cars of the time, and it was cheaper than most rivals. It has become a cult favorite for its shape and engine "
        "note." },
    { "panda_super_ie_90",
        "A box on wheels designed by Giugiaro, built to be cheap, tough and useful. The Panda stayed in production for more than twenty years, and it was loved "
        "for it.",
        "Fiat introduced the Panda in 1980 to give people a simple car that cost little. Giorgetto Giugiaro designed it, and he later said it was among the "
        "best jobs of his life. The body is flat and square, with a lot of glass, and a rear seat that can fold or come out altogether.\n\n"
        "Inside it is almost bare. The dashboard is a plain shelf, and the seats are like folding chairs. The i.e. in the name stands for iniezione "
        "elettronica, electronic injection, which was added to the 1.0-liter engine. It makes about 44 horsepower, which is enough for the car's weight, and "
        "the gearbox has just a few ratios.\n\n"
        "The Panda sold across Europe, and a four-wheel-drive version won a loyal following. It remained in production until 2003, long after most cars of its "
        "age were gone. The new Panda that followed had to live up to a very hard act." },
    { "punto_hgt_abarth_00",
        "A sporty Fiat Punto with the scorpion badge. This version carried Abarth's name on the body and a 1.8-liter engine that likes to rev, and it came only "
        "as a three-door.",
        "The second-generation Punto came out in 1999, the year Fiat celebrated its hundredth birthday. It is an everyday small car, and the HGT was the hot "
        "three-door, with the Abarth emblem on its flanks. The scorpion is the mark of Carlo Abarth, the Austrian-born tuner who made small, light, quick Fiats "
        "for the racing circuits of Europe.\n\n"
        "Abarth had become a part of Fiat's racing division by then, but in Japan there were many fans of the old badge. The HGT Abarth has a 1.8-liter "
        "four-cylinder engine with 130 horsepower, a firm five-speed gearbox and stiffer suspension. The engine pulls willingly, and the whole car has a "
        "spirited feel.\n\n"
        "The shape is sharply cut, like a block that has been chiselled. It was only offered as a three-door car. Fans of Abarth in Japan did not mind, because "
        "the scorpion was what they wanted." },
    { "escort_wrc_98",
        "The 1998 Escort World Rally Car was Ford's last Escort in the championship: a turbocharged four-wheel-drive hatchback, steady, quick and a little old.",
        "Ford had been in rallying for decades, and through the early 1990s its weapon was the Escort RS Cosworth, a turbo four-wheel-drive car with a wing "
        "like a tea tray. It won rounds in 1993, its first season, and then the wins dried up as the Japanese teams improved. For 1997 the rules created the "
        "World Rally Car, which let a maker rework a family model heavily, and Ford answered with an Escort built to that recipe.\n\n"
        "The 1998 version kept the formula. A 2.0-liter turbocharged four makes roughly 300 horsepower and sends it through permanent four-wheel drive, under a "
        "body widened to cover bigger wheels. The rear suspension, long the weak point, was reworked over the winter. Nobody could fix the age of the basic "
        "design, and the Focus was already being drawn.\n\n"
        "Juha Kankkunen, a four-time world champion, drove it with Bruno Thiry in the second car. Neither won a rally in 1998, but Kankkunen collected points "
        "round after round and finished high in the drivers' standings. In 1999 the Focus took over." },
    { "focus_rs_02",
        "A turbocharged Focus with 212 horsepower, a limited-slip front axle and blue Recaro seats, built by Ford's performance group as a short run of road "
        "cars.",
        "By 2001 the Focus was winning rallies and selling in huge numbers, and Ford's performance people in Europe wanted a road car to carry the RS badge. "
        "Those two letters had meant fast Fords since the Escort RS1600 of the early 1970s. The new one went on sale in 2002 in limited numbers with a plain "
        "goal: make a front-drive Focus as quick as front-drive can be.\n\n"
        "The 2.0-liter Duratec four gets a turbocharger and an intercooler and makes 212 horsepower. All of it goes to the front wheels, which is where the car "
        "is clever. A Quaife limited-slip differential helps pull the nose out of corners, and the springs, dampers and brakes were reworked. The wheels are "
        "18-inch, and the seats are Recaros in a blue you can see from across a parking lot.\n\n"
        "On the road it is fast, loud and busy in your hands, with the front tires working harder than any front tires should. Torque steer comes with the "
        "deal, and owners will tell you about it with a grin." },
    { "focus_wrc_99",
        "Ford's rally weapon for 1999 won the Safari and Portugal in its first season with Colin McRae, and carried the Focus name onto the world stage.",
        "The Escort had carried Ford through the 1990s, but by 1998 it looked tired. For 1999 the company built a World Rally Car from the new Focus, a small "
        "five-door hatchback that was already selling well in Europe. Starting from a family hatchback was the whole idea of the World Rally Car rules, and the "
        "Focus was stiff and well packaged enough to take the strain.\n\n"
        "The engine is a 2.0-liter turbocharged four, held to roughly 300 horsepower by the air restrictor the rules require. It sits across the nose as in the "
        "road car, but the gearbox behind it runs lengthwise, a layout meant to balance the weight better. Drive goes to all four wheels. Peugeot's 206 used a "
        "similar scheme, and the two cars fought for years.\n\n"
        "At its first rally scrutineers objected to the water pump and Ford had to change it in a hurry, but the car was quick from the start. McRae won the "
        "Safari, one of the roughest events in the calendar, and then Portugal. Ford kept the Focus in rallying for years afterward." },
    { "focus_st170_jp_03",
        "Ford's Focus ST170 is a sensible hatchback with a 2.0-liter engine that revs, a six-speed gearbox and one job: to be fun on an ordinary road.",
        "Ford's hot Focus of the time was the turbocharged RS, which was loud, rare and a handful. The ST170 was the friendlier kind of fast. It came from "
        "Ford's Special Vehicle Engineering team, who took the regular Focus and gave it a sharper engine, tighter suspension and a closer-ratio gearbox, and "
        "named it ST170 after its output in metric horsepower.\n\n"
        "That output comes from a 2.0-liter Duratec four with variable valve timing, about 168 horsepower in the usual terms, with no turbocharger. The "
        "six-speed manual has short ratios, and the wheels are 17-inch with low-profile tires. The Focus has an unusual rear suspension, a multilink design "
        "Ford calls Control Blade, and it gives the car the calm and grip that made the standard model a handling reference in its class.\n\n"
        "The ST170 lives off its chassis, not its engine. It turns in eagerly, holds its line and keeps its manners over bad roads." },
    { "ford_gt_lm_sp2_04",
        "A Gran Turismo Le Mans race car built on the production Ford GT, with a carbon body, a rear wing and the supercharged V8 turned up. It never raced in "
        "real life.",
        "The Ford GT of 2004 was a gift to the company's hundredth birthday, a modern car modeled on the GT40 that won Le Mans four years running in the 1960s. "
        "It was hard to look at one and not want to see it back at the 24 Hours. The Gran Turismo team did the next best thing and built one for the game, a "
        "Ford GT turned into a Le Mans GTS racer.\n\n"
        "It follows the real car's layout closely. A supercharged 5.4-liter V8 sits behind the cockpit and drives the rear wheels, and the structure is an "
        "aluminum space frame with double wishbones at each wheel. The racing version has a carbon fiber body shell, a big rear wing, more power and a racing "
        "six-speed gearbox.\n\n"
        "This is a car of the imagination, not a factory entry, so it has no race history of its own. What it has are the right ancestors and an imagined "
        "class, Le Mans GTS, where the Corvette C5-R and the Viper GTS-R once fought." },
    { "ford_gt_concept_gulf_02",
        "A Gran Turismo Le Mans version of the 2002 Ford GT concept, in the pale blue and orange that Gulf Oil put on the GT40s that won at Le Mans twice.",
        "Ford showed the GT concept in January 2002, a low, wide coupe that quoted the GT40 of the 1960s in every curve and was meant to mark the company's "
        "centenary in 2003. Visitors loved it. The Gran Turismo team loved it as well, and gave it a racing treatment for the game: a Le Mans car, painted the "
        "way the most famous GT40s were.\n\n"
        "Those colors belonged to Gulf, the oil company whose sponsorship made John Wyer's cars look as they did. The blue and orange GT40 won Le Mans in 1968 "
        "and again in 1969, in both years with the same chassis. Painting a modern Ford in that scheme tells you at once what it is meant to remind you of.\n\n"
        "The car exists only in the game. Ford turned the concept into the production Ford GT, but this racing version was never built by the company, so there "
        "are no lap records or results to quote." },
    { "ford_gt_concept_dmv_02",
        "Ford showed this low, wide coupe in Detroit in 2002 as a new GT40, a prototype for the company's hundredth anniversary that the public wanted built.",
        "The GT40 won Le Mans four years in a row, from 1966 to 1969, and for decades nothing Ford made quite measured up to it. Then, early in 2002, the "
        "company came to the Detroit show with its answer: a car that copied the old coupe's proportions, with a mid-mounted engine, a hood of curves and doors "
        "that cut up into the roof, just like the 1960s car.\n\n"
        "It was a concept, which means a styling statement first, and the technical side was left loose. Ford spoke of a V8 behind the seats and an aluminum "
        "structure, and promised a production version. Promises of this kind often fade, but in this case the company kept its word, and the concept was "
        "followed by a road car of the same name in 2004.\n\n"
        "The crowds at the show were loud about wanting it, and Ford had a hard time saying no. The company's centenary in 2003 gave the project a date to aim "
        "for." },
    { "gt40_race_69",
        "This is the Gulf-liveried Ford GT40, chassis 1075, which won Le Mans in 1968 and again in 1969 after a duel that was settled only at the finish.",
        "Ford wanted to win Le Mans, and in 1963 it first tried to buy Ferrari. Enzo Ferrari refused, so Ford went racing instead. It bought the plans of a "
        "British coupe, the Lola GT, and built a team in England around it. The car was called the GT40 because it stood only 40 inches tall. The first cars "
        "had a V8 of about 4.7 liters from Ford's own passenger cars, in a steel monocoque with suspension like a formula car's.\n\n"
        "Ford's big 7.0-liter Mark II won Le Mans in 1966 and the Mark IV in 1967. For 1968 the rules banned both, and the small Mark I became the car to have, "
        "running a 5.0-liter engine. John Wyer's team ran it in Gulf blue and orange. Chassis 1075 won in 1968 with Pedro Rodriguez and Lucien Bianchi at the "
        "wheel.\n\n"
        "In 1969 the same car won again, driven by Jacky Ickx and Jackie Oliver. At the start Ickx walked to the car instead of running, to protest the sprint "
        "across a live track, and he still won, by about 120 meters, over a Porsche 908. It was the fourth Le Mans victory in a row for the GT40." },
    { "ka_01",
        "A tiny, rounded three-door hatchback from Ford's European arm in the late 1990s: 1.3 liters, front-wheel drive, and a face that nobody who saw it "
        "forgot.",
        "Ford of Europe wanted a small car below the Fiesta, and it asked its designers to make it fun to look at. The Ka was shown in Paris in 1996. It sits "
        "on a shortened Fiesta chassis and was built in Spain. The shape was an early full use of what Ford called New Edge design, with sharp creases pressed "
        "into smooth surfaces and wheels pushed out to the corners.\n\n"
        "The car is only about 3.6 meters long. The engine is an old-fashioned 1.3-liter four with pushrods, making about 60 horsepower, and since the Ka is so "
        "light, that is enough to feel lively around town. The suspension is firm and the steering is quick, and critics who expected a toy found a good small "
        "car instead.\n\n"
        "Japan got the Ka in 1999, but only with a five-speed manual gearbox, and since most Japanese buyers wanted an automatic in a small car, sales stayed "
        "modest and ended in 2001. The Ka never went on sale in America." },
    { "mustang_svt_cobrar_00",
        "Ford's most extreme Mustang of its day: a stripped, track-ready car with a 5.4-liter V8, a six-speed gearbox and only 300 copies made for the year.",
        "SVT, Ford's Special Vehicle Team, made the fastest Mustangs of the decade, and the Cobra R was its top tier. The first ones, in 1993 and 1995, were "
        "built for people who raced, with no back seat, no air conditioning and no radio. They sold out almost at once. For 2000 the idea came back, now on the "
        "newer Mustang with independent rear suspension, and it was even more serious than before.\n\n"
        "The engine was a 5.4-liter V8 with twin cams per bank and four valves per cylinder, rated at 385 horsepower, far from the 4.6 of the ordinary Mustang. "
        "It drove the rear wheels through a six-speed manual. Stiff springs, a front splitter, a tall rear wing and big brakes finished a car that could be "
        "driven on the street but really wanted a track day.\n\n"
        "Ford built only 300 of them for the model year, and they cost close to twice as much as the Cobra that sat below." },
    { "model_t_tourer_15",
        "The car that put America on wheels: a 20-horsepower four with two forward gears and pedals that did the work of a shifter, built by the hundreds of "
        "thousands in 1915.",
        "Henry Ford wanted a car that an ordinary farmer could buy and fix himself, and in 1908 he made one. The Model T was tall, so it could clear ruts, and "
        "it was made of vanadium steel, which was light and tough. By 1913 Ford had moved to a moving assembly line at Highland Park, where a chassis took "
        "hours instead of days. The price fell every year, and the more it fell the more of them people bought.\n\n"
        "The engine is a 2.9-liter four-cylinder, rated at 20 horsepower. There is no clutch pedal or gear lever in the modern sense. A planetary gearbox gives "
        "two forward speeds, chosen with a left pedal, and a middle pedal selects reverse while the right one brakes. A lever on the steering column sets the "
        "throttle and spark. Cruising speed is about 40 mph.\n\n"
        "The touring car is the open, four-door body that most people picture. Colors had been offered in the early years, but around 1914 Ford settled on "
        "black, which dried fastest. Production went on until 1927, by which time about 15 million had been built, a record that stood for decades." },
    { "mustang_gt_05",
        "Ford's 2005 Mustang looked back to the fastbacks of the late 1960s, with a 300-horsepower V8 and a solid rear axle, on a platform new from the ground "
        "up.",
        "The previous Mustang had stayed on the same basic body since 1994, and by 2004 it was tired. Ford's design chief, J Mays, wanted a new one that "
        "recalled the cars of 1967 and 1968: a long hood, a short deck, three-bar taillights and a sloping roofline, all with the body widened and squared up. "
        "The all-new car arrived for the 2005 model year on a new platform. Body, chassis and engine were all new.\n\n"
        "The GT carries a 4.6-liter V8 with a single overhead cam per bank and three valves per cylinder, making 300 horsepower. It drives the rear wheels, "
        "mostly through a five-speed manual. Front suspension is by struts. At the back there is still a solid axle, located by trailing arms and a Panhard "
        "rod, a layout that is cheap, strong and good at taking torque, if less sophisticated than an independent rear.\n\n"
        "Compared with the car it replaced, the new Mustang rode better, felt tighter and was easier to live with. Next to the Pontiac GTO, a European-flavored "
        "coupe from Australia, the Mustang stayed plain old-school muscle." },
    { "rs200_rally_85",
        "Ford's Group B rally car for 1986: a mid-engined, four-wheel-drive turbo machine drawn by a Formula 1 designer, and gone almost before it began.",
        "Group B was the rally class that asked a maker to build only 200 road cars and let it make a far more extreme version for the dirt. Ford, which had "
        "long relied on rear-drive Escorts, decided that the old approach would no longer work and ordered a clean-sheet machine. The designer was Tony "
        "Southgate, whose resume included Formula 1 cars, and it shows in the proportions and the layout.\n\n"
        "The turbocharged 1.8-liter Cosworth four sits behind the seats, with the gearbox ahead of it so that the heavy parts are in the middle of the car. "
        "Four-wheel drive splits the power with a center differential. In rally trim the engine makes over 400 horsepower, in a car that weighs little more "
        "than a ton, under a light composite body.\n\n"
        "The RS200 had a short season. It took third place on its first rally, in Sweden in 1986, but then came a run of serious accidents in Group B, and the "
        "FIA decided to end the class. Ford lost its program before the car showed what it could do, and many surviving examples went on to a second career in "
        "rallycross." },
    { "rs200_84",
        "The road-going RS200, built by the hundred so that Ford's mid-engined Group B rally car could be allowed on the stages: tame to look at, wild to "
        "drive.",
        "To race in Group B, a maker had to build 200 road versions, and Ford made the RS200 for exactly that reason. It was a fresh design, not a sedan with a "
        "turbocharger, and its designer was Tony Southgate, who had worked on Formula 1 cars. Ford thought of rallying first, and the road cars were the price "
        "of entry.\n\n"
        "The engine is a 1.8-liter Cosworth four with a Garrett turbocharger, mounted behind the driver and making about 250 horsepower in road trim. The "
        "gearbox sits in front of it, which puts the weight low and central. Four-wheel drive can be set from the shift lever, with a rear-drive mode, a "
        "rear-biased mode and a locked center differential, and the body is a light plastic shell. It is small, low and almost always loud.\n\n"
        "The market for such a car was small, and Group B ended before the RS200 had a real career. So the RS200 is remembered mostly for what it was built to "
        "do." },
    { "svt_f150_lightning_03",
        "A full-size Ford pickup with a supercharged 5.4-liter V8, a lowered stance and the performance of a sports car, sold at regular Ford dealers for under "
        "40,000 dollars.",
        "Across America a pickup is where plenty of young drivers start, and plenty of them tune it. Ford's Special Vehicle Team decided to do the tuning "
        "itself and send it out with a factory warranty. The Lightning name was used for a first version in the early 1990s, and the second came out for the "
        "1999 model year, with a longer run through 2004.\n\n"
        "The recipe is straightforward. Take an F-150, lower it, stiffen the springs and fit wider wheels. Then put an Eaton supercharger and an intercooler on "
        "the 5.4-liter V8, rated at somewhere above 350 horsepower, and let it drive the rear wheels through an automatic gearbox. The result looks almost like "
        "a normal truck, apart from a deep front air dam and a stance that is slightly too low.\n\n"
        "In acceleration tests it kept up with real sports cars, and it went around a skid pad with better grip than any pickup had a right to. It also carried "
        "a load in the bed and towed a trailer. For a truck that could still haul a load, nothing else did as much." },
    { "taurus_sho_98",
        "A family sedan with a Yamaha-built V8, the Taurus SHO of the late 1990s was Ford's quiet answer to the fast sports sedans from Germany, with the looks "
        "of any other Taurus.",
        "The Taurus of 1986 was a hit, with a smooth, rounded shape that was a long way from the boxy sedans before it. In 1989 Ford added the SHO, short for "
        "Super High Output. Yamaha, better known for motorcycles, designed the engine, a 3.0-liter V6 with twin overhead cams and 24 valves, and Mazda supplied "
        "the five-speed manual gearbox. It made 220 horsepower and reached 60 mph in under 7 seconds.\n\n"
        "For 1996 the Taurus was redesigned with an oval theme, and the SHO got a bigger engine from Yamaha: a 3.4-liter V8 with 32 valves, making 235 "
        "horsepower. It came only with an automatic gearbox, which cost it some of the enthusiasm of the first car. The suspension was tuned firmer than the "
        "ordinary Taurus, but the car still looked like any other.\n\n"
        "That was the idea, and also the trouble. The SHO cost far more than a base Taurus, and shoppers who wanted a fast car wanted something that looked "
        "fast. Sales were small, and it was dropped a few years later." },
    { "formula_gran_turismo_04",
        "A car that does not exist: the Gran Turismo team's own open-wheel racer, a carbon-fiber monocoque with a V12 that spins past 18,000 rpm in the game.",
        "Real Formula cars are bound by rules and budgets, and they must be built to a fixed shape and a fixed engine formula. The people who make Gran Turismo "
        "wanted to ask a different question: what would a single-seater look like if its builders only chased speed? So they drew one for the game, and gave it "
        "the name of the series.\n\n"
        "The car rests on a carbon monocoque and uses wings front and rear, plus a large undertray with two tunnels that suck it onto the road. The engine is a "
        "3.5-liter V12 with 60 degrees between the cylinder banks, and the game's figures put it past 18,000 rpm and near 900 horsepower. The weight is about "
        "550 kg, and the electronics include traction control, anti-lock brakes and launch control.\n\n"
        "There is no real car to compare, so no history to relate and no race result. What it offers is acceleration that can reach four times the force of "
        "gravity, and, by the makers' own figures, a lap of Suzuka in about a minute and a half." },
    { "r34_gtr_v_gtcolor_pc_01 r34_gtr_v_gtcolor_01",
        "The Gran Turismo Skyline GT-R: a Nismo-tuned R34 GT-R V-spec in the game's own colors, built to show off at Japan's GT race meetings and then used by "
        "the series ever since.",
        "Gran Turismo had a booth at the Japanese Grand Touring Car Championship and wanted a car that stood for what the series is about. Nismo, Nissan's "
        "competition arm, offered one. They took an R34 GT-R that had been kept for research, a perfectly legal road car, and fitted it with parts from their "
        "S-Tune catalog.\n\n"
        "The R34 GT-R is built around a 2.6-liter twin-turbo straight-six, the RB26, with an output that Japanese makers held to 280 PS by agreement, and an "
        "all-wheel-drive system that sends torque to the front only when needed. The V-spec adds an active limited-slip differential and firmer suspension. "
        "Nismo changed the engine controller and the intake and exhaust, and added new bumpers, side skirts, a rear diffuser and an air slit in the hood.\n\n"
        "Painted in the game's livery, with GT logos along the flanks, it has appeared in every Gran Turismo since the first Concept release. It has also been "
        "given as a prize, and a scale model of it was once sold." },
    { "gathers_civic_98",
        "A Civic Type R run by a motorcycle racer who called himself a Drider, it won the 1998 Super Taikyu title in its class by a margin of nine points.",
        "Satoshi Tsujimoto was an A-class motorcycle racer who moved to four wheels, and he made up the word Drider by mixing driver and rider. In 1998 he and "
        "Yasukichi Yamamoto entered Japan's Super Taikyu endurance series in a Civic that carried the name of Gathers, the audio brand sold by Honda dealers.\n\n"
        "The car began as an EK9, the Civic Type R that came out in August 1997, with its high-revving 1.6-liter VTEC engine and reinforced body. Even so, the "
        "production body was heavy for racing, and the first results disappointed. Honda helped by making a lighter shell for the series, and the car became a "
        "real contender.\n\n"
        "In its first five races it won three times in its class and finished second twice. At the last round, at Fuji, the car developed a broken driveshaft. "
        "Tsujimoto and Yamamoto nursed it home to fifth place, which was enough because their rivals had already stopped. That gave them the series title, nine "
        "points ahead of the next team." },
    { "vertigo_race_04",
        "A radically shaped Belgian sports car with a six-cylinder engine from Alfa Romeo, tuned for racing and fast among a very large field of touring cars "
        "in Belgium.",
        "Tony Gillet was a Belgian racing driver who set out to build the finest sports car he could put on the road. His first model, the Vertigo, appeared in "
        "1992, with a very angular body and the turbocharged 2.0-liter engine out of a Sierra Cosworth. In 1998 the car was reworked, and the engine became a "
        "3.0-liter V6 from Alfa Romeo, with 24 valves and about 217 horsepower.\n\n"
        "For racing, the V6 was tuned until it reached close to 400 horsepower, and the Vertigo entered the Belgian Touring Car Championship. It was one of the "
        "fastest cars on the grid, but the grid had around 50 entries, and fast alone did not win. At a Belgian race for the FIA sports car championship it "
        "came tenth overall and won its class against Lamborghinis, Porsches and Lotuses.\n\n"
        "For a maker this small, that was a respectable showing, and a lot of attention for a car few people have ever seen." },
    { "ginetta_g4_64",
        "A light English sports car with a fiberglass body, a tube frame and a small Ford engine, sold complete or as a kit and loved by club racers.",
        "The Walklett brothers of Suffolk started building specials in the 1950s, welding tube frames around Ford parts and selling the results. The first "
        "Ginettas were a quick success with amateurs who could not afford anything finer. The G4 of 1961 was the company's best-known car, and it was made to a "
        "simple plan that anyone with a spanner could follow.\n\n"
        "A steel tube frame carries a fiberglass body with a long, low nose. The engine, a small Ford four, sits up front and drives a live rear axle located "
        "by trailing arms, while double wishbones hold the front wheels. Power was modest, around 1.0 to 1.5 liters. But the G4 weighs well under half a ton, "
        "so even a modest engine gives it the quickness of a go-kart, and the steering has the feel to match.\n\n"
        "The G4 did well in club racing through the 1960s, and it kept a loyal following long after production stopped. A revived version appeared again in the "
        "1980s with the same simple recipe." },
    { "hks_d1_silvia_04",
        "A Nissan Silvia rebuilt for drift competition by the tuning company HKS, with a stroked turbo engine and its weight pushed toward the middle.",
        "Drifting became a pro sport in Japan with the D1 Grand Prix, where judges score angle, speed and line instead of lap time. HKS, a well-known maker of "
        "turbochargers and engine parts, entered the series in 2003 with its second drift Silvia. The first one had run for about a season and a half, and the "
        "team knew what it wanted to change.\n\n"
        "The Silvia is a rear-drive coupe, which suits the job, and HKS worked it over from the bare shell. Extra spot welds and a custom roll cage stiffen the "
        "body. The wheel arches are cut out to let the suspension work, the fuel tank is moved to the back of the trunk, and the radiator and intercooler sit "
        "farther back than usual, putting heavy parts nearer the center for a balance close to 50/50.\n\n"
        "The engine was stroked to 2.2 liters and fitted with turbochargers chosen for each track, giving more than 440 horsepower at its best. The car was "
        "also quick on a circuit, and could post fast lap times where its rivals could not. It was a drift car that could do the other job too." },
    { "hpa_golf_r32_04",
        "A Volkswagen Golf R32 with two turbochargers added by a Canadian tuner, winner of a Gran Turismo award, with a body that looks almost stock.",
        "The SEMA show in Las Vegas is where America's tuners and custom builders show their best work each autumn, and the Gran Turismo team gives out an "
        "award there to the car that best fits its spirit. In 2004 the Best in Show prize went to a Golf from HPA Motorsports, a Canadian company that likes to "
        "modify European cars.\n\n"
        "The base is the Golf R32 of the Mark IV generation, already a special car. It has a 3.2-liter VR6, a very narrow V6 that sits across the nose, and "
        "four-wheel drive, in a normal-looking hatchback. HPA's Stage II package adds two turbochargers, and the car makes well over 500 horsepower. Parts of "
        "the driveline were swapped for stronger ones to survive it.\n\n"
        "What sets it apart is the restraint. The suspension is lower and there are decals on the sides, but the outside and the cabin look nearly stock. To "
        "other drivers it is a Golf. That is what enthusiasts call a Q car, a plain-clothes machine that surprises people at the first green light." },
    { "ss_commodore_04",
        "An Australian family sedan with a 5.7-liter Corvette V8 under the hood, six speeds in the gearbox and a taste for burning off its rear tires.",
        "Holden is General Motors' Australian company, and its Commodore is the car most families in the country buy. It is a rear-drive sedan, built in South "
        "Australia, with a body and chassis developed locally from a European GM design. In the SS version, Holden dropped in the same kind of 5.7-liter V8 "
        "that the Chevrolet Corvette used and made a four-door car that behaved like a big coupe.\n\n"
        "The V8 makes around 330 horsepower and goes through a six-speed manual or a four-speed automatic. The suspension is independent all around, with "
        "struts at the front and semi-trailing arms at the back. Wide, low-profile tires on 18-inch wheels keep the car planted, and it settles into a gentle "
        "understeer if you push too hard. Inside there is room for five, with the comforts of any executive sedan.\n\n"
        "The SS could reach 60 mph in under six seconds and top 150 mph, enough to worry plenty of imports. Its relatives raced Ford's Falcon at Bathurst every "
        "October, and the rivalry between the two families is part of why the SS sold." },
    { "monaro_cv8_04",
        "A big two-door Holden with a Corvette engine, a rear-drive chassis and the name of a Bathurst winner. In the United States it became the Pontiac GTO.",
        "In the 1960s Australia had its own answer to the Mustang, the Holden Monaro. It was a stylish coupe with a V8, it won the local car of the year title "
        "in 1968, and it won the Bathurst 1000 that year too. When the name came back in 2001, the new Monaro caused as big a stir as the old one. It was a "
        "clean, plain two-door shape with no frills.\n\n"
        "The new car is built on the Commodore platform, which means rear-wheel drive, a front engine and a long wheelbase. The CV8 had Holden's 5.7-liter V8, "
        "borrowed from the Chevrolet Corvette, and about 330 horsepower. A six-speed manual was standard, and an automatic was offered. Suspension was "
        "independent at all four corners, with wide Bridgestone tires on aluminum wheels.\n\n"
        "It could run to 60 mph in under six seconds and handled with a neutral balance that many reviewers found better than any Holden before it. Overseas "
        "buyers noticed too. General Motors sold it as the Vauxhall Monaro in Britain and brought it to America as the Pontiac GTO, so a car from Elizabeth, "
        "South Australia, became an American muscle coupe." },
    { "hommell_rs_berlinetta_99",
        "A small French sports coupe, built by hand in a tiny factory, with a two-liter Peugeot engine behind the driver and a body shape that stopped traffic.",
        "Michel Hommell is a man of many trades: an engineer, a racing driver, a publisher of motoring magazines and the owner of a car museum in Brittany. He "
        "also built cars. The Berlinette first appeared in the early 1990s and was refined year after year until the R/S of 1997. The body was drawn by Eric de "
        "Pauw, and it is a tight, compact shape that sits very low.\n\n"
        "At just over four meters long, it is one of the smaller sports cars on the road. The engine is Peugeot's two-liter four with 16 valves, mounted across "
        "the car behind the cockpit and making 165 horsepower. A six-speed gearbox sends the power to the rear wheels, and the car weighs only about 950 kg. "
        "Struts hold the front wheels and a multilink layout the rear, with wider tires at the back than at the front.\n\n"
        "Such a light car with such a short wheelbase turns in like a kart. Production stayed tiny, with each car assembled by hand in a workshop behind the "
        "owner's home, and few people outside France have ever seen one." },
    { "_1300_coupe_9s_70",
        "Honda's air-cooled 1300 Coupe 9S was fast in a straight line, stubborn in a corner and hot enough under the hood to cook an egg, or so its owners "
        "said.",
        "Soichiro Honda believed in air cooling. Honda even built an air-cooled Formula 1 car in the late 1960s, and he pushed his engineers to bring the idea "
        "to a road car. The result was the Honda 1300, launched in 1969. Its system, called DDAC, sent air through passages inside a finely cast aluminum "
        "engine, in place of a radiator.\n\n"
        "The four-cylinder engine drives the front wheels, which was daring for the time. It had a single overhead cam and displaced 1.3 liters. The standard "
        "coupe made about 95 horsepower. The Coupe 9 added four carburetors and about 110 horsepower, a huge figure for a car of its size. The trouble was "
        "weight. The air-cooled engine came out bigger and heavier than a water-cooled one, and it sat over the front wheels.\n\n"
        "That made the car a handful in corners, with an outer front tire that gave up early and a tail that stepped out if you lifted off the throttle. "
        "Drivers learned to slow down for a bend and then rely on the engine on the way out. Sales were modest, and Honda's next small car, the Civic, used "
        "water cooling." },
    { "accord_coupe_88 accord_coupe_us_88",
        "A coupe designed in America for Americans: a sleek two-door Accord with a fuel-injected 2.0-liter engine, built in Ohio and later sent to Japan too.",
        "Honda had built Accords at Marysville, Ohio, since 1982, and it also opened a research center in California. The Accord Coupe of the late 1980s grew "
        "out of that work. The company's American side supplied the look, the engine and chassis settings and the equipment, and this was among the first "
        "Japanese cars shaped mostly for American buyers.\n\n"
        "The engine is a 2.0-liter four-cylinder with electronic fuel injection, producing a little under 120 horsepower and driving the front wheels. The "
        "suspension is a double-wishbone layout at all four corners, the same as in the sedan, which was unusual for a family car at the time. The coupe wore "
        "its own body, lower and sleeker than the sedan, with a leather interior and a Bose sound system on offer, something the American buyers asked for.\n\n"
        "The car sold well in the United States. A number were also shipped back to Japan, where buyers in love with California fashion bought them and "
        "modified them to suit. It shows how far a Japanese brand had come when its customers at home copied its American cars." },
    { "accord_coupe_exv6_6_us_03 accord_coupe_exv6_6_03",
        "A two-door Accord built in America for American tastes: a smooth 3.0-liter V6, an available six-speed manual and a ride tuned for the highway.",
        "The seventh Accord, from the early 2000s, came in two sizes. Japan kept a smaller sedan under the name, while the car sold in the United States was a "
        "size bigger, with a large coupe that Honda sold only in North America. It was longer than 187 inches and wider than 71, and it was based on the car "
        "Japan knew as the Inspire.\n\n"
        "Buyers could choose a 2.4-liter four-cylinder or a 3.0-liter V6 with around 240 horsepower. The V6 is a single-cam design, not a high-revving racing "
        "engine, but it is smooth, and in the EX it was offered with a six-speed manual gearbox that was a pleasure to use. The cabin has carbon-patterned trim "
        "and a three-spoke wheel.\n\n"
        "It is not a hard sports car. The ride is soft, the steering is light but accurate, and the car is happiest eating up highway miles. It is a "
        "traditional coupe, quiet, easy and a good choice for a long drive." },
    { "accord_euror_00",
        "A Japanese-market sport sedan with a 2.2-liter VTEC four near 220 horsepower, five gears and a stiffened chassis, taken from the Accord sold in "
        "Europe.",
        "Honda made the sixth-generation Accord for both America and Japan on a flexible platform, and the Japanese cars were smaller than their American "
        "cousins. A range of engines came with it, including a 2.0-liter VTEC four with nearly 200 horsepower, in a sedan and a wagon that Japanese families "
        "liked.\n\n"
        "In 2000 Honda added a still sportier model, the Euro-R. It came from a Type R Accord that had been sold in Europe and was named for it. Its 2.2-liter "
        "four with VTEC makes about 220 horsepower, or 100 per liter. A five-speed manual is the only gearbox, and the suspension is lowered and stiffened.\n\n"
        "On the road it is a real sports sedan, one that did not look like much. It could keep up with the better-known sports sedans of the day, and with some "
        "sports cars that cost as much, while seating four adults in comfort." },
    { "accord_euro_r_02",
        "The Accord Euro-R of 2002 put the K20A engine from the Civic Type R in a four-door body, with a six-speed gearbox and a high-revving finish.",
        "For the seventh Accord, Honda made the Euro-R a leading model, not a side project. The R badge does the job that M does at BMW and AMG does at "
        "Mercedes: it marks the fast ones. The Euro-R has the same size as the regular Accord, but its body is stiffer and its suspension is better.\n\n"
        "The engine is the 2.0-liter K20A with i-VTEC, producing about 220 PS at 8,000 rpm. That works out to some 110 PS per liter, high for any engine. For "
        "the first time an Accord has a six-speed manual, with close ratios in the upper gears that suit fast corners, and a helical limited-slip differential "
        "helps it out of them.\n\n"
        "Seventeen-inch wheels, a honeycomb grille, Recaro seats, a MOMO wheel and metal shift knobs mark the car. It looked and felt the part, a sedan that "
        "Honda meant to be enjoyed on a track as well as on the road." },
    { "arta_nsx_00",
        "The flamboyant No. 8 ARTA NSX of 2000, driven by a former Formula 1 racer and the Drift King, a favorite with the crowds in Japan's GT500 class.",
        "By 2000 the NSX that Honda had raced in the Japan GT Championship since 1997 was starting to look dated, and its rivals from Toyota and Nissan had "
        "moved on. Honda's engineers rebuilt the car. They put an extra gear between the engine and the gearbox, and used thin, compact gears like those in a "
        "formula car, so that the exhaust pipes could run along the sides and the engine could sit lower in the car.\n\n"
        "ARTA, a team that took its name from the Autobacs parts chain, gave its two drivers famous names. Aguri Suzuki had raced in Formula 1, and Keiichi "
        "Tsuchiya was known to everyone as the Drift King. For the first part of the season they drove the old 1999 car, and from the fourth race, at Fuji, the "
        "new one.\n\n"
        "They liked it. They said it turned in better, gripped harder at the back and felt like a formula car. They won straight away. After that came "
        "mechanical trouble, and the car finished the year 13th in the standings, but the team had entertained the crowds as few others did." },
    { "crx_15i_83",
        "Honda's first small sports hatchback for the street: a short, light, front-drive coupe sold as the Ballade Sports CR-X, and quick on a twisty road.",
        "In the 1960s Honda had made sports cars, but after the S800 there was nothing for the road for years. In 1983 it came back with a different idea: a "
        "sporty car based on the new Civic, with a compact body and the engine across the nose. It was sold through Honda's Verno dealerships, which is how it "
        "got the name Ballade Sports instead of Civic.\n\n"
        "It is a hatchback, with a smooth, tapered shape and a short tail. Inside, it is a two-plus-two, with a back seat that holds one adult only if they sit "
        "sideways. The 1.5-liter four, with about 110 horsepower, was not startling, but the car weighs only about 815 kg and has fresh suspension, and it "
        "feels sharper than the figures suggest.\n\n"
        "Its rivals were things like the rear-drive Toyota AE86 with a 1.6-liter twin-cam engine, and the CR-X could keep up with it. In 1984 Honda added a "
        "1.6-liter DOHC version, the Si, with about 133 horsepower, and the CR-X's reputation rose again. Many hot hatches that followed owed it something." },
    { "city_turbo2_83",
        "A tiny Honda with a turbocharger, an intercooler, flared fenders and a nickname, Bulldog, that suited both its looks and its behavior on the road.",
        "The Honda City of 1981 was a tall little car. It was only about 3.4 meters long, but it was tall enough to seat four or five adults with some comfort, "
        "an idea Honda called Man Maximum, Machine Minimum. It had round headlights, struts at both ends and a 1.2-liter engine that gave low-speed torque, "
        "though power was ordinary. A folding motor scooter, the Motocompo, was made to fit in the trunk.\n\n"
        "A turbocharged City appeared in September 1982 with about 100 horsepower. In late 1983 came the Turbo II, with an intercooler added that raised it to "
        "around 110 horsepower, and swollen fenders and a hood bulge to match. The Turbo II was made to go, and the small, light car had ample energy for its "
        "size.\n\n"
        "Young drivers took to it right away. A convertible joined the range in 1984. In Britain the car was also known for a television commercial in which "
        "the band Madness danced in front of it. The Turbo II was the hot version of a car made for the city." },
    { "civic_1500_25i_3d_83",
        "The third-generation Civic of 1983 had a low, wedge-like three-door body, and the sporty 25i version added fuel injection to a 1.5-liter engine.",
        "By 1983 the Civic name was known all over the world. For the third generation Honda wanted a basic, honest car that would sell everywhere, in three "
        "body styles: a three-door hatchback, a four-door sedan and a five-door wagon called the Shuttle. Enthusiasts looked to the hatchback, which the "
        "designers pictured as a bobsled in which the passengers all lean into a turn together.\n\n"
        "The 25i was the sporty hatchback of the new range. It carried a new 1.5-liter four, and while the other versions had about 89 horsepower, the 25i "
        "added PGM-FI fuel injection and made about 99. Bigger bumpers, halogen lamps and bucket seats were part of the package, and the cabin was organized "
        "around a large speedometer and tachometer.\n\n"
        "Honda had a surprise in store. In November 1984 the Si version arrived with a 1.6-liter DOHC engine and injection, making 133 horsepower. It was "
        "Honda's first twin-cam production engine since the S800, 14 years earlier, and it shook up the small car world in Japan. A lot of hot hatchbacks owe "
        "something to that car." },
    { "civic_1500_cx_3d_79",
        "The second Civic, nicknamed the Super Civic, was bigger and better than the first, and the 1500 CX was its sportiest three-door hatchback of all.",
        "Honda's first Civic of 1972 had made the company a force in small cars. Its successor, in 1979, kept the front-drive layout but grew in every "
        "direction: a three-door and five-door hatchback to begin with, with a sedan and a wagon following in 1980. The extra size meant more room inside. "
        "Engines were 1.3 or 1.5 liters, and all of them were four-cylinder.\n\n"
        "The CX was the sports model, the heir to the 1200RS of the first generation. It was set apart by a long list of special parts, but the heart of it was "
        "a 1.5-liter engine based on the CVCC design, which burned fuel cleanly enough to meet strict emission rules without a catalytic converter. Paired with "
        "a five-speed manual gearbox, it made about 83 horsepower.\n\n"
        "That was not much, but the car was light and quick to respond. Passing the emission laws of the time while still offering lively performance was not "
        "easy, and the CX did it. It appealed to young racers who wanted a cheap weekend car and to office workers who liked a sporty feel on the way home." },
    { "civic_sir2_91 civic_sir2_92 civic_sir2_93 civic_sir2_95",
        "The fifth-generation Civic hatchback with Honda's twin-cam VTEC engine, 160 to 170 PS from 1.6 liters, and double wishbones at each wheel. Small, "
        "light and quick.",
        "The Civic of September 1991 was called the Sport Civic. Honda was by then known as one of the best builders of front-drive cars, and the new model "
        "improved on the last in every way. Body styles were a three-door hatchback and the new Ferio sedan. Most engines used VTEC, from the economy 1.5 up to "
        "the best one.\n\n"
        "That best engine is the B16A, a twin-cam 1.6 with VTEC. It makes 160 to 170 PS, depending on the year, and revs past 8,000 rpm and gave the car a rare "
        "mix of manners and ferocity. To cope, Honda stiffened the double-wishbone suspension at each wheel. The SiR is the plain version; the SiR-II adds a "
        "leather-rimmed wheel, air conditioning and electric windows.\n\n"
        "For many drivers the EG Civic is the best one Honda ever made. It is small, light and low, the engine pulls hard at the top of the rev range and the "
        "chassis is balanced and honest. It was a common sight in one-make races and club events, and it is still a favorite of those who like to modify." },
    { "civic_r_97 civic_r_98",
        "The first Civic Type R: a 1.6-liter engine of 185 PS, Championship White paint, a red Honda badge and not much else that was soft. Built in Japan and "
        "sold only there.",
        "The sixth-generation Civic, known as the EK, arrived in 1995 and was called the Miracle Civic. It was frugal, yet it offered a VTEC engine with three "
        "stages of valve timing, and a CVT too, and it won Japan's Car of the Year award. Buyers could have a hatchback or the Ferio sedan.\n\n"
        "In August 1997 Honda added the first Civic Type R, built on the hatchback. The engine is the B16B, a 1.6-liter DOHC four with VTEC, producing 185 PS "
        "at 8,200 rpm, a remarkable output for a naturally aspirated 1.6. The body was lighter and stiffer than the standard Civic, with a lower, harder "
        "suspension, larger brakes and ABS. Recaro bucket seats, a small MOMO steering wheel and a titanium shift knob were standard.\n\n"
        "The Type R was a hit on circuits. It filled grids in one-make Civic races and took many wins in Japan's Super Taikyu endurance series, and club racers "
        "kept buying and driving it for a decade. Its small size and crisp response made it a model for every hot hatch that came after." },
    { "civic_r_01 civic_r_04",
        "A British-built Civic Type R with a 2.0-liter i-VTEC engine of 215 PS, a six-speed gearbox and a gear lever high on the dashboard. Shipped to Japan "
        "from Swindon.",
        "When the seventh-generation Civic arrived in 2000, buyers in Japan turned toward the five-door hatch and the four-door sedan, and the three-door lost "
        "its appeal. Honda still wanted a Type R, so it built one at its plant in Swindon, England, and shipped it to Japan. That is why it looks more European "
        "than other Civics, and why it is shorter and taller than the one it replaced.\n\n"
        "The engine is the K20A, a 2.0-liter four with i-VTEC. The i stands for intelligent, because it switches cam profiles at different speeds. It makes 215 "
        "PS at 8,000 rpm, and drives the front wheels through a six-speed manual whose lever sits high on the dash, close to the steering wheel. Handling is "
        "balanced, and the ride is better than the engine would lead you to expect.\n\n"
        "The Type R has a wide following among drivers who value feel over numbers. It is quick, it revs to the limit, and a front-drive car of this kind "
        "rarely steers as well. This is a Civic that likes being driven hard." },
    { "crx_sir_90",
        "The CR-X SiR combined a lightweight wedge body with Honda's new VTEC engine, 160 horsepower from 1.6 liters, and few hot hatches have done it better.",
        "The Civic family was redesigned in 1987, and with it came a new CR-X. It kept the front mask of its relatives but was a lower, wider wedge with a very "
        "low drag coefficient and a glass roof section that gave the driver a panoramic view. It sat low and wide, as a wedge should.\n\n"
        "Honda's first VTEC engine, a 1.6-liter DOHC four, arrived in 1989 in the Integra and was soon offered in the CR-X as the SiR. The idea of VTEC is "
        "simple: a second set of cam lobes with longer lift and more overlap takes over at high rpm, so the same engine is gentle at low speed and fierce at "
        "the top. It produced about 160 PS, close to 100 horsepower per liter, which would have been a racing figure not long before.\n\n"
        "To handle the power, the SiR got larger tires and brakes, and a limited-slip differential was available. On a winding road it was nearly impossible to "
        "catch, even for cars with bigger engines. Sharp and light, it was a car for drivers who knew what they were doing." },
    { "delsol_sir_92",
        "The CR-X del Sol turned Honda's sporty coupe into a two-seat targa with a roof that disappears, and the SiR kept the VTEC engine and the sharp "
        "reflexes.",
        "The old CR-X had been a hard little car, a pure driver's machine that was also twitchy and unforgiving. In the early 1990s young buyers were drifting "
        "away from sports cars, and Honda decided to change the approach. The next car would be about fun, not the last tenth of a second, and it would have an "
        "open top.\n\n"
        "The del Sol, introduced in 1992, has a removable roof panel that stows in the trunk. The top model, the Trans-top, has a roof that is stowed by an "
        "electric motor. The rear seats are gone, the car is longer than before, and it weighs more: about 1.1 tonnes for the Trans-top, compared with around "
        "900 kg for the old CR-X.\n\n"
        "What stayed was the engine. In the SiR, the 1.6-liter VTEC four makes about 170 PS and revs happily to the red line. It was not enough to bring back "
        "the fans of the old car, and the del Sol was the last car to carry the CR-X name." },
    { "castrol_nsx_00",
        "The Castrol Mugen NSX won the 2000 Japan GT Championship in the top class, using a rebuilt gearbox and engine position and careful handling of weight "
        "penalties.",
        "In 2000 Honda, Toyota and Nissan fought hard for the GT500 title. Honda's NSX team reworked the car. A V6 mounted across the car makes the body short, "
        "but the exhaust pipes from two banks of cylinders are hard to route, and until then they ran under the engine. The new plan moved them to the sides "
        "and set the engine lower, which meant shrinking the gearbox with thin gears like those in a formula car.\n\n"
        "Five teams ran the new NSX, and two of them, Castrol Mugen and Takata Dome, served as Honda's works cars. Takata Dome was the faster at first and won "
        "two races, but the series gives heavy penalties to winners, and it lost the title. Castrol Mugen, from Mugen, the tuning company founded by Soichiro "
        "Honda's son, kept its place with steady runs.\n\n"
        "Ryo Michigami drove it with Sebastien Philippe, later replaced halfway through the year by Hidetoshi Mitsusada. They handled the weight handicap that "
        "came with each win better than their rivals and took the championship." },
    { "dualnote_tmv_01",
        "A concept shown in Tokyo in 2001: a four-door hybrid sports car with a V6 for the rear wheels and electric motors for the front, and no production "
        "plans.",
        "At the 2001 Tokyo Motor Show Honda showed a car that asked what a performance sedan might be in a world of hybrids. The name Dualnote refers to the "
        "two sources of power, and also to the way the body mixes soft and hard lines. It was a concept, never offered for sale, and its job was to show where "
        "Honda might go.\n\n"
        "The drivetrain combines a mid-mounted V6 of about 3.5 liters, driving the rear wheels, with electric motors at the front, which together make it an "
        "all-wheel-drive car. The motors are supplied by Honda's IMA system, using capacitors, and they recover energy while braking. The electric part runs "
        "the car alone at low speed, and the engine joins in when you accelerate hard. Honda quoted close to 400 horsepower and good economy as well.\n\n"
        "The car has a system that sends more drive to one side or the other while cornering, and uses braking energy to help turn the car. The body is only "
        "about 4.4 meters long, yet it has four doors and real room for four people." },
    { "element_03",
        "A box on wheels made in Ohio for young people who surf, ski and bike: hose-out floor, doors that open like a barn, and an unusually plain body.",
        "Honda developed the Element in the United States, from planning to production, and put it on sale in 2003. It began as a concept car shown in Detroit "
        "in 2001 and was built at the plant in East Liberty, Ohio. The theme in the design studio was an endless summer, and the Element is a beach vehicle for "
        "people in their twenties, with a body that suggests a lifeguard stand.\n\n"
        "Getting in is easy. There is no pillar between the doors, and the rear ones hinge at the back, so the opening is wide enough to slide in a surfboard. "
        "Inside, the floor is low and flat and can be washed with a hose, and the seats and roof lining resist water. The rear seats fold or come out entirely, "
        "leaving room for two mountain bikes.\n\n"
        "Under the hood is a 2.4-liter four with i-VTEC. The Element was sold in front-drive and four-wheel-drive forms, and the latter could reach places a "
        "family sedan would not dare. It was not a quick vehicle, but few asked it to be." },
    { "fit_w_ff_01",
        "A Japanese compact with a tall body and a fuel tank under the front seats, which made room for a cabin larger than the car's shape suggests.",
        "The Honda Fit went on sale in Japan in June 2001, and within a year it led its class. Europe knows it as the Jazz. The size is modest, about 3.8 "
        "meters long, but the body is tall and the shape is simple, and the trick is in the layout: the fuel tank sits below the front seats, and the rest of "
        "the floor is free.\n\n"
        "Rear passengers get headroom that compares to a minivan's, and there is a surprising amount of cargo space. The engine is a 1.3-liter four with two "
        "spark plugs per cylinder, which Honda calls i-DSI, matched with a continuously variable automatic. It makes about 85 horsepower. A 1.5-liter followed "
        "in 2002 with 110 horsepower.\n\n"
        "The Fit won Japan's Car of the Year award, and the same car carries the Jazz name in Europe. The rear seat cushions flip up to leave a tall space for "
        "plants or a bicycle, a trick that depends on the tank layout." },
    { "hsc_concept_03",
        "Honda's HSC concept was a low, wide two-seat sports car with a V6 near 300 horsepower and cameras in place of side mirrors, a possible successor to "
        "the NSX.",
        "Honda showed the HSC at the Detroit auto show in January 2003. It was a concept car, and it looked like the NSX seen through a harder lens: a wide, "
        "low nose with angled headlamps, a sharp waistline and a tail that stopped short. The overhang at the rear is small, so the car looks more compact than "
        "Honda's production sports car.\n\n"
        "The power came from a 3.2-liter V6 rated at over 295 horsepower, which put it in the class of the best sports cars of the day. The car also had "
        "features then new to Honda. Small CCD cameras sat where mirrors normally go, and the instrument panel used what Honda called a layered display, "
        "designed to let the driver read more at a glance and keep eyes on the road.\n\n"
        "The HSC never became the next NSX, as the real NSX ended production in 2005. It remains an idea of how Honda saw a modern two-seater." },
    { "integra_r_95 integra_r_98 integra_r_99",
        "The Integra Type R was the front-drive sports car of the 1990s: a 1.8-liter VTEC engine of about 200 horsepower, honed, lightened and made to rev.",
        "The Type R badge first appeared on the NSX in 1992, and by the mid-1990s enthusiasts knew what it meant: less weight, a stiffer body and a better "
        "engine. Honda gave the same treatment to the Integra in 1995. The Integra, sold in America as the Acura Integra, was a good car, and the Type R made "
        "it the one to own.\n\n"
        "The engine is based on the 1.8-liter B18 VTEC, but every part is reworked. It has high-compression pistons, special connecting rods and double valve "
        "springs, and every port is polished. The result is 200 PS, more than 100 per liter. Engineers stiffened the body, then took out sound deadening and "
        "fitted a smaller battery and light wheels. A 1998 revision brought 16-inch wheels with five lugs, among other changes.\n\n"
        "The Integra Type R became the example of what a front-drive car can do: sharp, precise and very fast on a twisting road, and a favorite of racers and "
        "street drivers alike." },
    { "integra_r_03",
        "The fourth-generation Integra Type R of 2001 was designed as a Type R from the start, with a 2.0-liter K20A engine of 220 PS, new from the ground up.",
        "Earlier Type Rs began as a Civic or an Integra that Honda's engineers then worked over. This one was different. The fourth Integra was planned with "
        "the Type R in mind, so the chassis, body and engine could be sorted together. The goal stayed the same, with a car that was friendly in daily use, but "
        "now it was quicker and more responsive than any before it.\n\n"
        "The engine is a K20A with i-VTEC, a 2.0-liter four making 220 PS, with a light flywheel for a quick response to the throttle. A six-speed manual with "
        "close ratios and multi-cone synchronizers handles the gear changes. Struts hold the front wheels, double wishbones the back, and it was the first "
        "Honda to use Brembo brakes.\n\n"
        "On a road it is almost neutral, understeering just a little, with little body roll. Many people called it the best front-drive coupe of its time. "
        "Falling coupe sales in Japan ended its run in 2006." },
    { "integra_r_lm_01",
        "A Gran Turismo touring car built from the Integra Type R, stripped, caged and tuned close to 300 horsepower, in a form close to Japan's N1 racing "
        "rules.",
        "The fourth-generation Integra was announced in 2001, and this car is the track version that the game's makers imagined from it. It is close to the "
        "rules of the N1 class, in which production cars race with limited changes. The Integra Type R had a good record in that style of racing, including "
        "endurance events such as the Super Taikyu series.\n\n"
        "The Gran Turismo team built its version before Honda had announced a real one, so for once the game was ahead of reality. The body is the same size as "
        "the standard car, about 4.4 meters long. The 2.0-liter K20A engine is tuned for higher compression and a higher redline, to produce close to 300 "
        "horsepower.\n\n"
        "The inside is gutted except for the instrument panel, and a roll cage and racing seats are installed. The car weighs roughly a ton, which is light for "
        "a coupe. It is a front-drive racing machine in the plainest sense." },
    { "insight_mt_99",
        "Honda's first hybrid, a two-seat aluminum coupe with a one-liter three-cylinder engine and a small electric motor, built to use as little fuel as "
        "possible.",
        "The Toyota Prius of 1997 was a small sedan with a hybrid system. Honda saw it and chose another path. The Insight arrived in 1999 as a two-door, "
        "two-seat car with a low, smooth body, and its goal was to sip gasoline. It grew from a concept called the J-VX, shown at the Tokyo Motor Show in 1997. "
        "In December 1999 it became the first hybrid to be sold in the United States.\n\n"
        "The system is called IMA, for Integrated Motor Assist. A 1.0-liter three-cylinder engine with lean-burn VTEC makes about 70 horsepower, and a thin "
        "electric motor mounted behind it adds help during acceleration. Nickel-metal-hydride batteries store energy that the motor recovers when braking, and "
        "the engine shuts off when the car stops. A five-speed manual gearbox was offered. Aluminum is used heavily, and the car weighs only about 820 kg.\n\n"
        "Honda's engineers cut weight and drag in every way. By Honda's figures, fuel economy beat the Prius. Sales were small, because two seats limit a car's "
        "appeal, but the car taught Honda how to build hybrids." },
    { "life_step_van_72",
        "A Honda microvan from 1972, a short-nosed box on a mini-car chassis that looked decades ahead of its time and found very few buyers at the time.",
        "The Honda Life Step Van is a kei car, in the smallest Japanese class, based on Honda's Life sedan. It was tall and boxy, with straight horizontal and "
        "vertical lines that gave it a style of its own. Its inspiration was the practical delivery vans that Americans used, but at a scale for Japanese "
        "streets.\n\n"
        "It was a van that drove like a passenger car, with a good ride and a high roof, which gave the cabin more room than many sedans. The water-cooled "
        "engine of 356 cc sits in the front and runs smoothly for something with two cylinders. The steering wheel is large and upright, the shifter is a long "
        "lever, and the accelerator is small, which made driving one an amusing experience.\n\n"
        "Fans loved it, personalized it and later got a pickup version, but at a time when Japan was in a boom, people wanted passenger cars for the family, "
        "not cargo vans. Sales were small. The idea came back two decades later, and Honda's Step Wagon of 1996 took its name from this little van." },
    { "loctite_nsx_01",
        "The Loctite Mugen NSX wore number 1 in 2001 as the reigning champion, won the opening race and ended the season third, held back by the rules.",
        "Honda's NSX had been rebuilt for the 2000 season around a smaller gearbox, and for 2001 the team went further. The gearbox was made stronger so that "
        "it would last, and new rules about the air intake snorkel on the roof forced the aerodynamics to be redone to make up for the lost engine power. On "
        "paper the car was faster and tougher than the one that had won the title.\n\n"
        "The track told a harder story. The NSX was short of torque, and the car was slow to get out of corners. On top of that, every mid-engined car in the "
        "class had to carry an extra 50 kg. The NSX was good, and the rules asked it to give something back.\n\n"
        "Ryo Michigami and Hidetoshi Mitsusada, the pair who had finished the previous season together, won the first race. After that they were not always in "
        "the points. They finished second once, then fourth, and lost the last round, which left the Mugen car third in the championship." },
    { "mobil_nsx_01",
        "A white NSX run by Satoru Nakajima's team in 2001, a favorite with the crowds at every Japanese circuit even though it won only one race all year.",
        "Satoru Nakajima was Japan's first full-time Formula 1 driver, and after he retired he built a racing team. In 2001 Nakajima Planning entered a Honda "
        "NSX in the Japan GT Championship, in the colors of Mobil 1 oil. The car had been rebuilt the year before around a compact gearbox, and for 2001 that "
        "gearbox was made stronger.\n\n"
        "The year brought new problems. A rule on the shape of the roof snorkel cost engine power, which hurt exit speed from corners, and every mid-engined "
        "car had to carry 50 kg of extra weight. The drivers were Tsugio Matsuda, new to the series, and the German Dominik Schwager, both with experience in "
        "single-seaters.\n\n"
        "A clever pit strategy brought a win at Twin Ring Motegi in the fifth race. After that the points stopped coming, and the car ended eighth in the "
        "standings. Nobody minded much. The famous name on the roof was enough to draw fans, and they filled the stands to watch it go by." },
    { "n360_67",
        "Honda's first mass-market car, a tiny front-drive kei sedan with an air-cooled twin that came from motorcycle thinking and sold in huge numbers.",
        "Until 1967, Honda's only four-wheeled products were its S sports cars and a small truck, and the sports cars sold fewer than 30,000 units in all. The "
        "N360 was the first car that Honda aimed at the public. The car went on sale in March 1967.\n\n"
        "It broke the mold. Kei cars of that time normally used a two-stroke engine at the back. The N360 had a four-stroke, air-cooled twin with a single "
        "overhead cam, at the front, driving the front wheels. It made about 31 horsepower, climbing to 36 by the end of its life, and it was inspired by the "
        "British Mini. Putting the machinery up front left a large cabin, and the car ran straight and cool.\n\n"
        "It reached about 70 mph, with a strut front suspension, a leaf-sprung rear axle and drum brakes. Buyers loved it, and sales soon passed the Subaru "
        "360. The N360 turned a motorcycle maker into a car maker, and a version with a larger engine went to Europe as the N600." },
    { "nsx_r_02",
        "The second NSX Type R of 2002 cared more about air than power: a carbon-fiber hood and wing, real downforce and a stiffer, lighter body than the "
        "standard car.",
        "The first NSX Type R went on sale in 1992. A second one took ten years to appear. A concept was shown in Tokyo in 2001, and the road car followed in "
        "May 2002. Honda waited because the standard NSX was already so good that the next step needed new technology, not a pile of leftover parts.\n\n"
        "The engine was the 3.2-liter V6 from the later NSX, with a six-speed manual gearbox, and it was not the point. The engineers worked mostly on "
        "aerodynamics, giving the car a shape that created downforce, not lift, which is rare in a road car. A carbon fiber hood and rear wing and fixed "
        "headlights in place of the old pop-ups are the visible results, with a flat underbody below. The rest of the car was lightened and stiffened as in all "
        "Type Rs.\n\n"
        "In use the NSX Type R is an uncompromising machine, closer to a race car than a road car. It showed what a well-shaped car with moderate power could "
        "do, and its sharp response is why drivers still talk about it." },
    { "nsx_s_zero_97 nsx_s_zero_99",
        "The Type S Zero was an NSX with comforts left out and the suspension firmed up for the track, the most focused of the 1990s NSX models short of the "
        "Type R.",
        "Honda's NSX of 1997 grew a 3.2-liter engine and a six-speed gearbox. Alongside the standard car it offered two sportier versions, the Type S and, "
        "above it, the Type S Zero. The Zero is for the driver who wants to feel everything.\n\n"
        "To make it, Honda took out what a road driver might like and left what a racer would need. The car is lighter than the Type S, which was already "
        "lighter than the standard NSX, and sits on stiffer suspension, with firmer springs and dampers. It keeps the aluminum monocoque, the mid-mounted V6 "
        "with VTEC and the double-wishbone suspension all around. The cabin is plainer, and the car feels sharper because of it.\n\n"
        "What this does for the driver is easy to describe. The nose goes where you point it, the rear stays calm, and the engine screams to a high redline "
        "behind your head. It is not the Type R, which is a separate and more extreme car, but few road cars feel closer to a race car without being one." },
    { "nsx_s_97 nsx_s_99 nsx_s_01",
        "The NSX Type S is the sharper NSX: lighter, firmer and with a six-speed gearbox behind the 3.2-liter V6, for people who drove their car hard.",
        "Honda's NSX began in 1990 as a mid-engined supercar that could be driven every day. After seven years it was due for a development. In 1997 the V6 "
        "grew to 3.2 liters, a six-speed manual was fitted, and Honda introduced the Type S, a model for drivers who wanted more of the car's best qualities "
        "and less of its softness.\n\n"
        "The Type S keeps the hand-built aluminum monocoque, which had been a world first for a production car, and the V6 behind the seats with variable valve "
        "timing. The changes are in the details: firmer suspension settings, less weight and a few things taken out of the cabin. It is a short step from the "
        "standard car, but you notice it on a corner.\n\n"
        "The Type S is the NSX for winding roads. It stays comfortable enough for a long trip, and gives you a car that is more alive at the limit." },
    { "nsx_97 nsx_99 nsx_01",
        "In its second phase the manual NSX got a larger 3.2-liter V6 and a six-speed gearbox, and kept the aluminum body that had made the first one famous.",
        "When the NSX appeared in 1990 it was a surprise: a supercar from Honda that was easy to drive, reliable and comfortable. The people who built it "
        "wanted to show that a fast car need not be difficult. Ayrton Senna had helped to sort out the chassis, and Honda kept improving it through the 1990s.\n\n"
        "In 1997 the V6 of the manual cars was enlarged from 3.0 to 3.2 liters, with power still rated at 280 PS in Japan. Honda added a six-speed gearbox in "
        "place of the old five-speed. The structure is still an all-aluminum monocoque, which made it light for a car of its size, and the engine still sits "
        "behind the seats with VTEC at its heart.\n\n"
        "The NSX never matched its Italian rivals in sales, and it never tried. It was built carefully in Tochigi and kept in production for fifteen years, "
        "little changed except in detail, until Honda stopped making it in 2005. It remained an exotic car that could be parked at the supermarket without a "
        "fuss." },
    { "nsx_93 nsx_95",
        "The Honda NSX of the early 1990s: an aluminum mid-engined sports car with a 3.0-liter VTEC V6, built to beat Ferrari at being a good car to live with.",
        "Honda spent years on the project that became the NSX, a name that stood for New Sportscar eXperimental. In 1990 the company introduced a two-seat "
        "coupe with its engine amidships, the first car with an all-aluminum body structure to be produced in numbers. It was meant to match the best Italian "
        "cars in performance and surpass them in reliability and ease of use.\n\n"
        "Honda's racing experience was behind it. The 3.0-liter V6 has four camshafts and VTEC, and it makes 280 PS at over 7,000 rpm. Connecting rods are "
        "titanium, a first for a production engine. Ayrton Senna, who drove the prototype at Suzuka, urged the engineers to make the chassis stiffer, and they "
        "did. The car has double wishbones at all four wheels and could be had with a five-speed manual or an automatic.\n\n"
        "The NSX did what it set out to do. It looked low and wide, it was easy to see out of and it started every morning. Reviewers began to measure every "
        "other sports car against it." },
    { "nsx_r_01",
        "Honda showed the NSX-R Concept at the 2001 Tokyo show to tease the next Type R, a lean NSX with light carbon-fiber panels and a body shaped by the "
        "wind.",
        "The first NSX Type R, in 1992, was a lighter, stiffer NSX for people who wanted to go to the track. After that, nothing for nearly a decade. In late "
        "2001 Honda came to Tokyo with a car that looked like a promise: the NSX-R Concept, the preview of a new Type R.\n\n"
        "It follows the philosophy Honda has always used for its R cars, which is to remove weight and add rigidity. The body has lightweight panels, including "
        "a carbon-fiber hood, and a rear wing, and the shape was refined for downforce. The car is lower, with a lean, taut look.\n\n"
        "The concept was a message, and it was heard. A production NSX Type R followed in the spring of 2002, with many of the ideas on display. Show cars are "
        "often far from the real thing, but this one was close, and the people who saw it in Tokyo did not have long to wait." },
    { "nsx_r_proto_lm_01",
        "A Gran Turismo dream: the NSX Type R reworked as a Le Mans prototype, with a bored-out V6 turned around in the car, lighter and wider, and no real "
        "counterpart.",
        "Honda's NSX-R is the sharpest Japanese mid-engined sports car, but the people at Gran Turismo wanted to know how far it could go. So they started with "
        "the second Type R and pushed on, giving it a lighter body, wider tires and a very large increase in power. The car is a creation of the game, not "
        "Honda.\n\n"
        "The V6 has been bored out and tuned to scream at a very high rpm. It has also been turned lengthwise, with the gearbox placed ahead of it, the "
        "arrangement of Honda's JGTC race cars, and a shaft carries the drive back to the rear wheels. That puts the mass in the middle of the car.\n\n"
        "With this much power and grip, the car is meant to take on the great racing circuits. There is no history to read, only the possibility of what Honda "
        "could have done. In real life this Type R stays a dream." },
    { "nsx_r_proto_lm_road_01",
        "A road version of the Gran Turismo Le Mans NSX: a fantasy that asks what a Type R would be like if Honda's race car could be driven to the shops.",
        "The NSX-R Prototype LM is a car that Gran Turismo drew up, and this version is its street edition. Both start from the second NSX Type R, a lean, "
        "light car with a high-revving V6 and carbon-fiber parts. The real Type R, on sale from 2002, had a carbon fiber hood and rear wing, fixed headlights "
        "and a flat underbody; the game goes much further. The game describes its LM car with leather seats and wood trim, a nod to street use.\n\n"
        "Since the car exists only in the game, there are no official figures, and nobody has measured it against the stopwatch.\n\n"
        "Honda built nothing like it. It is a what-if on the second NSX Type R, and the only place to drive it is the game. Gran Turismo gave it a sibling, the "
        "NSX-R Prototype LM Race Car, with a race-tuned V6 and a different drivetrain layout." },
    { "odyssey_l_4wd_03",
        "A Japanese minivan with a low roof, three rows of seats and the manners of a sedan, aimed at families who did not want to feel they had given up "
        "driving.",
        "Honda made the first Odyssey in 1994 as a family car with a car-like feel. The third generation, which came in October 2003, pushed the idea further. "
        "It is 4.7 meters long and 1.8 meters wide, as big as many large vehicles, but at only about 1.55 meters tall it is low enough to fit in the multistory "
        "parking garages of Japanese cities, and it hides its size well.\n\n"
        "The engine is a 2.4-liter four with i-VTEC. The ordinary version makes about 160 horsepower, and a tuned one nearly 200. Four-wheel-drive cars have a "
        "five-speed automatic, and front-drive cars have a CVT with seven pre-set steps for manual control. All four wheels hang on double wishbones, which is "
        "a rare arrangement for a vehicle of this type.\n\n"
        "Driving it feels more like a sports sedan than a van. It pulls away smartly, turns in crisply with little roll, and still carries up to seven people "
        "in three rows. Japanese buyers took to it for the room, and for a way of carrying the family without feeling dull." },
    { "prelude_si_vtec_91",
        "The fourth-generation Prelude, built for drivers, had a cockpit-style dashboard, four-wheel steering and a 2.2-liter VTEC engine of about 200 "
        "horsepower.",
        "By 1991 the Japanese public had begun to prefer recreation vehicles over sporty coupes, but Honda built a new Prelude to keep the faith. It is shorter "
        "than the car before it, but wider, and has a lower, more aggressive stance. The pop-up headlights of the earlier cars gave way to fixed lamps, and "
        "inside, the dashboard wraps around the driver like the cockpit of a jet fighter.\n\n"
        "The engine is a 2.2-liter twin-cam four. The ordinary Si has about 158 horsepower, but the Si VTEC adds the variable valve timing that turns it into a "
        "200-horsepower engine, more than almost any front-drive rival had. A double-wishbone suspension takes care of the cornering, and Honda's four-wheel "
        "steering helps in turns. It was Honda who put it on the Prelude years earlier.\n\n"
        "It felt like a pure two-seater, though it had a back seat. The Prelude raced in Japan, including the N1 endurance series, and appealed to drivers who "
        "liked a smooth, precise front-drive coupe that had power to spare." },
    { "prelude_sir_96",
        "The fifth-generation Prelude returned to a wedge shape in 1996, and the SiR carried a 2.2-liter twin-cam four with about 200 horsepower, a good middle "
        "grade.",
        "The second and third Preludes had been very popular, the fourth less so, and Honda set out to regain the magic. The fifth went back to basics with a "
        "wedge profile and a tapering notchback tail. It looked stout, over five and a half feet wide, with a pair of angry-looking headlamps. The old pop-up "
        "lights were not brought back.\n\n"
        "All but the base Xi used the 2.2-liter DOHC four. The Si has 158 horsepower, and the SiR about 200. The SiR sits between the two, with strong "
        "performance and a relaxed manner, and it suits anyone who wants the looks and the driving feel without the specialist model above it.\n\n"
        "Drive goes to the front wheels, and the suspension is a double-wishbone layout all around, and the car handled with the balance for which Honda's "
        "coupes were known. It was an easy car to like." },
    { "prelude_s_96 prelude_s_98",
        "The Prelude Type S: a 2.2-liter VTEC four of about 217 horsepower and a clever drive system that sent extra torque to the outside front wheel in a "
        "turn.",
        "Within the fifth-generation Prelude, the Type S was the top model. Its twin-cam four made about 100 PS per liter, or around 217 horsepower, and it "
        "came with a system that Honda called ATTS, for Active Torque Transfer System. It was Honda's answer to cornering aids such as Mitsubishi's AYC.\n\n"
        "ATTS works on the front axle. In a corner it sends extra torque to the outside front wheel, which would normally be the one that struggles, and so the "
        "car turns more eagerly and does not push wide. It was an unusual idea for a front-drive car, where the engine usually drives the nose into a straight "
        "line.\n\n"
        "The idea was to let a front-drive coupe turn in more like a rear-drive one. The Type S is a driver's car in the old Honda sense, light on its feet and "
        "quick to react. It came with a five-speed manual." },
    { "prelude_sir_s_98",
        "The Prelude SiR S spec of 1998 put the stronger Type S engine into the cheaper SiR, giving more power without the full price of the top model.",
        "The fifth-generation Prelude sold in several grades. The Si had a 2.2-liter twin-cam four with 158 horsepower, the SiR made about 200, and the Type S "
        "had the strongest version, with about 217 and ATTS, a system that shifts torque between the front wheels. In 1998 Honda filled a gap in the range by "
        "introducing a model for people who wanted the Type S engine without the Type S price.\n\n"
        "That model is the SiR S spec. In essence it is a SiR fitted with the Type S power unit, without ATTS. The car keeps the wedge shape, the wide stance "
        "and the double-wishbone suspension of the family, and the engine revs hard and responds quickly. Drive goes to the front wheels through a five-speed "
        "manual gearbox, and the whole car feels light.\n\n"
        "It was a car with the heart of the best Prelude and a simple chassis that was easy to understand, and a good example of how Honda spread its "
        "high-performance parts across a range." },
    { "raybrig_nsx_00",
        "The Raybrig NSX of 2000 was number 100 in the Japan GT Championship, a car that qualified well but whose best finish in the races was fifth place.",
        "The NSX that raced in the Japan GT Championship from 1997 had been among the best cars in the series. By 2000 its rivals had improved and it had lost "
        "its edge, so Honda decided to rethink the whole machine. Engineers started with an extra gear between the output shaft and gearbox, which let the "
        "thin, compact gears of a formula car be used.\n\n"
        "That allowed the exhaust pipes to move from under the engine to the sides, and the engine to sit lower and a little further forward. Engine speed was "
        "raised, too, for a better power band. It was a long list of changes for a car that had already won, and the point of it was balance and better "
        "behavior in every kind of corner.\n\n"
        "Five teams used the new NSX in 2000, among them the Raybrig car, driven by Akira Iida and Naoki Hattori. It was quick in qualifying but disappointing "
        "in the races, and the team struggled all year. Its best result was a fifth place at the TI Circuit in the fifth round." },
    { "s2000_lm_race_00",
        "A Gran Turismo closed-cockpit racing version of the Honda S2000, with a roll cage, a 12,500 rpm limit and 320 PS, built by the game's makers.",
        "Honda's S2000 was a roadster built in the spirit of its S-series cars of the 1960s, a pure sports car. This version is not from Honda. It is a Gran "
        "Turismo creation, a Le Mans-type racer built on the same basic design, to see what the S2000 could be with the restraints off.\n\n"
        "The road car's 2.0-liter four makes about 125 PS per liter, a remarkable figure. The LM car pushes further, with 320 PS at 11,500 rpm, 70 more than "
        "the stock engine, and a limit of 12,500 rpm. It takes a lesson from Formula 1, where engines turn even faster. The platform is the S2000's, with a "
        "roll cage added and a roof fitted to close the cockpit.\n\n"
        "The S2000's open body is already stiffer than that of many closed cars, so closing it adds more stiffness than you would expect. That makes a base for "
        "a racing car, which suits a driver who knows what to do with it." },
    { "s2000_typev_00 s2000_typev_us_00 s2000_typev_01 s2000_typev_us_01 s2000_typev_03",
        "The S2000 Type V added variable-ratio steering to Honda's two-liter roadster, a system that changed how the wheel responded with speed and angle.",
        "The S2000 came out in 1999 as a plain, serious sports car with a fast-revving engine and not much else. In July 2000 Honda added a new version, the "
        "Type V. Everything that mattered stayed the same: the F20C four-cylinder engine with a 9,000 rpm redline, the six-speed gearbox, the stiff open body "
        "and rear-wheel drive. What changed was the way the car steered.\n\n"
        "The Type V has VGS, for Variable Gear ratio Steering. An electric motor in the steering system alters the ratio between the wheel and the front tires "
        "according to speed. At low speeds a small movement turns the wheels a long way, which makes tight corners and parking easier. At high speeds the "
        "steering calms down, so the car stays stable.\n\n"
        "It was a clever idea for a car that was otherwise old-fashioned in its simplicity. The goal was to make the steering fit the driver, whatever the "
        "situation. It was one of the first electrically assisted variable-ratio steering systems in a production car." },
    { "s2000_99 s2000_a_99 s2000_01 s2000_us_01",
        "A two-liter roadster that revs to 9,000 rpm, with its engine behind the front axle and a six-speed gearbox: Honda's modern idea of what a sports car "
        "should be.",
        "Honda's first passenger cars were small roadsters, the S500, S600 and S800 of the 1960s, and its engineers wanted to bring that spirit back. The S2000 "
        "arrived in 1999. It is a two-seat convertible with the engine ahead of the cockpit and the drive to the rear wheels, built around a stiff open frame "
        "that Honda called the X-bone, which was meant to feel as strong as a closed body.\n\n"
        "The engine is the F20C, a 2.0-liter four with VTEC. It makes roughly 240 to 250 horsepower, around 120 per liter, which was the highest figure for any "
        "production engine with no turbocharger or supercharger. The redline comes at 9,000 rpm. Because the engine sits behind the front axle, weight is split "
        "evenly between the front and rear. Short, firm throws make the six-speed gearbox a pleasure, and a red button on the dash starts the engine, as in a "
        "racing car.\n\n"
        "The S2000 was a sports car for people who liked to work to get the best out of it. Power is at the top of the range, so you must keep the engine "
        "spinning. It rewards that with a sound and a feel like no other car then on sale." },
    { "s2000_03",
        "The 2003 S2000 got new bumpers and lights, bigger wheels and a tidier cabin, and Honda kept all the things that made the original so good, including "
        "the sound.",
        "By 2003 the S2000 had been on sale for four years, and Honda gave it a mild refresh. Both bumpers and all the lights were new, the interior was "
        "updated and the wheels grew to 17 inches. The suspension was retuned along with them, with the aim of adding stability when the car was driven close "
        "to the limit.\n\n"
        "None of it changed the layout. The engine is still the F20C, a 2.0-liter four that makes around 250 PS and spins to 9,000 rpm. It sits behind the "
        "front wheels, which gives the car an even weight balance. The gearbox is a six-speed manual, the only choice, and the shift is still short and "
        "precise.\n\n"
        "Many drivers considered this the best version of the car. It kept the sharp response that made the S2000 famous, with a little more security at the "
        "limit, and since its looks have aged gently, it is easy to see why it kept its fans. Honda gave the S2000 no automatic, and no one asked for one." },
    { "s2000_us_04",
        "For 2004 the American S2000 got a bigger engine, 2.2 liters, with more torque low down and a lower redline, together with new bumpers and 17-inch "
        "wheels.",
        "The S2000 had been on sale in America since 2000 as a two-seat roadster with a very high-revving four. Critics praised it but pointed out that power "
        "came only at the top of the rev range, so you needed to work the gearbox to make progress. For 2004 Honda made a change to broaden the car's appeal.\n\n"
        "The engine, the F22C, grew from 2.0 to 2.2 liters. Output stayed near 240 horsepower, but torque rose and came at lower revs, and the redline fell to "
        "a little over 8,000 rpm. The car looked slightly different too, with new bumpers and lamps, the same facelift that came to other markets, and larger "
        "wheels with a revised suspension.\n\n"
        "The result was a more usable car in everyday driving, with less need to chase the redline, and yet with all the precision of the original. It is still "
        "a rear-drive roadster with a six-speed gearbox and a nearly perfect weight balance, and it still feels like no other car you can buy." },
    { "s500_63",
        "Honda's first sports car: a tiny roadster of 1963 with a motorcycle-style engine of 531 cc, four carburetors and chain drive to the rear wheels.",
        "Honda had won at the Isle of Man and in Grand Prix motorcycle racing when, in 1963, it announced a car. Soichiro Honda built a sports car first, not a "
        "sedan, partly because it flattered the company's image and partly because a small, high-revving engine could use everything the racing motorcycle shop "
        "had learned. A sports car body is also simpler than that of a sedan.\n\n"
        "The S500 is a very small two-seat roadster. Its engine is a double-overhead-cam four of 531 cc with four carburetors, making about 44 horsepower and "
        "revving higher than most car engines of its day. The power reaches the rear wheels by chains, as on a motorcycle. A short gearshift lever falls right "
        "to hand, and the driver sits low.\n\n"
        "You can drive it on the road, and at once you hear the high note of the engine. The S500 started a family of cars that shared the S in their names, "
        "and the letter has meant a sports car at Honda ever since." },
    { "s600_64",
        "The S600 enlarged the first Honda roadster to 606 cc, added power and a fastback coupe, and won its class at the 1964 Japanese Grand Prix in Suzuka.",
        "A year after the S500, Honda gave it a bigger engine. The four-cylinder, double-overhead-cam unit grew to 606 cc and rose to about 57 horsepower, "
        "still with four carburetors and a very high redline. The chain drive to the rear wheels of the first car was kept.\n\n"
        "The body stayed small and light, and there was a new option, a coupe with a fastback roof, which gave the little car a different look. The cabin is "
        "tight, the seats are low and the short shifter sits near your hand. The car feels eager from the first turn of the wheel, and revs with a thin, bright "
        "sound that people remembered.\n\n"
        "Honda took the S600 racing, and at the second Japanese Grand Prix, in 1964, it dominated the 1000 cc class. That was good publicity for a company that "
        "was new to cars. People who heard an S600 coming knew it was a Honda." },
    { "s800_66",
        "The S800 raised the little Honda roadster to 791 cc, with a top speed above 100 mph, the first Honda to reach that figure, and it stayed light and "
        "sweet.",
        "The third of Honda's S cars, introduced in 1966, grew once more. Its twin-cam four reached 791 cc and made about 70 horsepower with four carburetors. "
        "That was enough for a top speed above 100 mph, a first for a Honda and a remarkable one for a car so small. A revised S800M followed later.\n\n"
        "It went into a bend quickly and stayed in control. Low seats, a short gearshift lever and a thin, revving sound gave it the feel of a motorcycle on "
        "four wheels. Its 791 cc was the largest engine of the three S cars. It was a roadster or a coupe, and both were light and nimble.\n\n"
        "The S800 was the peak of the line, and it stayed in production until 1970. Honda's attention turned to small family cars, and it would be decades "
        "before an S-badged sports car came back. Many say the S2000 is the true descendant of this car." },
    { "s800_rsc_68",
        "Honda's racing service club tuned the S800 into a 100-horsepower, five-speed race car that won in its class and sometimes beat cars with twice the "
        "displacement.",
        "When Japan held its first Grand Prix at Suzuka in 1963, car racing had truly begun in the country. Honda joined the second race, in 1964, with the "
        "S600, and it ruled the class for 1000 cc machines. In 1965 it created the Racing Service Club, based at the Suzuka circuit, to prepare cars for "
        "customers who wanted to race.\n\n"
        "The club took the S800 and went further. They bored out the double-overhead-cam four from 791 to 845 cc, fitted special pistons and larger "
        "carburetors, and raised output from about 70 to roughly 100 horsepower. The standard four-speed gearbox gave way to a five-speed, and the weight fell "
        "from about 720 to 660 kg with a roll bar fitted. It could still reach over 124 mph.\n\n"
        "In its class it was unbeaten. In some races it embarrassed bigger cars of 1,600 and 2,000 cc. A good number of young drivers who later became stars "
        "began their careers in an S800." },
    { "takata_dome_nsx_03",
        "In 2003 the NSX turned its engine lengthwise, put the gearbox in front of it and ran a propeller shaft past the cylinder block to a rear differential, "
        "all to centralize the weight.",
        "The Japan GT Championship changed its rules for 2003, and Honda changed the NSX. The V6 had been mounted across the car, but now it was turned to "
        "point forward, with the gearbox bolted on its nose. The power flowed through the gearbox and then along a shaft that ran beside the block to the "
        "differential behind the engine.\n\n"
        "It was a complex layout, chosen to put the mass in the middle of the car and improve how it turned. But new rules brought a flat floor, which made the "
        "NSX touchy and left a narrow range of useful settings, and a heavy weight penalty on mid-engined cars hurt the car in the early races.\n\n"
        "Engineers rushed to find more power, and a new engine arrived for the second half. It worked. Ryo Michigami and Sebastien Philippe took the Takata "
        "Dome car to victory in the fifth round, and another NSX won the sixth. The car had recovered, and it showed what Honda's engineers could do when they "
        "had to." },
    { "today_g_85",
        "The Today of 1985 was Honda's return to the smallest class: a one-box kei car with a two-cylinder engine, a huge windshield and room for four.",
        "Honda had stopped building kei cars in 1974 and returned after ten years. The new car, called Today, followed the company's idea that people should "
        "have more room and machinery less. The shape is one clean sweep from the nose up over the glass, with a wheel at each extreme corner, a wheelbase of "
        "about 7.5 feet and a tall body.\n\n"
        "The engine is a small 545 cc overhead-cam two-cylinder with about 31 horsepower, mounted at the front, and the car is front-drive. Struts hold the "
        "front wheels and a simple torsion beam the rear, both compact. Its windshield was bigger than any rival's and was cleaned by one wiper on a double "
        "arm, a new idea then. A floor shaped like a bathtub makes space inside.\n\n"
        "At first the Today was sold only with a commercial license plate. A passenger version came in 1988 with a three-cylinder engine, and in 1990 the "
        "headlights became rectangular and the engine grew to 660 cc. It was a kei car done properly." },
    { "z_act_70",
        "The Honda Z of 1970 took the N360's running gear and put a sporty coupe body on it, with a slanted windshield and a rear window that opened like a "
        "hatch.",
        "After its first kei car, the N360, Honda wanted something with a more adventurous look. The Z used the same floor and mechanicals but carried a new "
        "body: a long, sloping nose, a raked windshield and an unusual rear window with black trim that some called underwater goggles. The glass opened "
        "upward, so the car served as a two-door wagon.\n\n"
        "The engine is a 354 cc air-cooled overhead-cam twin, as in the N360, in a car that looked like a small sports coupe. It was sold as a four-seater, but "
        "the nose is long and the cabin short, so the rear seats were for children or emergencies. The suspension was firmer than the N360's for sportier "
        "handling, and most versions had drum brakes.\n\n"
        "The ACT was one of five trims, aimed at active drivers. At the top, the GS, was the first kei car with a five-speed gearbox, and it also had discs up "
        "front and radial tires. In late 1971 the Z moved to the Life platform and a water-cooled engine, and the air-cooled car was gone." },
    { "accent_wrc_01",
        "Hyundai's first World Rally Car: a turbocharged, four-wheel-drive Accent built in Germany for the 2000 to 2003 seasons. It earned points, but never "
        "won a rally.",
        "Hyundai came to the World Rally Championship late. In the late 1990s it chose its small Accent hatchback as the base for a proper World Rally Car, and "
        "the work was done by its own engineers in Germany, who treated the three-door body as little more than a starting point.\n\n"
        "The rules of the class let a maker take a car that sold in large numbers and rebuild it. Under the Accent's plain skin sit a turbocharged 2.0-liter "
        "four, a sequential gearbox and four-wheel drive with adjustable differentials. Every car in the class had to breathe through an air restrictor, so "
        "power was held to roughly 300 horsepower. Short and light, the Accent suits tight stages.\n\n"
        "It ran from 2000 to 2003. The team scored regular points and had good moments on the stages, but the Accent never won a rally, and Hyundai left the "
        "championship after 2003. In the game it is a chance to drive a works machine from a maker that was still learning the sport." },
    { "clix_concept_01",
        "A 2001 show car from Hyundai's design studio in Frankfurt: a low four-seat coupe with all-wheel drive, a roof in four pieces that could vanish under "
        "the seats, and a pickup bed behind them.",
        "Hyundai wanted to show that it could do more than cheap sedans, and it gave its European design center in Frankfurt the job of drawing a sports car. "
        "The result, the Clix, appeared at the Frankfurt Motor Show in 2001. It is a concept, so there was never a version to buy.\n\n"
        "The idea was a car for two lives. As a coupe it looks long, low and fast. Press a button and six small electric motors fold and slide the glass roof "
        "panels away, which turns it into a targa or a full convertible. Then comes the party trick: the whole roof can be stowed beneath the seats, leaving an "
        "open bed at the back for luggage, or a mountain bike.\n\n"
        "Power came from a 2.2-liter four-cylinder with direct fuel injection, working through a sequential six-speed gearbox and driving all four wheels. "
        "Hyundai did not build it for sale, but the Clix told the world that the company had ambitions beyond the economy class." },
    { "hcd6_concept_01",
        "A 2001 concept from Hyundai: a small mid-engined roadster with a big V6 behind the seats, a face like an open mouth and a single giant dial in front "
        "of the driver.",
        "Hyundai's HCD series was a line of show cars, each one a way to test what the public would accept from a company then known mostly for low prices. The "
        "sixth, the HCD6, made its public bow at the Chicago show in 2001. It is a concept car, and Hyundai never put it on sale.\n\n"
        "The size is close to that of the Mazda Roadster, but the design is much louder. The front and rear are both wide openings with large bumpers that seem "
        "to float inside them. The headlights have glassy reflectors, and the tail repeats the front, so that from a distance it is hard to tell which end is "
        "which.\n\n"
        "Behind the two seats sits the 2.7-liter V6 from the Tiburon, turned across the car and tuned to roughly 215 horsepower. It drives the rear wheels "
        "through a six-speed manual. Inside, everything is round and simple, with controls that stay out of the driver's way and one giant dial to read." },
    { "coupe_27_v6_01 tiburon_gt_v6_01",
        "The second-generation Hyundai sport coupe, called Tiburon in America and Coupe in many other markets. With a 2.7-liter V6 up front and the front "
        "wheels driving, it was a lot of shape for the money.",
        "Hyundai's earlier coupes, the Scoupe and the first Tiburon, had mild engines and pleasant bodies. By 2001 the company wanted something that looked and "
        "felt closer to the Europeans, and it asked for a new design with a low nose, a wide stance and sharply cut flanks. The Tiburon name, Spanish for "
        "shark, fit it well.\n\n"
        "The top model carries a 2.7-liter V6 with four valves per cylinder, giving roughly 170 to 180 horsepower, depending on the market. Power goes to the "
        "front wheels through a five-speed manual or a four-speed automatic. The chassis is stiffer than that of the older car, with struts at the front and a "
        "multi-link layout at the rear, and the brakes are bigger.\n\n"
        "It is not a sports car in the sense of an Elise or an S2000, and no one at Hyundai claimed so. What it offers is a shape that turns heads, a V6 that "
        "sounds better than a four, and a price that undercut almost every rival in 2001. For a young buyer with a small budget, that was reason enough." },
    { "infiniti_fx45_dmv_02",
        "The Infiniti FX45 began as a 2001 Detroit show car and became a real crossover: a 4.5-liter V8 under a low, sharp-faced body, with sports sedan "
        "handling and a stiff ride.",
        "Nissan's designers were told, in the early 2000s, to make Infiniti look like something other than a rebadged Nissan. They answered with the FX "
        "concept, shown at the Detroit show in 2001. Its low roof, big wheels and long hood divided opinion, but visitors liked it, and soon afterward it went "
        "on sale much as shown. The name here is the concept's; the one on the road is the FX45.\n\n"
        "The platform came from the Skyline and its front-midship layout, which puts the engine behind the front axle. In the FX45 that engine is a 4.5-liter "
        "V8 with more than 300 horsepower, and it sends power to all four wheels through a five-speed automatic. A smaller FX35 with a V6 sat below it in the "
        "lineup.\n\n"
        "Its designers called it the Bionic Cheetah. It is the opposite of a tall, soft family wagon: the body is low, the wheels are huge, and the steering is "
        "quick. The price of that was a firm ride and not much cargo space, but the buyers it was aimed at did not mind." },
    { "infiniti_g20_20te_90",
        "The Infiniti G20 was a compact sports sedan with a four-cylinder engine and front-wheel drive, the cheapest way into the brand when Infiniti was still "
        "new in America.",
        "Infiniti opened for business in the US in 1989 with only two models, and both were expensive. The G20 came a little after, and it was a different kind "
        "of car: a Nissan Primera, the compact sedan made for Japan and Europe, with a new badge and a nicer interior. It aimed at small German sedans, a class "
        "that was growing then.\n\n"
        "Under the hood is the SR20 two-liter four, a twin-cam engine with a reputation for revving freely and lasting a long time. It makes about 140 "
        "horsepower in this trim. Power goes to the front wheels through a five-speed manual or a four-speed automatic. The suspension is firmer than most cars "
        "in its price range, and the steering has more feel than many sedans of its time had.\n\n"
        "Reviewers liked the way it drove and wished it had more power. The Primera it came from raced in touring car series in Europe, which is not a bad "
        "pedigree for the entry model of a luxury brand." },
    { "infiniti_g35_coupe_03",
        "Infiniti's G35 Coupe is a Skyline in disguise: a rear-drive two-door with a 3.5-liter V6, built to take sales from BMW and Mercedes in America.",
        "The Skyline had been a Japanese car for decades, with a few exceptions. In 2001 Nissan decided to sell its latest version abroad as an Infiniti. The "
        "sedan arrived first. The coupe followed in late 2002, with a lower roof, a wider stance and a more sporting character than the four-door. It shares "
        "its front-midship layout with the 350Z, and the V6 is closely related too.\n\n"
        "That engine is the VQ35DE, a 3.5-liter V6 with about 280 horsepower. Buyers could pick a six-speed manual or a five-speed automatic. With the engine "
        "set well back in the frame, the weight is spread evenly, and the car is happy to turn its tail out a little on the power. Inside it looks and feels "
        "richer than the price suggests.\n\n"
        "Its success was a big step for Infiniti, which until then had struggled to stand out. Customers who might once have bought a 3 Series coupe found a "
        "car with more power for less money, and the badge started to mean something." },
    { "infiniti_g35_03",
        "The G35 sedan is the car that turned Infiniti around: a rear-drive four-door built on the Skyline, with a 3.5-liter V6 and handling that took on the "
        "BMW 3 Series.",
        "For years Infiniti sold large, quiet and expensive cars, and they sat in showrooms. Under Carlos Ghosn, Nissan decided the brand should be about "
        "driving instead. The answer was to export its Skyline, redesigned as the V35, to America under the name G35. It reached dealers in spring 2002.\n\n"
        "The engine is a 3.5-liter V6 from the VQ family, rated at about 260 horsepower, and sits behind the front axle in the front-midship layout that Nissan "
        "used for the Skyline and the Z car. Rear-wheel drive is standard, and you could choose a manual or an automatic. The shape is clean and low, and the "
        "cabin is spacious.\n\n"
        "It sold very well, and the American magazines rated it above rivals that cost thousands more. Motor Trend named it car of the year. The G35 is the "
        "kind of sedan that explains how Infiniti moved from the edge of the market to the middle of it, and it did so without losing the sporting character of "
        "its Japanese parent." },
    { "_117_coupe_68",
        "Isuzu's 117 Coupe went on sale in 1968 as a Giugiaro design built partly by hand, a slim and graceful four-seater that many call the most beautiful "
        "Japanese car of its time.",
        "Giorgetto Giugiaro drew it while he was a young designer at Ghia in Turin, and the show car was seen at the Geneva show in the mid-1960s. Isuzu, then "
        "mostly a truck and bus maker, decided to build it. The first production cars were still made largely by hand, at a rate of only a few dozen a month, "
        "because the body panels were hard to press and the curves hard to reproduce.\n\n"
        "The engine is a 1.6-liter twin-cam four, shared with the top Bellett, with twin Solex carburetors and about 118 horsepower. Behind it is a four-speed "
        "gearbox, and the rear axle is a live one on leaf springs. Nothing here is very advanced, but the car is light, which makes it lively.\n\n"
        "Later cars used machine-pressed bodies and engines grew to 1.8 and 2.0 liters, and the price fell. The coupe stayed in production until 1981, a long "
        "run for a car that had begun as a showpiece. It showed Japanese buyers, and the makers watching them, that a domestic car could be beautiful as well "
        "as useful." },
    { "bellett_1600_gtr_69",
        "Isuzu's Bellett 1600 GT-R of 1969 was a small two-door built to win races, using the twin-cam engine from the 117 Coupe, and it stands among the first "
        "Japanese cars to wear an R badge.",
        "The Bellett was a small family car that Isuzu launched in 1963. A coupe version called the GT followed, and its fans nicknamed it Belle-G. Isuzu was "
        "already racing, and it wanted a road car that matched its rivals from Nissan and Toyota, so it took the engine from the 117 Coupe and fitted it to the "
        "Bellett.\n\n"
        "That engine is a 1.6-liter twin-cam four, a rare thing in a small Japanese car at that time. With it came stiffer suspension and a four-speed manual "
        "on the floor. The rear wheels lean in at the top, which gives the car its nervous look from behind, and makes cornering sharp. In slow corners it "
        "gives a driver plenty of feedback.\n\n"
        "It was not an easy car, because it demanded quick hands and good balance. Those who mastered it found a car that could beat larger and costlier ones. "
        "Emission rules soon ended the 1600 GT, and a more relaxed 1.8-liter GT took its place, but the GT-R remains a fan favorite." },
    { "piazza_xe_81",
        "Isuzu's Piazza was the 117 Coupe's replacement, another Giugiaro design: a sharp fastback hatchback from 1981 with a cockpit-style dashboard and a "
        "long, wedge-shaped nose.",
        "Isuzu needed a new coupe at the start of the 1980s, and again it went to Giorgetto Giugiaro, who had drawn the 117 Coupe. The Piazza went on sale in "
        "1981. It is a three-door fastback with a low roofline and flush glass. It was bigger than Isuzu's Gemini and looked far more modern than the car it "
        "replaced.\n\n"
        "In the cabin, the switches for lights, wipers and the other minor controls were gathered on pods around the steering wheel so that they fall to hand, "
        "a layout that suggested an aircraft. The engines were two-liter fours, and the XE trim has the twin-cam one, with about 130 horsepower. The Piazza "
        "drives its rear wheels through a five-speed gearbox.\n\n"
        "Later cars added a turbocharged engine and a version tuned by Irmscher of Germany, and in 1988 a version with suspension work by Lotus, which improved "
        "its handling and ride a great deal. In America it was sold as the Impulse, and it kept Isuzu's name linked to sharp styling until the company left the "
        "passenger car business." },
    { "e_type_coupe_61",
        "The E-Type of 1961 gave Jaguar's racing shape to a road car: a long hood, a low cabin, a 3.8-liter six and independent rear suspension. This is the "
        "fixed-head coupe with a hatch.",
        "Jaguar had won Le Mans five times in the 1950s with the C-Type and D-Type, then pulled out of factory racing to concentrate on road cars. The E-Type "
        "took the lessons of the racers. Malcolm Sayer, an aerodynamicist who had worked in the aircraft industry, shaped the body, and the whole nose hinges "
        "forward in one piece to let mechanics reach the engine.\n\n"
        "That engine is the 3.8-liter straight-six, a descendant of the XK engine of 1949, with triple SU carburetors and about 265 horsepower. The monocoque "
        "tub, with a tubular subframe up front, carries independent suspension at both ends and disc brakes all around. At the rear the discs sit inboard, next "
        "to the differential, which is neat, though it makes them hard to service. Jaguar claimed a top speed of about 150 mph.\n\n"
        "When it was shown in Geneva in March 1961, the price was far below that of a Ferrari or an Aston Martin that could match its performance. Orders came "
        "faster than the factory could meet them, and many went to America. The coupe differs from the roadster in having a fixed roof and a hatch at the back." },
    { "s_type_r_02",
        "The S-Type R is Jaguar's answer to the BMW M5 and Mercedes E55: a supercharged 4.2-liter V8 under a traditional body, which turns a luxury sedan into "
        "a quick one.",
        "Jaguar's S-Type came out in 1999 with retro styling inspired by the Mark 2 of the 1960s. By the time the R arrived, in 2002, the company wanted to "
        "give the sedan a harder edge. The engine bay got a 4.2-liter V8 with an Eaton supercharger, producing about 400 horsepower. A six-speed automatic from "
        "ZF sent it all to the rear wheels, shifted through Jaguar's own J-Gate.\n\n"
        "The body looks much like a regular S-Type to the untrained eye, but a closer look shows larger wheels, a mesh grille and bigger spoilers. Suspension "
        "is double wishbone all around, with electronically controlled dampers that stiffen up on a twisty road and soften on the highway. Big Brembo calipers "
        "clamp the front discs.\n\n"
        "Jaguar did not try to make the car a track tool. It weighs about 1,800 kg, and the leather and wood keep the cabin as luxurious as ever. What it does "
        "is get to 60 mph in about five seconds and keep going to a limited 155, while remaining comfortable. In 2002 that was a strong claim for a Jaguar "
        "sedan." },
    { "xj220_gt_race_92",
        "The XJ220 raced at Le Mans in 1993 and crossed the line first in its class, only to be thrown out over its exhaust. This is the race version of "
        "Jaguar's supercar.",
        "TWR, the company that ran Jaguar's Group C cars and helped to build the road-going XJ220, prepared this one. Its engine is the road car's 3.5-liter "
        "twin-turbo V6, developed from the engine of the Metro 6R4 rally car, a good deal lighter and smaller than the V12 that the first show car carried. For "
        "the race the team lightened the car and tuned it for the long distance.\n\n"
        "At Le Mans in 1993 the XJ220 was driven by David Brabham, John Nielsen and David Coulthard, who later became a Formula 1 driver. They finished first "
        "in their class. Then the officials found that the car had run without catalytic converters, which the regulations required for that class, and the "
        "result was removed from the books.\n\n"
        "It is a hard lesson in how a rule book can beat a fast car. Everything on the track had gone well, and the loss came from a requirement on paper that "
        "nobody had met. The XJ220's reputation as a very quick machine stayed with it, though, and it makes a grand sight on the Mulsanne straight." },
    { "xj220_gt_road_92",
        "When Jaguar showed the XJ220 in 1988, it promised a V12, all-wheel drive and 220 mph. The road car that followed in 1992 had a twin-turbo V6, "
        "rear-wheel drive and a very different story.",
        "The 1988 prototype was shown at the Birmingham Motor Show, built by a group of Jaguar engineers working in their spare time. Public interest was huge. "
        "JaguarSport, a joint venture with Tom Walkinshaw's TWR, took the project over and had to make a road car from it. The V12 and the four-wheel-drive "
        "system were too big and heavy, so they were replaced with a 3.5-liter twin-turbo V6, developed from the one in the Metro 6R4 rally car, and rear-wheel "
        "drive.\n\n"
        "The structure is bonded aluminum honeycomb, and the engine makes about 540 horsepower. The car is also very long and so wide that parking it in a city "
        "is a project. Top speed was a little over 210 mph at the time, which made it the fastest road car in the world for a while.\n\n"
        "It arrived just as the recession hit, and some buyers who had put down deposits during the boom walked away. Production ended after only a few hundred "
        "cars. The XJ220 is rare, extreme and now very respected." },
    { "xjr9_race_88",
        "The XJR-9 won at Le Mans in 1988. It was Jaguar's first victory there since 1957, and it ended a long run of Porsche wins in the French classic.",
        "After the 1950s Jaguar left Le Mans and stayed away for decades. In 1986 it was back, with Tom Walkinshaw's TWR running the effort and Tony Southgate "
        "drawing the cars. His XJR-9 was the Group C car for 1988: a carbon and aluminum tub with big wings and tunnels under the body, and a huge naturally "
        "aspirated V12 engine of about 7.0 liters and roughly 700 horsepower.\n\n"
        "Group C limited the amount of fuel each car could use, so most makers chose smaller turbocharged engines. Jaguar stayed with the big naturally "
        "aspirated V12, and it lasted the full day and night.\n\n"
        "Over the 1988 Le Mans weekend the trio of Lammers, Dumfries and Wallace took the win, after a hard fight with Porsche 962s through the final hours. "
        "The same model also took the world championship title for makes that season. The sight of the purple and white Silk Cut cars on the Mulsanne is still "
        "a favorite memory for many British fans." },
    { "xkr_coupe_99",
        "The XKR is the supercharged version of the XK8, the coupe that replaced the XJS in 1996 and gave Jaguar its first V8 engine. It trades some comfort "
        "for a good deal of thrust.",
        "Jaguar had used V12 and six-cylinder engines for decades. The XK8 brought in the AJ-V8, a 4.0-liter all-aluminum engine with four overhead cams, and a "
        "new body that echoed the E-Type in its oval headlights and curved haunches. In 1998 the XKR joined the line with an Eaton supercharger bolted on top, "
        "which raised power to about 370 horsepower.\n\n"
        "An automatic gearbox sends the thrust back to the rear tires, and shifts through the J-Gate, a stepped gate that is a Jaguar trademark. The electronic "
        "dampers adapt to the road, and the front brakes are large Brembos. A limiter holds it at 155 mph, and the car reaches 60 mph in about five seconds.\n\n"
        "The XKR is a grand tourer more than a sports car. It carries two adults and their bags over long distances in quiet comfort, and does not complain if "
        "the road becomes twisty. A convertible version was sold alongside the coupe." },
    { "xkr_rperform_02",
        "This XKR carries the R Performance package: larger wheels, Recaro seats and aluminum trim on the supercharged XK coupe, aimed at buyers who found the "
        "usual XKR too gentle.",
        "The XK8 and XKR were Jaguar's big coupes of the late 1990s, with an all-aluminum V8 and long hoods that recalled the E-Type. The R Performance option "
        "was a way to give the supercharged car more of a racing flavor.\n\n"
        "Under the hood is the 4.0-liter V8 with an Eaton supercharger, about 370 horsepower. Behind it an automatic shifts through the J-Gate. The package "
        "added larger alloy wheels with wide tires, Recaro seats, a leather wheel and aluminum trim inside. Brembo brakes were already standard on the XKR. "
        "Adaptive dampers are tuned to keep the car flat in corners without making the ride harsh.\n\n"
        "On the road it is quick, with a top speed set electronically at 155 mph, though it is better at sweeping through long curves than at attacking tight "
        "ones. The car is a gentleman's express, built to cover ground without fuss, and it has a deep, soft exhaust note. It is a heavy car but a very smooth "
        "one." },
    { "tank_car_03",
        "A hot rod from Oregon with a tank engine. Jay Leno's Tank Car carries a 29-liter V12 from a Patton tank, in an aluminum body on a truck-style frame.",
        "Jay Leno, the television host and well-known car collector, owns this one-off. It was built in Grants Pass, Oregon, by the hot rod maker Randy Grubb. "
        "It is neither a production car nor a replica, but a roadster with a classic look and a thin aluminum body.\n\n"
        "Power comes from a Continental AV-1790, an air-cooled V12 that once powered the M47 Patton tank and measures 1,790 cubic inches, or 29 liters. It was "
        "reworked for road use with simplified intake and exhaust, and the builder claims well over 800 horsepower and a vast amount of torque. It breathes "
        "naturally, with no turbocharger at all. The frame under the body is a steel ladder.\n\n"
        "Most of the rest comes from heavy trucks: an Allison automatic gearbox, a Rockwell rear axle that can be locked by air, and air suspension at the "
        "back. The front axle is a solid one from a Ford truck, hung on leaf springs. Nothing about it is subtle. It is loud and exciting to watch." },
    { "interceptor_mk3_74",
        "The Jensen Interceptor was a British grand tourer with Italian styling and American power. The MkIII version carries a Chrysler V8 of 7.2 liters, a "
        "giant for a British car of the time.",
        "Jensen was a small company in West Bromwich that had built car bodies for years. Its Interceptor replaced the glass-fiber CV8 in 1966, and the new car "
        "had a steel body styled in Italy, with a large rear window that opens as a hatch. It was both fast and practical, which made it unusual among grand "
        "tourers.\n\n"
        "The engine came from Chrysler of America. At first it was a 6.3-liter V8, and by the MkIII there was a 7.2-liter, with well over 300 horsepower. The "
        "usual gearbox was a three-speed automatic. It weighs a hefty 1.8 tons, but with all that torque it manages a top speed of about 140 mph, and gets to "
        "60 mph in under seven seconds.\n\n"
        "The related Jensen FF of 1966 had four-wheel drive and Dunlop Maxaret anti-lock brakes, which the Interceptor did not. The MkIII was launched in 1971, "
        "and a convertible joined it later. The cars were costly, and when the company closed in 1976 more than five thousand Interceptors had been built." },
    { "delta_hf_integrale_wrc_92",
        "The Integrale was the final form of the Delta rally car, and in 1992 it gave Lancia a sixth straight manufacturers' title in the World Rally "
        "Championship.",
        "Lancia began with a small family hatchback drawn by Giugiaro and, after the end of Group B, turned it into a Group A rally weapon. The "
        "four-wheel-drive Delta HF 4WD of 1987 grew wider fenders and the name Integrale, then a 16-valve head. Toyota's Celica became very quick, and Lancia "
        "needed another step.\n\n"
        "For 1992 the team reworked the body, stiffening it and revising the suspension, and added a roof spoiler for more downforce. The four-wheel-drive "
        "system sent more torque to the rear wheels, so the car was less prone to understeer. A turbocharged 2.0-liter four powers it, with close to 300 "
        "horsepower in the rally version.\n\n"
        "Running under the Jolly Club banner, Didier Auriol won six rallies that year, Juha Kankkunen won one and Andrea Aghini won another. That secured the "
        "sixth title in a row for the Delta, a record that stood for a long time. Lancia then ended its factory effort, and the Delta never won a round of the "
        "championship again." },
    { "delta_s4_wrc_85",
        "The Delta S4 of 1985 was the last and wildest Lancia from Group B: a mid-engined machine with a supercharged and turbocharged 1.8-liter engine, and a "
        "body that was a Delta only in appearance.",
        "Group B was the top class of rallying in the mid-1980s, and the rules were loose. Lancia's 037 had won the title in 1983 with rear-wheel drive, but "
        "Audi's quattro was faster. The answer was the S4: four-wheel drive, a steel tube frame and a body of plastics, with Kevlar and carbon parts. It looks "
        "like a Delta hatchback, but the engine sits behind the seats and almost nothing else is shared.\n\n"
        "That engine is a 1,759 cc four with a supercharger working at low speed and a turbocharger at high speed, so there is power at every rpm. In "
        "competition trim it made about 450 horsepower. A five-speed gearbox sends it to all four wheels.\n\n"
        "The S4 won on its debut, taking first and second in the RAC Rally in November 1985, and it won the Monte Carlo Rally in 1986. Then came accidents, "
        "including the deaths of Henri Toivonen and Sergio Cresto on the Tour de Corse. Group B was banned, and the S4 ended its career early. Lancia built "
        "about two hundred road versions for homologation." },
    { "stratos_wrc_77",
        "The Stratos was designed from the start to win rallies: a short, wide, mid-engined wedge with a Ferrari V6, which won three world championships for "
        "Lancia in the 1970s.",
        "Bertone showed a wedge-shaped concept in Turin in 1970 and Lancia's competition manager, Cesare Fiorio, saw the possibilities. The final car has a "
        "wheelbase barely over 85 inches, so it turns very sharply, and a wide track that keeps it stable. The body is a steel shell with fiberglass panels at "
        "the front and rear that lift away, making repairs on the road quick.\n\n"
        "The engine is the 2.4-liter V6 of the Ferrari Dino, set behind the driver, and with a rally tune it makes about 280 horsepower. The car weighs just "
        "under a ton. Its short wheelbase makes it twitchy, and many drivers found it a handful, but those who tamed it won.\n\n"
        "Lancia took world titles with it from 1974 to 1976. Sandro Munari won the Monte Carlo Rally in a Stratos in 1975, 1976 and 1977, and the red, white "
        "and green Alitalia cars became a symbol of the era. Fiat later turned its attention to the 131 Abarth, and the Stratos left the stage in 1978." },
    { "land_range_stormer_04",
        "The Range Stormer is a concept car shown by Land Rover in Detroit in 2004, a short two-door off-roader with scissor doors and a supercharged Jaguar "
        "V8.",
        "It was the first concept car in the Range Rover story. Land Rover wanted to show a sportier Range Rover, and the Stormer was the answer. It uses the "
        "look of the existing Range Rover but squeezes the body into a two-box shape, with two doors and a hatchback. The frame is all aluminum, which keeps "
        "its weight down.\n\n"
        "The doors are the best bit. The top half of each hinges upward from the front pillar, window and all, while the lower half swings out on its own. It "
        "makes getting in and out a ceremony. The wheels are 22 inches across, and the car sits very low for a Land Rover, on an air suspension whose height "
        "can be adjusted.\n\n"
        "Power came from the supercharged 4.2-liter V8 used in Jaguar's XKR, with a six-speed automatic from ZF. It was a show car only, never offered for "
        "sale, and it gave visitors a look at how far a Range Rover could be pushed toward the sports car." },
    { "gs300_us_91",
        "A 1991 six-cylinder luxury sedan styled by Giugiaro, sold in Japan as the Toyota Aristo and in America, a couple of years later, as the Lexus GS 300.",
        "Toyota set up Lexus in 1989 to take on Mercedes and BMW, and its first two cars were the LS 400 and a smaller ES. A sports-minded middle car was "
        "missing. The Aristo of 1991, drawn in Italy by Giorgetto Giugiaro, filled the gap in Japan, and a few years later it became the GS 300 for America.\n\n"
        "The engine is the 3.0-liter straight-six of the 2JZ family, a twin-cam unit with four valves per cylinder and about 220 horsepower. Power goes to the "
        "rear wheels, and the suspension has double wishbones at both ends. The body is smooth, a little plain, and very well built, and the cabin is calm.\n\n"
        "Where the LS was all about quiet, this car was meant to be the one that a driver might choose. Toyota fitted the same engine family to the Supra, and "
        "tuners found it would take a lot more power than it left the factory with." },
    { "gs300_us_00",
        "The second GS 300 kept the formula of a rear-drive luxury sedan with a straight-six, and added a sleeker Giugiaro body, a smoother ride and a bigger "
        "helping of equipment.",
        "Toyota replaced the first GS in 1997 with a new car that was again styled in Italy. It was rounder than the old model, with a sloping roofline and a "
        "short tail, and it set the look for Lexus sedans for several years. This was the face of the brand at the turn of the century.\n\n"
        "The 3.0-liter straight-six, with about 220 horsepower, is the same one used in the Supra and other Toyotas, and it is among the smoothest engines of "
        "its time. Gears are shifted by a five-speed automatic, and the rear wheels drive. The suspension is a double wishbone design at the front and rear, "
        "tuned for comfort but able to hold a corner without much roll.\n\n"
        "In the US a V8 version was sold as the GS 400, which had more power but the same silky character. The GS 300 was the one that earned a reputation for "
        "reliability. Few cars of its class were as quiet or as long-lasting." },
    { "gs300_vertex_us_00",
        "The Aristo V300 Vertex Edition is the sporting trim of the Japanese version of the second-generation GS: Giugiaro's rounded sedan, with a straight-six "
        "and a few extras for the driver.",
        "In Japan, Toyota sold this car as the Aristo, not as a Lexus, and offered more than one engine. The V300 carries the naturally aspirated 3.0-liter "
        "straight-six with about 220 horsepower, a close relative of the engine in the Supra. The twin-turbo version, the one with the loud reputation, was a "
        "separate model at the top of the range.\n\n"
        "Rear-wheel drive is standard, with a five-speed automatic and double wishbones at every corner. The Vertex Edition is a dressed-up trim of that sedan, "
        "for people who wanted to stand out a little. The body is the same smooth shape that Giorgetto Giugiaro drew in Italy for the second generation.\n\n"
        "It is a calm and well-made sedan with a sporting hint. Japanese buyers liked the Aristo for its size, its quiet cabin and its strong engines, and for "
        "the way it looked rather more daring than the plain Crown." },
    { "lexus_is200_rs200_98",
        "In Japan the Altezza RS200 was a small rear-drive sports sedan with a high-revving twin-cam four and a six-speed gearbox. Toyota built it as a rival "
        "for the BMW 3 Series.",
        "Toyota launched the Altezza in 1998 as a four-door that put driving first. At home the badge was Toyota's own, and abroad the same body wore a Lexus "
        "emblem. Its round taillamps, set behind clear lenses, looked fashionable and started a trend.\n\n"
        "The RS200 has the 3S-GE, a 2.0-liter four with a variable valve timing system known as BEAMS, giving about 210 horsepower. It is paired with a "
        "six-speed manual gearbox, an uncommon thing in a sedan then. Rear-wheel drive and independent wishbone suspension give the chassis a balanced and "
        "eager feel.\n\n"
        "The car was a hit with young buyers and with the tuning crowd, who found its chassis very capable. Its clear taillamps were copied by tuners and other "
        "makers alike. For a time the Altezza was one of the most talked-about sedans in Japan, and a sign that Toyota was ready to chase European rivals on "
        "their own ground." },
    { "lexus_is_us_98",
        "Lexus built the IS 200 as a rival for the BMW 3 Series, with a compact rear-drive body, a smooth straight-six and a fashionable look with clear-lens "
        "taillamps.",
        "Toyota wanted a car that younger, well-off buyers would find exciting. The sedan that it sold in Japan as the Altezza was the starting point. In "
        "Europe it wore the Lexus badge as the IS 200, the brand's first small sports sedan. It was meant to face the 3 Series and the C-Class, in a market "
        "that Lexus had not yet cracked.\n\n"
        "The IS 200 has a 2.0-liter straight-six, with about 155 horsepower, and drives the rear tires through a six-speed manual or a four-speed automatic, "
        "and the suspension is made of wishbones at each corner. The chassis is a good one, and is stiffer than the engine really needed.\n\n"
        "Reviewers liked the steering and the handling but wanted more power from the engine. The car did find many buyers in Europe and gave Lexus a foothold "
        "in a part of the market where it had been absent. A 3.0-liter version, the IS 300, followed in America." },
    { "lexus_is300_sc_us_01",
        "The IS 300 SportCross is a small wagon built on a sports sedan: a 3.0-liter straight-six, rear-wheel drive and a hatchback body that is easier to load "
        "than the sedan.",
        "Lexus brought the IS 300 sedan to America in 2001, to go head to head with the BMW 3 Series and the Audi A4. A wagon, named SportCross, followed. It "
        "shared the same platform and the same wheelbase, but had a roof that extended back to a hatch, with room for a good amount of luggage. The rear seats "
        "fold down to stretch the load floor.\n\n"
        "The engine is the 2JZ-GE, a 3.0-liter inline-six with about 215 horsepower. Behind it sits a five-speed automatic. The suspension has double wishbones "
        "at the front and rear, so the car holds the road well, and the smooth, quiet engine makes it a pleasant tourer.\n\n"
        "In the US a wagon with a sporting character was an unusual find, and fewer than the sedan were sold. It is a good choice for a driver who wants a car "
        "with a good chassis and a straight-six, and who has a couple of bags to carry." },
    { "sc300_us_97",
        "The SC 300 is a rear-drive luxury coupe with a Supra-family straight-six, the car that Toyota sold as the Soarer in Japan and as a Lexus in America.",
        "Toyota launched a new Soarer in 1991 as a large two-door aimed at wealthy Japanese buyers, and sold it abroad under the Lexus badge. In America there "
        "were two versions, the SC 400 with a V8 and the SC 300 with a six. The shape is a wide, low coupe with a long hood and a short tail, and it looks "
        "smooth and expensive.\n\n"
        "The SC 300 has the 3.0-liter straight-six, with about 225 horsepower. You could pick a five-speed manual or a four-speed automatic, and the car drives "
        "its rear wheels. A double wishbone suspension at all four corners keeps the ride smooth, while still giving a degree of sporting poise. Inside, "
        "leather and wood make it a fine place to spend time.\n\n"
        "The manual coupe is the one that enthusiasts look for, and the engine is the same family as the one that Toyota put in the Supra. Those who tuned the "
        "six found that it could take a great deal of power. As a result the SC 300 has a following that goes well beyond its first buyers." },
    { "lexus_sc430_us_01",
        "The SC 430 brought a folding metal roof to the Lexus lineup: a convertible with a 4.3-liter V8 and a coupe look when the roof is up. In Japan it was "
        "the Soarer.",
        "The Soarer was the Japanese name of Toyota's big coupe, and in 2001 a new generation came out with a retractable hardtop. The Lexus badge went on it "
        "for America, and it had a smooth rear-drive layout with a rounded shape. It was sold in Japan as the Soarer and in the US as the SC 430, and it "
        "replaced both the SC 300 and the SC 400.\n\n"
        "The engine is a 4.3-liter V8, the 3UZ-FE, with about 290 horsepower and a very smooth way of delivering it. A five-speed automatic sends the power to "
        "the rear wheels, and the suspension is tuned for comfort rather than speed. The roof folds into the trunk in about 25 seconds.\n\n"
        "It is a boulevard cruiser, not a sports car. It weighs about 1,700 kg, and the cabin is quiet and soft. For the road, the SC 430 is a refined and "
        "relaxed way to travel with the top down." },
    { "storm_v12_race_99",
        "The Lister Storm V12 is a British GT racer with a huge 7.0-liter Jaguar V12 in the nose, a car that took on Ferrari and Porsche in the late 1990s and "
        "held its own.",
        "Lister was a small English firm that had raced in the 1950s with Jaguar engines, and Stirling Moss had driven one of its cars to a win. After a long "
        "absence, it came back in the 1990s with a new car called the Storm. The first one used a big Jaguar V12, in a body shaped by Lister and an aluminum "
        "chassis built to be stiff, though not light.\n\n"
        "At around 1,400 kg, the Storm was heavy, but the engine gave it a lot of power, and top speed was more than 200 mph. A road version was sold in the "
        "early 1990s, and Lister then built racing versions for the big GT classes. These ran at Le Mans, Daytona and in the FIA GT Championship.\n\n"
        "In British GT racing the Storm won many races, and in the FIA GT Championship in 2000 it took several wins and the team title. It is not as famous as "
        "its rivals, but in a sport that favors big budgets it did well. The Storm V12 stood out for the mighty sound of its engine." },
    { "carlton_90",
        "The Lotus Carlton was the fastest four-door sedan in the world in 1990: a twin-turbo 3.6-liter family car by way of Lotus, which put a supercar's "
        "performance in a plain-looking box.",
        "Vauxhall, the British arm of GM, wanted a halo car for its big Carlton sedan, the British twin of the Opel Omega. It handed the job to Lotus, which "
        "was then owned by GM. The engineers in Norfolk took the 3.0-liter straight-six, bored and stroked it to 3.6 liters, and fitted two Garrett "
        "turbochargers. The gearbox is a six-speed from the Corvette ZR-1.\n\n"
        "The result was about 377 horsepower, a claimed top speed of about 175 mph and a 0 to 60 time of around five seconds. The suspension was revised, with "
        "wider wheels and tires, to keep the car steady. The body kept its family look, apart from a few small spoilers and a discreet badge.\n\n"
        "The Carlton caused a stir in Britain, where some critics argued that such a quick car should not be allowed on the road. Production was limited, and "
        "most cars were painted a deep Imperial green." },
    { "elise_190_98",
        "The Sport 190 was a lighter, more extreme Elise: Lotus took out what it could and added about 190 PS of power to the little mid-engined roadster.",
        "The original Elise of 1996 already weighed well under 800 kg, a fraction of what most sports cars of the day did. Its bonded aluminum chassis and "
        "fiberglass body made it nimble and honest to drive. By 1998 Lotus wanted a version for people who would not mind giving up comfort for speed, and so "
        "the Sport 190 was built in small numbers.\n\n"
        "The 1.8-liter Rover K-series four was tuned for around 185 horsepower, which is a lot for a car of this weight. Weight was shaved with lighter parts "
        "and a bare cabin. The result is a car that reaches 60 mph in under five seconds and has little in the way of sound deadening.\n\n"
        "It is a car to be driven hard on a track or an empty road. Steering is direct and light, and you feel every ripple in the pavement. The cabin is bare, "
        "with a minimum of switches. Few cars of the 1990s came as close to a racing car in a street legal body." },
    { "elise_type72_01",
        "The Elise Type 72 is a special edition in black and gold that honors the Lotus 72, the Formula 1 car that won titles for Colin Chapman's team in the "
        "early 1970s.",
        "The Lotus 72 was a wedge-shaped Formula 1 car that first raced in 1970. It carried Jochen Rindt to a championship after his death in a crash, and "
        "Emerson Fittipaldi won with it in 1972. It raced in the black and gold of John Player Special, one of the best-known liveries in the sport. Lotus "
        "thought a modern car deserved to wear it.\n\n"
        "The Type 72 is an Elise, with a light, bonded aluminum chassis, a fiberglass body and a Rover 1.8-liter four driving the rear wheels. It was built in "
        "a small run, with a special paint scheme and trim details that recall the old racer.\n\n"
        "Under the paint it is still the Elise that made Lotus famous again in the 1990s. It weighs far less than a ton, steers with tremendous feel and offers "
        "real fun at legal speeds. The edition is for those who like the history of the marque as well as the driving." },
    { "elise_111s_03",
        "The 111S is the Series 2 Elise with an extra helping of equipment: a revised body, a 1.8-liter Rover engine with variable valve timing and the "
        "lightness that made the first Elise so good.",
        "The first Elise had been a great success after 1996, but by 2000 it was time for a new version. The Series 2 had a restyled body, a revised chassis "
        "and a number of mechanical updates. Lotus drew on its experience with the Series 1 but stayed true to the idea of light weight above all else.\n\n"
        "The engine is a Rover K-series 1.8-liter four with the VVC valve system, rated at about 156 horsepower. It sits behind the seats and drives the rear "
        "wheels through a five-speed gearbox. With a weight of only around 860 kg, the car reaches 60 mph in about five seconds. The 111 in the name refers to "
        "Lotus's own code for the Elise.\n\n"
        "The 111S was the better-equipped car in the line, with some additional comfort, but it is still a bare sports car at heart. Steering is direct, the "
        "brakes are strong, and the car feels like part of the driver. It was a fine car for the road and for track days." },
    { "elise_111r_04",
        "The 111R was the Elise that got a Toyota engine: a 1.8-liter four from the Celica that screams to 8,500 rpm, in a body that weighs well under a ton.",
        "Lotus had used a Rover engine in its small sports car since 1996, but by 2004 Rover was in trouble and the engine was an old design. Lotus turned to "
        "Toyota and chose the 2ZZ-GE from the Celica, a 1.8-liter engine with a variable valve system and an extremely high rev limit. It also met emission "
        "rules in the US, so the Elise could finally be sold there.\n\n"
        "The engine makes about 190 horsepower, and a six-speed manual transmission sends it to the rear wheels. The chassis is still the bonded aluminum tub "
        "of the Series 2, with a weight near 860 kg. That brings a 0 to 60 mph time of about five seconds.\n\n"
        "The Toyota engine sounds harsher than the Rover, and does not deliver its best until it passes about 6,000 rpm. You have to keep it up in the revs to "
        "feel the full effect. The 111R was a sharp, no-nonsense car, with the top-end rush of the Toyota engine as its main attraction." },
    { "motersport_elise_99",
        "The Motor Sport Elise is the Elise for the racetrack: a stripped Series 1 with a roll cage, racing seat and sticky tires that Lotus offered to people "
        "who wanted to compete.",
        "Lotus has always been a racing company first. Colin Chapman won Formula 1 titles and built many racing cars in the 1960s and 1970s. When the Elise "
        "appeared in 1996, club racers took to it at once, since it was light, nimble and cheap to run. Lotus responded by offering a version built for the "
        "track.\n\n"
        "The base is the Series 1 Elise, with its bonded aluminum chassis, fiberglass body and 1.8-liter Rover four mounted behind the seats. For competition, "
        "the road equipment was lightened. There is a roll cage for safety, a fixed bucket seat with a harness, and suspension that has been stiffened and "
        "lowered for use on smooth tarmac.\n\n"
        "The Elise is a nimble car whose handling is easy to understand, and that makes it a good racing machine. It is more than a tuned road car, and a "
        "number of one-make championships were run with Elises in Britain." },
    { "esprit_turbo_hc_87",
        "The Esprit Turbo HC of 1987 was the Esprit's new look: Lotus re-skinned the Giugiaro wedge with a smoother body and added a high-compression turbo "
        "four.",
        "Lotus launched the Esprit in 1976 with a razor-sharp body by Giorgetto Giugiaro on a steel backbone chassis. The turbo version came in 1980 and became "
        "a staple of the range. By the middle of the 1980s the looks were dated, and the company asked the designer Peter Stevens to redraw the body for 1987. "
        "He rounded the edges and kept the basic shape.\n\n"
        "The HC stands for high compression. The 2.2-liter four-cylinder engine sits behind the seats, with a turbocharger, and makes a little more than 210 "
        "horsepower. A five-speed gearbox drives the rear wheels. The chassis is the backbone design that Lotus had used for years, with a fiberglass body "
        "sitting on top.\n\n"
        "The Turbo HC was faster and more refined than the earlier cars. The curved new styling stayed in production in different forms until 2004. It lacks "
        "the raw edge of the early cars, but is a better road car." },
    { "esprit_v8_gt_98 esprit_v8_se_98",
        "In 1996 the Esprit finally got a V8: a Lotus-built 3.5-liter with two turbochargers, in a body that had been smoothed in the 1980s. It was the most "
        "powerful Esprit yet.",
        "For twenty years the Esprit had used four-cylinder engines. They were quick but rough, and the car's rivals from Italy had more cylinders. Lotus "
        "designed its own V8, a very compact engine with a flat-plane crank. The new unit was fitted in the Esprit in 1996, and with it came a stronger chassis "
        "and better cooling.\n\n"
        "The engine produces around 350 horsepower, and goes to the rear wheels through a five-speed gearbox. The V8 ran with two small turbochargers, which "
        "kept the lag down. The body is a fiberglass shell over a steel backbone chassis, and it has a rear wing.\n\n"
        "Lotus claimed a top speed near 175 mph and a 0 to 60 time of around 4.5 seconds, putting the Esprit among the fast cars of its day. Many people "
        "admired the way it drove at speed, with grip and precision, and found it a relaxed grand tourer at lower speeds. It is the car that put the Esprit "
        "back in the supercar race." },
    { "esprit_v8_02",
        "The Esprit V8 was the last Esprit, the car that Lotus kept in production until 2004, with its twin-turbo V8 and a body shaped in the 1980s that was by "
        "then rather old.",
        "Lotus never stopped improving the car. By the early 2000s the Esprit had been in production for over twenty-five years. A V8 had replaced the four in "
        "1996, and in later years the company kept revising the details. The look was the same as always.\n\n"
        "The 3.5-liter V8 has two turbochargers and gives about 350 horsepower. The Esprit's backbone chassis, with fiberglass body, is light compared with "
        "most cars with this much power. It weighs about 1,300 kg, and the engine sits in the middle, which gives it fine balance for a car of this size.\n\n"
        "The Esprit was always popular with film directors, and an early one turned into a submarine in a James Bond film. It never matched the sales of its "
        "Italian rivals, but it had a charm and a character of its own. The V8 was the best version of a car that had lived a very long time." },
    { "esprit_sport350_00",
        "The Sport 350 was a limited-run Esprit built for the road but shaped by racing: a lighter car with more power and aerodynamics from the track version.",
        "Lotus used the Esprit in racing in the late 1990s, with a V8 GT car for the GT class. To meet the rules, it had to sell a number of road cars with the "
        "same features. These were the Sport 350, and they were built in 1999 in a short run. They were sold in small numbers, at a premium.\n\n"
        "The engine is the 3.5-liter twin-turbo V8, sitting behind the seats and driving the rear wheels through a five-speed gearbox, with about 350 "
        "horsepower, as the name says. Lotus cut weight to around 1,300 kg with carbon-fiber parts and by leaving out some equipment. A bigger wing and a front "
        "splitter added downforce, and the suspension and brakes were uprated.\n\n"
        "On the road it is quick and precise, with a rawness that the standard V8 lacks. The Sport 350 is among the sharpest road Esprits, and it was built in "
        "very small numbers." },
    { "europa_special_71",
        "The Lotus Europa was a small mid-engined coupe built around Renault parts, with a fiberglass body, and the Special of the early 1970s was its fastest "
        "version.",
        "Lotus began the Europa in 1966 as a car to sell on the Continent, with an engine from the Renault 16 turned around and set behind the seats, which "
        "meant that the driveline was already built for front-wheel drive. It was the first Lotus road car with its engine behind the driver.\n\n"
        "It is a light car, with a fiberglass body bonded to a steel backbone frame. The first cars had a Renault 1.5-liter four with about 80 horsepower. In "
        "1971 the Twin Cam arrived, with a Lotus twin-cam cylinder head, and a year later the Special added bigger valves and about 126 horsepower.\n\n"
        "The car has a very low roof and a tiny rear window, which is lovely to look at, but the rear view is poor. It is a car for a keen driver who likes "
        "feel and balance more than comfort. A racing version, the Type 47, took the shape to the circuits of the day. Production ended in the middle of the "
        "1970s." },
    { "tf160_03",
        "The MG TF 160 is the sportiest version of the small British roadster that revived the MG badge: a mid-engined car with a 1.8-liter Rover engine and a "
        "fancy variable valve system.",
        "MG's last car of the old Abingdon days was the MGB, and after it the badge went to hot hatches. In 1995 the company, by then part of Rover Group, "
        "brought back the roadster with the MGF, an affordable car with the engine behind the seats. After a pause in production, the car was reworked by the "
        "new MG Rover Group and returned in 2002 as the TF.\n\n"
        "The TF 160 has a revised 1.8-liter K-series four with variable valve control, which puts out around 160 PS. The engine drives the rear wheels through "
        "a five-speed manual, and sits behind the driver. The suspension was revised, and the nose was restyled.\n\n"
        "The earlier cars used a suspension made of interconnected fluid-filled units, called Hydragas, rather than conventional springs. The TF dropped it for "
        "conventional springs. It was one of the cheapest ways to own a mid-engined roadster, and it was built at Longbridge until MG Rover ceased production "
        "in 2005." },
    { "mgf_vvc_97",
        "The MGF of 1995 brought the MG name back to open sports cars after fifteen years: a small mid-engined roadster with a 1.8-liter engine and a clever "
        "suspension.",
        "The last MG sports car, the MGB, had gone out of production in 1980, and in the following years the badge was used for sporty saloons. When Rover "
        "decided to build a new roadster in the early 1990s, it chose the same layout that was used in racing: the engine behind the driver. The MGF was a "
        "surprise success on its launch, and for a few years it sold very well.\n\n"
        "The VVC version has a 1.8-liter Rover K-series four with a variable valve control system, making about 145 horsepower. A five-speed gearbox is bolted "
        "to it, and the rear wheels drive. The suspension uses Hydragas units, which link front and rear on each side by fluid, so they act as both springs and "
        "dampers, and give a soft ride that suits British roads.\n\n"
        "It is a light car, about a ton, and top speed is around 130 mph. Not a sharp track tool, but a friendly and affordable car with lively handling. It "
        "helped to remind people why they loved the old MGs, and it kept the badge alive while the company went through some difficult years." },
    { "_110s_67 cosmo_sport_67",
        "In 1967 Mazda put the first twin-rotor Wankel engine into a production car: the Cosmo Sport, called 110S abroad, a low, long-nosed coupe that looked "
        "like it came from the future.",
        "Mazda had bought the rights to Felix Wankel's rotary engine in the early 1960s, when most of the industry thought it unworkable. After years of "
        "fighting seal wear, its engineers got a two-rotor design into production. The Cosmo Sport was the proof, a showcase that was never meant to sell in "
        "large numbers.\n\n"
        "The engine, called the 10A, is tiny. Two rotors of 491 cc each fit in a space where a piston four of equal power would need far more room, and it "
        "gives about 110 horsepower, running smoothly to high revs. It sits ahead of a four-speed gearbox and a rear axle of de Dion type, with double "
        "wishbones at the front. The whole car weighs under a ton.\n\n"
        "Mazda built the early cars by hand, in small numbers, and used them to show that the rotary could survive a long run. The nose is long, the headlamps "
        "are tucked under a smooth cover and the tail is short, with a low wide stance. A few were seen on screen in Japanese science fiction shows, which "
        "seems fair." },
    { "_110s_68 cosmo_sport_68",
        "The second series of the Cosmo Sport, sold abroad as the 110S, kept the rotary coupe's looks and gave it more power, a five-speed gearbox and a longer "
        "wheelbase.",
        "When the first Cosmo Sport had proved the rotary engine in 1967, Mazda knew it had to use the lessons. A year later the company updated the car with a "
        "number of changes that made it faster and more durable. Mazda also took the car to the road races of the day, to show that its new engine was "
        "reliable.\n\n"
        "The two-rotor 10A engine now makes about 128 PS, up from 110 in the first series. The gearbox has five speeds instead of four, and the wheelbase is "
        "longer. The suspension is still a de Dion axle behind and wishbones at the front.\n\n"
        "In 1968 a pair of these cars went to the Marathon de la Route, an 84-hour race at the Nurburgring, where one of them finished fourth. Few people "
        "expected a small Japanese maker to last that long with a new engine. Production ended in 1972, after a little over a thousand cars in all." },
    { "_787b_91",
        "The 787B took overall victory at Le Mans in 1991, the first Japanese car to do so. It is also the only winner of that race with a rotary engine.",
        "Mazda had been going to Le Mans since 1974, and its rotary cars had improved year by year. Then the organizers announced that from 1992 rotaries would "
        "no longer be allowed, which meant 1991 was the last chance. Mazda built the 787 in 1990, and a developed version for 1991, called the 787B.\n\n"
        "The R26B engine has four rotors and makes about 700 horsepower, with an unmistakable shriek. The tub is made of carbon fiber, and the car is lighter "
        "than its predecessors. The rules of the day also let rotary cars run at a lower minimum weight than piston cars.\n\n"
        "In June 1991 the car numbered 55, driven by Volker Weidler, Johnny Herbert and Bertrand Gachot, started 19th and worked its way up. Faster cars from "
        "rivals broke down or were slowed by problems, and the Mazda took the lead in the last hours. It covered 362 laps. Its bright orange and green paint is "
        "still famous." },
    { "atenza_5hb_01 mazda6_tmv_01",
        "A show car from 2001 for Mazda's new mid-size line, sold in Japan as the Atenza and elsewhere as the Mazda6. It previewed a sporty, wide-stanced car "
        "on an all-new platform.",
        "For years Mazda's mid-size car, the 626 or Capella, had been a sensible choice, and that was the problem. Ford held a large stake in the company, and "
        "Mazda needed a car that would make buyers look again. It chose to start over, with a new platform, sharper styling and a promise of fun to drive. The "
        "slogan was Zoom-Zoom.\n\n"
        "This concept, shown in 2001 at one of the big autumn shows, gave the public a first look at the new design and the direction of the whole range. The "
        "production car that followed went on sale in 2002, and its low, wide shape was meant to look planted even when standing still.\n\n"
        "It is a concept, so there was no car to buy in this form, and a few details were only the stylists' ideas. What mattered was the message: Mazda meant "
        "to build mid-size cars that people would choose for the way they drove, not only for their price." },
    { "atenza_sport_23z_03 mazda6_sport_23z_03",
        "The five-door Atenza, called Mazda6 in most markets, is a hatchback with a 2.3-liter four-cylinder engine, a sporty chassis and a body that is longer "
        "and lower than a typical family car.",
        "Mazda replaced the 626 in 2002 with a car that was meant to stand out. It was built on an all-new platform, and Mazda tuned the suspension for sharp "
        "handling. The same car came as a sedan, a five-door and a wagon.\n\n"
        "The Sport 23Z is the five-door with the 2.3-liter four, a modern all-aluminum engine of the MZR family that makes more than 160 horsepower. It has "
        "large wheels and a firm set-up of the suspension, with a double wishbone front and a multi-link rear. It goes through a corner flatter than most "
        "family sedans.\n\n"
        "The Mazda6 was a surprise success for the company. Critics around the world praised it, and buyers who had never considered Mazda gave it a look. It "
        "marked the point at which the company, after years of trouble, began to be seen as a maker of cars that were good to drive." },
    { "atenza_5hb_n1_01 mazda6_tmv_n1_01",
        "A touring car built from the Mazda6, called Atenza in Japan: a plain sedan from outside, but with a tuned engine and a stiffer body, made for the "
        "endurance races of the Super Taikyu series.",
        "The Mazda6 arrived in 2002 as a roomy family car, and Mazda soon showed that it could be driven hard. Racing in Japan has a class for production-based "
        "cars, called N1. The Atenza was set up to meet those rules and to fight the Toyota Altezza.\n\n"
        "The base is the 2.3-liter four. Tuning adds a lot of power, and the engine is made to rev far higher than the family car's. The gearbox is a "
        "five-speed manual taken from the road car, and the front wheels drive. The chassis is reinforced, with stiffer springs and dampers, and it keeps the "
        "double wishbone front and multi-link rear that it has on the road.\n\n"
        "The result is a car that does not look like a racer but is a good deal faster than any family sedan has a right to be. It is built in the spirit of "
        "the N1 rules, and it is for drivers who like surprise." },
    { "mazdaspeed_6_05 atenza_sd_mps_05",
        "The Mazdaspeed 6 turned Mazda's mid-size sedan into a turbocharged, all-wheel-drive performer, sold in Japan as the Mazdaspeed Atenza and in Europe as "
        "the Mazda6 MPS.",
        "Mazda's performance division, Mazdaspeed, had been tuning the company's cars for years. After the success of the Mazda6, it made a faster one. "
        "Mazdaspeed showed the car in Paris in 2004, and it went on sale in 2005. The body is that of the standard car, with a revised hood, 18-inch wheels and "
        "larger openings low in the nose.\n\n"
        "The engine is a 2.3-liter four with a turbocharger and direct fuel injection, with more than 250 horsepower, and it was set up to give strong power at "
        "low revs, rather than a late rush. All four wheels are driven, through an electronic system that can send the torque from the front alone to an even "
        "split between the front and rear. It measures steering angle, yaw and lateral force to decide.\n\n"
        "The structure of the body was stiffened and the suspension firmed up to take the power. It is a sleeper, a car that looks like the family sedan next "
        "door but can leave a sports coupe behind on a wet road. It gave Mazda a rival to cars such as the Subaru Impreza and the Mitsubishi Lancer Evolution." },
    { "protege_sport20_02 familia_sd_sport20_02",
        "The Familia sedan, known in America as the Protege, was Mazda's compact bestseller. This Sport 20 version has a 2.0-liter engine and sports-style "
        "details.",
        "Mazda introduced the ninth-generation Familia in 1998. A compact sedan, it sold in big numbers in Japan, and in America, where it was called the "
        "Protege, it was one of Mazda's mainstays. It has a simple, clean shape and a good chassis, and does a lot with little money.\n\n"
        "The Sport 20 is the model for people who want a more sporting feel. It has a 2.0-liter DOHC four of roughly 160 horsepower. The suspension is firm, "
        "with struts at the front and a multi-link layout at the rear that gives it good road holding. The Sport 20 trim, added in late 2001, brought discharge "
        "headlamps, aero parts and a black cabin.\n\n"
        "It is not a quick car, but it is an honest one, and it handles well. Many young drivers began with a Familia or a Protege and found out that a small "
        "sedan could be fun to drive. It does not get much credit, because it looks ordinary." },
    { "mazda_323f_r_93 lantis_coupe_r_93",
        "The Lantis, sold abroad as the 323F, was a small Mazda with a surprising heart: in its sporty version the engine was a 2.0-liter V6, tucked across the "
        "nose of a compact fastback.",
        "Mazda launched the car in 1993 as a fashionable alternative to the regular 323. It was offered as a five-door hatchback and as a four-door with a "
        "coupe-like roofline, and both bodies shared the same underpinnings. The doors had no window frames, and the car was neatly shaped and light.\n\n"
        "Most of them had a 1.8-liter four, but the sport model, the Type R, got something unusual: a 2.0-liter V6 with about 170 horsepower, a small engine "
        "that revved eagerly and was very smooth. It was front-wheel drive, with struts at the front and a multi-link layout at the rear. It was this "
        "suspension that made the Lantis memorable: it kept the car neutral in corners and gave it far less understeer than most front-drivers.\n\n"
        "Reviewers in Japan liked it, and it was one of the best chassis of its class in the 1990s. It faced the Honda Civic and Integra, which dominated the "
        "segment. The V6 was a little lacking in torque at low revs, but it pulled very strongly once past 3,000 rpm." },
    { "demio_glx_99",
        "A small, tall hatchback that helped Mazda out of a financial hole in the 1990s. This GL-X is the best equipped trim, with a 1.5-liter engine, an "
        "automatic gearbox and a simple, roomy interior.",
        "Mazda was in financial trouble in the mid-1990s, and Ford had taken a large stake. The company needed a hit. It produced a small car with a boxy "
        "shape, more headroom and cargo space than its size would suggest, and a low price. Japanese buyers loved it, and sales were strong for years. It was a "
        "forerunner of the tall compacts that other makers would later build.\n\n"
        "The GL-X is a better equipped version, with fog lamps and a rear spoiler, with a 1.5-liter four-cylinder engine and an automatic gearbox. The engine "
        "makes about 100 horsepower, and since the car weighs only a ton or so, that is enough. The front wheels drive, and the rear seats fold flat. The rear "
        "axle is a simple torsion beam.\n\n"
        "It is not a sports car and does not try to be, but it handled well for its type, and it had a tight turning circle. Few cars of its time were better "
        "at doing ordinary jobs. It was one of those cars that people remember fondly for being useful." },
    { "demio_sport_03",
        "The Demio Sport is the second-generation Mazda Demio in a sportier trim: a small hatchback with a 1.5-liter engine, firmer suspension and a more "
        "aggressive face.",
        "The first Demio was a plain, upright little car that saved Mazda's finances in the 1990s. For the second generation, which arrived in 2002, the "
        "company kept the idea of a small and practical car, but gave it a more modern look. The Sport version was offered for those who wanted to enjoy the "
        "drive a bit more.\n\n"
        "Under the hood is the 1.5-liter DOHC four with variable valve timing, around 110 horsepower. The gearbox is a five-speed manual or a four-speed "
        "automatic, and the front wheels drive. The suspension has struts in front and a torsion beam behind, as before, but the Sport has a firmer set-up and "
        "larger wheels.\n\n"
        "It will not set a lap record, but it is light, and the engine likes to be revved. In Japan, small cars are a big part of the market, and Mazda gave "
        "this one a good dose of character." },
    { "kusabi_concept_03",
        "The Kusabi was Mazda's idea for a small daily sports car, shown in Tokyo in 2003: a three-door hatchback with a wedge-shaped roof and a rear hatch "
        "that opens in two halves.",
        "Mazda started from the platform of its small Demio and tried to see how much fun it could add. The result is a short hatchback, about 150 inches long, "
        "wide at 68.8 inches and low enough to look sporty. The roofline slopes upward toward the back, which is the reverse of the usual shape.\n\n"
        "The rear is the clever bit. Instead of a single door that lifts, there are two halves that swing out and up like wings, making loading easier. The "
        "cabin is a 2+2, and when someone climbs into the back, the upper parts of the front seats fold forward to let them in.\n\n"
        "The engine is a 1.3-liter four from the MZR family, with variable valve timing and a supercharger, and an output of about 150 horsepower. A six-speed "
        "automatic with a manual mode sends it to the front wheels. It is a concept car, and Mazda never offered it for sale, but it showed that a small car "
        "could be exciting. The name comes from the Japanese word for wedge." },
    { "mazda_suv_concept_05",
        "The MX-Crossport was a concept shown at the Detroit show in 2005: a compact crossover with sports car styling, made to appeal to American buyers who "
        "liked utility vehicles but wanted a car that looked fast.",
        "American buyers at the time were turning in large numbers to SUVs. Mazda's own Tribute was a sensible but plain truck, and the company wanted "
        "something sportier. The Crossport's answer was to take the shape of the RX-8, with its swollen wheel arches and sharply raked screen, and stretch it "
        "into a taller body.\n\n"
        "It is a show car, so the details are the designers' and not the engineers'. The wheelbase is about 110 inches and the length 182, which makes it "
        "compact for a crossover. The grille is large and low, and the hood flows into the A-pillars. The wheels are big and sit at the corners. The seats are "
        "four individual buckets, in leather.\n\n"
        "The rear seats fold down for cargo, which gives it some practicality. It was meant to show that a crossover need not be dull, and that Mazda's driving "
        "character could carry over into a taller body. The steering wheel is a three-spoke sport design." },
    { "az1_92",
        "The Autozam AZ-1 was a Japanese kei car with gullwing doors and its engine in the middle, sold by Mazda in the early 1990s as a pocket supercar for "
        "the price of an ordinary small car.",
        "Kei cars in Japan are limited in size and engine capacity, with tax and insurance benefits for the owner. In the early 1990s three makers built small "
        "sports cars within the rules: the Honda Beat, the Suzuki Cappuccino and the AZ-1. The AZ-1 is the strangest, with a two-seat body only 45 inches tall "
        "and doors that lift like a wing.\n\n"
        "The engine is a 657 cc three-cylinder turbo, supplied by Suzuki, which sits behind the seats and drives the rear wheels through a five-speed gearbox. "
        "It gives about 63 horsepower, the most that kei makers allowed themselves. The AZ-1 weighs around 720 kg. Suspension is by struts, and discs are "
        "fitted all around.\n\n"
        "Inside there is little more than bucket seats and the controls. The luggage space is tiny, and the car is noisy. It was too much of a toy for most "
        "buyers, and Mazda made it for only a few years. It has since gained a place as a cult car in Japan." },
    { "carol_360_deluxe_62",
        "The Carol 360 was Mazda's entry for families in the 360 cc kei class of 1962: a rear-engined sedan with a four-cylinder engine and a rear window that "
        "slopes inward.",
        "The kei class began in Japan in the 1950s as a way to put the country on wheels, with tight limits on size and engine volume. Most early kei cars had "
        "noisy two-stroke engines, and many were barely more than motorcycles with a roof. Mazda, which had made three-wheel trucks, entered the passenger car "
        "market with the R360 and then, in 1962, with the Carol.\n\n"
        "The body is rounded and pretty, with a reverse-slanted rear window like that of the Ford Anglia, which gives rear passengers room for their heads and "
        "allows a trunk. The engine is an all-aluminum four-cylinder with overhead valves, set at the back, which was a first for a kei car and runs smoothly. "
        "The suspension used rubber springs, and the gearbox is a four-speed.\n\n"
        "The Carol was a modern little car and sold well. Young Japanese drivers of the time found it easy to tune, and they could often be seen with the "
        "wheels reversed to widen the track, and with the rear tilted to a rakish angle. A larger-engined version, the 600, was also sold, and many 360 owners "
        "were rumored to have swapped in the bigger engine." },
    { "murao_rx7_03",
        "This RX-7 belongs to Shingo Murao, a pro drift driver in Japan's D1 Grand Prix series. It is an FC-generation car, tuned for sideways action, and it "
        "is a left-hand-drive import.",
        "The D1 Grand Prix began in 2001 and brought drifting from the mountain roads to the race track, with drivers judged on speed, angle and style. Murao, "
        "nicknamed Gui-Gui, is among its best-known drivers, and he picked the FC RX-7 as his weapon. The car is a left-hand-drive model brought from overseas, "
        "an odd sight on Japanese roads, which is why people notice it.\n\n"
        "Its 13B rotary has a larger turbocharger, an HKS T04R, and a stand-alone engine computer, and it makes close to 400 horsepower. Inside there is a roll "
        "cage and a strut brace, though the car keeps its comfort items, such as air conditioning, since it is also used on the road. The suspension is a Tein "
        "coil-over system tuned to Murao's style.\n\n"
        "It is set up with a sharp response at the front, and plenty of rear grip. Murao says that fast drifts rely on grip, not on a loose tail, so the car is "
        "balanced to keep its tires working through the slide. It is a car that looks wild, but that is built with care." },
    { "roadster_89",
        "The Eunos Roadster, sold abroad as the Miata or MX-5, arrived in 1989 and brought back the cheap, light, open two-seater that many had thought was "
        "gone for good.",
        "By the 1980s the classic British roadsters had vanished, killed by safety rules and rust. Mazda's engineers thought that people still wanted one that "
        "was reliable. The company tested the idea with customers and designers and decided to build it. The car was shown in early 1989 and was an instant "
        "success. The design brief took the lightness of the Lotus Elan as its model.\n\n"
        "Everything is simple: a 1.6-liter four-cylinder engine with twin cams, in front, driving the rear wheels through a five-speed gearbox. It makes "
        "roughly 120 horsepower. Double wishbones at every corner, discs all around, and a weight of about a ton, give it a lively feel. The Mazda team named "
        "its goal jinba ittai, rider and horse as one.\n\n"
        "The car was neither the fastest nor the most powerful. What counted was the feeling: the small shifter, the direct steering and the sound of the "
        "engine. Hundreds of thousands were sold, and rival makers rushed to copy the idea. Many people started their motoring lives with one." },
    { "roadster_j_lim_91 miata_j_lim_91",
        "In 1991 Mazda made the J-Limited, a special edition of the Roadster for Japan. The car is still the light, simple two-seater, now in a yellow of its "
        "own.",
        "By its third model year the Roadster had become an enormous hit, and Mazda found that buyers in Japan liked to have something special. The company "
        "offered a series of limited editions, with names that spelled out their rank. The J-Limited was one of the first, and only a small number were built.\n\n"
        "The base for all of them is the same car that arrived in 1989: a front-engined, rear-drive roadster with a twin-cam 1.6-liter four-cylinder. It is a "
        "very simple design. The engine is behind the front axle, the gearbox is bolted to it, and a rigid frame links the gearbox to the rear axle, so the "
        "whole drivetrain moves together. That layout keeps the car responsive.\n\n"
        "What you notice most is how little there is. The car weighs under a ton, the cabin is small, and the top folds by hand in a few seconds. On a twisty "
        "road at modest speeds it is one of the cheapest ways to feel that you are driving fast." },
    { "roadster_j_lim2_93 miata_j_lim2_93",
        "The second J-Limited was another special edition of the Roadster for Japan, built in 1993, when Mazda was growing the car's range and getting ready to "
        "give it a larger engine.",
        "The Roadster had been on sale for four years, and Mazda was still looking for ways to keep it fresh. Special editions were the answer. Each had its "
        "own paint and trim, and some added extra equipment. Building few of them kept them special.\n\n"
        "Like all the first-series cars, this one is a compact open two-seater with the engine up front and the drive at the rear. The suspension is by double "
        "wishbones on all four wheels, and there are discs at each corner. The steering is light and direct, and the front and rear weights are close to even. "
        "In the second half of 1993 the 1.8-liter engine arrived in the range.\n\n"
        "It is the sort of car that makes no excuses. The wind blows in, the exhaust is loud, and the gearbox clicks through its gates. If you like the "
        "simplicity of the early Roadster, this special edition is a good illustration of it, and it is a part of the reason that the model sold well." },
    { "roadster_vspl2_93 miata_vspl2_93",
        "The V-Special Type II was one of the more comfortable trims of the Roadster in Japan, for those who wanted a little luxury on the lightweight "
        "two-seater.",
        "Mazda sold the Roadster in several grades, and the names of the grades told buyers what to expect. The V-Special was the dressy one, known for green "
        "paint and tan leather, and it was updated as the car aged. The Type II followed the first V-Special and kept its approach: a few well-chosen extras on "
        "top of a very good basic car.\n\n"
        "The chassis was what Mazda cared about. A twin-cam four sits behind the front axle, the gearbox is attached to a rigid frame running back to the "
        "differential, and the wheels are hung from double wishbones. There are few electronic aids, and the weight is under a ton. All of this adds up to a "
        "car that a driver can understand within minutes of getting in.\n\n"
        "This was the year in which the Roadster was moving from the 1.6-liter to the 1.8-liter engine, so it is the end of the first chapter of the car's "
        "story. Fans of the original often prefer the lighter, revvier feel of the early cars. For anyone who wants to know why the Miata won hearts, this trim "
        "is a fine place to start." },
    { "roadster_sspl1_95 miata_sspl1_95",
        "The S-Special Type I came from the middle of the first-generation Roadster's life, when Mazda was refining the car and selling it in more variations "
        "than ever.",
        "By 1995 the Roadster had been on sale for six years, and it was still a bestseller. Mazda made small changes to the car: new final gearing, a revised "
        "flywheel and a series of improvements that created what the company called the Series II. The S-Special was the sporty trim, with Bilstein dampers.\n\n"
        "The Roadster of this period has a 1.8-liter twin-cam four that makes around 130 horsepower, and a five-speed gearbox that sends power to the rear "
        "wheels. There are double wishbones at each corner. It still weighs about a ton, and it is still a car about which the driver can think of nothing but "
        "driving.\n\n"
        "The Roadster inspired an entire generation of small, open sports cars, and some of them were quite good. Few of them were as friendly to drive. It is "
        "not an especially fast car, but in the hands of a beginner or an expert it offers a lot of pleasure. It remains a model with a worldwide fan base." },
    { "roadster_vr_lim_95 miata_vr_lim_95",
        "The VR-Limited was a special edition of the Roadster in 1995, built in a small run for the Japanese market, and one of several special-color editions "
        "of the first generation.",
        "By the mid-1990s, Mazda had learned how to make the most of its roadster. The base car was by then a world-wide success, and Japanese buyers wanted "
        "something to set theirs apart. Limited editions were an easy way to do it, and each came with a special color and extra equipment.\n\n"
        "Underneath it is the same car as ever. The 1.8-liter twin-cam four sits in front and drives the rear wheels, and the suspension has double wishbones "
        "at each corner. The body is a steel monocoque with a frame that links the gearbox and the differential, making the car feel solid. Mazda used the same "
        "recipe in all its Roadsters, and varied the details.\n\n"
        "Someone who knows the car is likely to say that it is balanced rather than quick. With the top down, it is a car that makes ordinary roads "
        "interesting. Special editions like this one were made in small numbers." },
    { "roadster_sr_lim_97 miata_sr_lim_97",
        "The SR-Limited was one of the last special editions of the first-generation Roadster, built in 1997 as the car approached the end of its run and the "
        "arrival of a successor.",
        "The Roadster had been on sale for eight years. By the end of 1997 Mazda had built more than 400,000 of them. The company marked the end of the first "
        "series with some special editions, and this is one of them.\n\n"
        "It is the familiar recipe: a 1.8-liter twin-cam four in front, five speeds, rear-wheel drive, and double wishbones all around. It still has the pop-up "
        "headlamps that gave the first car its friendly face. The sense of the car being a part of the driver, which Mazda summed up as rider and horse in one "
        "body, is stronger here than in most newer cars.\n\n"
        "A new Roadster came in 1998 with fixed headlamps, and it was a better car in many ways. But those who know the first generation tend to remember its "
        "lightness. If you want to find out what Mazda started in 1989, the final special editions of this model are a good way to do it." },
    { "roadster_18rs_98 miata_18rs_98",
        "The second-generation Roadster arrived in 1998 with fixed headlamps and a stiffer body. The 1.8 RS is the sporty trim, with the same lightweight "
        "concept and a little more power.",
        "Mazda had a hard job: to improve a car that was already loved. The engineers kept the formula of a front-engined, rear-drive, two-seat roadster, and "
        "gave it a new body, with a rounder face and no pop-up lamps. They also pushed the rider and horse idea further. The car weighs about the same as the "
        "old one.\n\n"
        "The 1.8-liter four makes more power than the first-generation version, around 140 horsepower, and sends it to the rear wheels via a five-speed "
        "gearbox, with a six-speed available. The chassis is stiffer than before, and the suspension still uses double wishbones all around. Mazda also made "
        "the car safer, with a more rigid structure.\n\n"
        "The new car did not break the spell. Reviewers said it was better to drive and more refined, and buyers continued to line up for it. The RS grade is "
        "the one with the sports setup, and it was the first choice for people who intended to use their cars for fun. The fixed headlights were controversial "
        "at first." },
    { "roadster_rs_00 miata_rs_00",
        "In 2000 the Roadster got a mid-life update with a new version of its 1.8-liter engine, and the RS became a quicker car, with sequential valve timing "
        "and a stiffer body.",
        "Mazda had launched the second-generation car in 1998, and for the 2001 model year it applied what it had learned. The change concerned the engine, "
        "which received a variable valve timing system. The company calls it S-VT, for sequential valve timing. It made the engine more responsive and brought "
        "a rise in power to about 160 horsepower.\n\n"
        "Along with the power came changes to the body, with extra reinforcement to cope with the greater output. The RS is the sport trim, with a choice of "
        "five or six speeds, and the chassis, with its double wishbones, balanced weight and short wheelbase, remains the same sort of design that Mazda has "
        "always used. The car weighs close to 1,000 kg and is lively on most roads.\n\n"
        "It is a minor but welcome improvement to a car that was already good, and shows the way that Mazda works, with small steps. The Roadster of this era "
        "remains among the most popular choices for people who want an affordable and fun car. It also became a favorite of club racers, who like the way it "
        "responds to simple changes." },
    { "roadster_1600_nra_04 miata_1600_nra_04",
        "The 1600 NR-A is a Roadster built for club racing: a stripped-down car with the small 1.6-liter engine, aimed at drivers who enter one-make races and "
        "want a car ready to go.",
        "The Roadster is one of the most raced cars in the world, and Mazda has long encouraged it. In Japan there are many club series for it. For these, it "
        "sold a version with the equipment cut back to what a competitor needs, so that buyers did not have to start from a road car and strip it out "
        "themselves. That is the NR-A.\n\n"
        "The 1.6-liter four-cylinder is the engine that Mazda kept for the Japanese market, and it is lighter and less powerful than the 1.8. It is joined to a "
        "five-speed gearbox. The car weighs a little less than the other versions, and the cabin has fewer comforts. It has the same double wishbone suspension "
        "and the same balance that make the Roadster fun.\n\n"
        "In a racing series with identical cars, the driver counts for more than the engine, and that is the point. The NR-A is the sort of car that you buy to "
        "learn how to drive fast, and the 1.6-liter engine is less costly to run. It is a no-frills machine, in the tradition of the first roadsters." },
    { "roadster_1800_rs_04 miata_1800_rs_04",
        "By 2004 the second-generation Roadster was in its final years, and the 1.8 RS is the version that shows the car at its most developed: sharper to "
        "drive, and well proven.",
        "Mazda built this generation from 1998. Over the years it improved the body, engine and equipment a little at a time, and its sales stayed strong. A "
        "turbocharged model, the Mazdaspeed Roadster, also joined the line near the end of 2003, but the 1.8-liter engine with variable valve timing remained "
        "the heart of the range.\n\n"
        "That engine is a twin-cam four of 1.8 liters, with around 160 horsepower. It works with a five-speed or six-speed gearbox, and the rear wheels drive. "
        "The RS is the sport grade, with firmer suspension and larger wheels. The body is stiffer than the first of this generation, thanks to reinforcement "
        "added in the year 2000.\n\n"
        "The car feels very lively and light, and it is a good commuter as well as a weekend toy. The Roadster has never needed a lot of power. What it needs "
        "is balance and a sense of connection, and by 2004 Mazda knew how to provide them." },
    { "rx7_gt_lim_85 rx7_gt_lim_eu_85",
        "The second-generation RX-7 arrived in 1985 with a turbocharged rotary, a rounder body and a smarter rear suspension. The GT-Limited was a "
        "well-equipped version of the new car.",
        "Mazda's first RX-7, the SA22C, was small and light. The FC that followed in the fall of 1985 grew up. It is a little wider and taller, and weighs a "
        "good deal more, and its body is smoother and more rounded. Many people called it a baby Porsche 944, and the Porsche was the car it was measured "
        "against. In Japan it was sold as the Savanna RX-7.\n\n"
        "The engine is the 13B, a two-rotor Wankel with 654 cc per rotor and a turbocharger, making around 180 horsepower. The rear suspension uses "
        "semi-trailing arms with a feature that adjusts toe, which helps keep the tail in line when the driver lifts off the throttle in a corner. The chassis "
        "balance is good and the steering light.\n\n"
        "The FC was a big success, especially in the US, where it sold in large numbers and did well in racing. A convertible followed in 1987." },
    { "rx7_gtx_90 rx7_gtx_eu_90",
        "The GT-X was the late FC RX-7: the same two-seat rotary coupe from 1985, with the improved turbocharger and sharper details Mazda added before the car "
        "was replaced.",
        "The FC had been on sale for more than four years, and Mazda used the time to refine it. In 1989 Mazda raised the compression ratio of the 13B and "
        "reworked its turbocharger, and the engine gained about 20 horsepower, bringing it to about 200. It was smoother and more responsive in the middle of "
        "the rev range.\n\n"
        "Under the body, the car is conventional for a Mazda sports car: front-engined, rear-wheel drive, with struts at the front and a rear suspension that "
        "uses lateral links and semi-trailing arms to keep the tires planted. The rotary is compact, so it sits low and far back, and the weight is shared "
        "almost evenly.\n\n"
        "The FC remained in production until 1991. By then the competition had caught up in power, but few of its rivals matched the way the RX-7 felt to "
        "drive. The GT-X is among the best-balanced versions." },
    { "rx7_a3_90 rx7_a3_eu_90",
        "The Infini series was Mazda's name for its sportiest special editions of the FC RX-7, and the Infini III of 1990 was a limited-run version made for "
        "people who wanted the sharpest one.",
        "Mazda used the Infini name several times on the FC, beginning with the first in 1986. Each one was the most sporting version available at the time, "
        "built in small numbers and sold quickly. The aim was to bring together the best chassis tuning and a few lightweight parts into a car with a more "
        "focused character.\n\n"
        "The basic car is the FC, a rotary coupe with the 13B turbo engine behind the front axle and drive to the rear wheels. The Infini versions were "
        "two-seaters, with BBS alloy wheels, firmer shock absorbers and a reduction in weight where possible, including an aluminum hood. The engine received "
        "the changes of the last series, with a reworked turbo and higher compression, so it was the quickest of its kind.\n\n"
        "It is a car made for enthusiasts. Later, Mazda used the related name Efini for the dealer network that sold the next generation. Because they were "
        "made in small runs, Infini cars are rare." },
    { "rx7_r_91 rx7_r_eu_91 rx7_r_93 rx7_r_eu_93",
        "The third RX-7 went on sale at the end of 1991, sold by Mazda's new Efini dealers. A sequential twin-turbo rotary, a low body and a lot of aluminum "
        "made it one of the best sports cars of its day. The Type R was the sporty grade.",
        "Mazda had a lot to prove. Its second RX-7 had been a success, but the competition was getting faster, and the engineers decided on a clean sheet. The "
        "car they drew is lower and wider than its predecessor, with curved lines that hug the wheels, and weighs far less than anyone expected, a bit more "
        "than 1,200 kg.\n\n"
        "The 13B engine gets two turbochargers working in sequence: one for quick response at low revs, and a second that joins in higher up, to give about 255 "
        "horsepower with little lag. The suspension is a double wishbone at each corner, with light parts, and the hood is aluminum. The weight is balanced "
        "almost equally front to back.\n\n"
        "Reviewers around the world praised the way the FD drove. It had grip, precision and feedback that few cars could match, whatever the price. The Type R "
        "is a driver's choice, with a manual gearbox and a firmer set-up. Mazda sold it in Japan." },
    { "rx7_r_s_95 rx7_r_s_eu_95",
        "The RX-7 of the mid-1990s showed how a rotary sports car could be made to run well with two turbochargers working in turn, and the R-S was among the "
        "sporting grades on sale.",
        "The FD arrived in 1991 with a 13B rotary engine of two rotors, each displacing 654 cc, and by 1995 it had been refined for several years. The turbos "
        "work in sequence. The first spins up fast and gives power from low revs, and then the second joins in around the middle of the range, so that the push "
        "is smooth all the way to the red line.\n\n"
        "The car is designed around the engine's small size. It is mounted low and far back, in what is known as a front-midship position, and the result is a "
        "weight distribution that is close to 50 to 50. The body uses aluminum for the hood and for some suspension parts, and the whole car weighs not much "
        "more than 1,200 kg.\n\n"
        "It is a very capable driver's car. The steering is quick and has plenty of feel, and the car is easy to place. It needs care, because the rotary can "
        "be thirsty and a hard driver may find its limits suddenly. For anyone who enjoys the sensation of a smooth engine that revs freely, it has few equals." },
    { "rx7_rs_96 rx7_rs_eu_96",
        "For 1996 Mazda gave the RX-7's rotary a little more power and the body a stiffer structure, making the car better at what it already did well. The RS "
        "was one of the grades.",
        "By the middle of the 1990s the FD was already a favorite of the road tests. Mazda did not stand still. The company worked on the engine each year and, "
        "in 1996, raised the output of the 13B twin-turbo to about 265 PS. At the same time, it made the body more rigid and refined the anti-lock braking "
        "system.\n\n"
        "The result was a car that responded sharply to every input. The engine is compact and light, which allows the car to be low and agile. The two turbos "
        "work in a sequence, with the second switching in at a mid-range speed, so the car has strong pull from about 4,000 rpm to the limiter. It is a "
        "surprisingly quiet and smooth engine for an enthusiast's car.\n\n"
        "The RX-7 is not a car for those who want a softer ride, and it is not cheap to run. What it offers is the feeling of a pure sports car, with an engine "
        "unlike any other." },
    { "rx7_rz_92 rx7_rz_eu_92 rx7_rz_93 rx7_rz_eu_93 rx7_rz_95 rx7_rz_eu_95 rx7_rz_96 rx7_rz_eu_96",
        "The Type RZ was the lightest and most focused of the third-generation RX-7s, a limited edition for Japan made for those who wanted to get the most "
        "from the chassis.",
        "Mazda made the RX-7 lighter than most sports cars in the early 1990s, but for some customers it was not enough. The RZ answered with a package that "
        "trimmed weight and sharpened the car. It was offered in limited numbers. Over the years the RZ was brought back, with changes of color and detail.\n\n"
        "The basis is the same car as the other FDs: a 13B rotary engine with two sequential turbochargers, a five-speed manual gearbox and rear-wheel drive. "
        "The body is low and wide, and the hood is made of aluminum. For the RZ, Mazda used lighter alloy wheels, uprated shock absorbers and firmer springs, "
        "and left out some of the comfort items, so the car is leaner than the standard model.\n\n"
        "The RZ is a car made for drivers who think of the car as an instrument. It is demanding and rewarding, with response that few cars can match. Only "
        "small numbers were built." },
    { "rx7_rsr_97",
        "The Type RS-R was a sporty trim of the RX-7 in the later years of the third generation, for those who wanted a quick road car with a tuned chassis.",
        "By 1997 the RX-7 had been on sale for six years. It was still one of the fastest and most exciting cars from Japan, and Mazda worked to keep it fresh. "
        "The company offered a range of grades, each aimed at a different taste, and the RS-R was one of them.\n\n"
        "The core of the car is the 13B rotary, with two turbochargers that work in sequence for a smooth and wide spread of power. In these years the engine "
        "made close to 265 PS. The compact size of the rotary allows it to sit well back, and the car's weight is evenly divided. A double wishbone suspension "
        "is fitted at all four corners, and the rear wheels drive.\n\n"
        "On the road, the FD rewards the driver who takes time to learn it. The steering is light and sharp, and the car grips tightly. Its looks, with the "
        "round tail and low nose, have aged very well. The rotary engine is not for everyone, since it uses a lot of fuel, but those who like the high-revving "
        "character often find that nothing else will do." },
    { "rx7_rs_98 rx7_rs_00",
        "By the end of the 1990s the RX-7 had reached the top of Japan's informal power limit, 280 PS, and its rotary engine ran cooler than before. It was the "
        "last and most powerful form of the car.",
        "Japanese makers had agreed among themselves not to sell cars with more than 280 PS, and Mazda took the RX-7 up to that figure after improving the "
        "cooling of its 13B engine. The sequential twin turbos and low weight meant that the car had a power-to-weight ratio like that of many exotic cars, "
        "with about 0.22 PS for each kilogram.\n\n"
        "The body of these later cars got small changes at the front and rear, but the shape is still that of 1991. The suspension was refined and the brakes "
        "were improved. The RS grade was one of the sporting versions, and a good choice for drivers who wanted the most from the car.\n\n"
        "The RX-7 was a car for enthusiasts, and sales had fallen in the late 1990s. Many people were sorry when production came to an end in 2002. Tuners have "
        "found that the rotary engine can be pushed a very long way." },
    { "rx7_rz_00",
        "The 2000 Type RZ was one of the last of the lightweight RX-7s, a Japan-only special edition with the full 280 PS, a manual gearbox and no frills.",
        "By the end of the 1990s the RX-7 was in the late part of its life, with sales falling and new rules for emissions on the way. Mazda decided to give "
        "the car a farewell, in the form of a series of limited editions. The RZ was the most hard-core of them. It was built in small numbers and was sold out "
        "in short order.\n\n"
        "It is a car that does a lot with little. The 13B two-rotor engine, with its two turbochargers, has been developed over nine years to give about 280 "
        "PS. The rotary is smooth and loves high revs. The chassis is built around a low weight, a short wheelbase and double wishbones, and the car weighs "
        "about 1,300 kg, despite the strong engine and the reinforced chassis.\n\n"
        "The RZ focuses on speed and nothing else: lighter wheels, sporty seats, stiffer dampers and a small amount of sound deadening. Each of these things "
        "makes the car a little more demanding, and a little more rewarding." },
    { "rx7_r_br_01",
        "The Type R Bathurst R was one of the last special editions of the third-generation RX-7, sold in Japan in 2001. The name points to Bathurst, a circuit "
        "in Australia where RX-7s raced for years.",
        "By 2001 the RX-7 had been on sale for ten years, and Mazda was marking its end with a series of special models. The Bathurst R was one of them. It was "
        "built from the sports grade, the Type R, and the company added a number of equipment items and changes to the chassis, including some tweaks to the "
        "suspension.\n\n"
        "Underneath, it is the same fast, light car as always. The 13B rotary has two turbochargers that work in sequence and, in its final form, makes about "
        "280 PS. The body is low, with a wide stance and a large rear wing. Aluminum is used for the hood and for parts of the suspension, helping to keep the "
        "weight near 1,300 kg. The weight is evenly shared between the axles.\n\n"
        "The car shows the RX-7 at the end of its run: a mature design that had been refined year after year. Mazda would take a break from rotary sports cars "
        "when the FD ended, before returning with the RX-8." },
    { "rx7_lm_race_00",
        "This Gran Turismo creation imagines an RX-7 prepared for endurance racing, with a three-rotor engine from the Eunos Cosmo behind a wide-bodied, "
        "wing-covered shell. It is not a real race car.",
        "The idea is simple: take the best-known rotary road car and ask what it would look like as an endurance racer. Gran Turismo's designers started with "
        "the FD RX-7 and took out its two-rotor 13B. In its place they fitted the 20B, a three-rotor engine used in the Eunos Cosmo, with sequential "
        "turbochargers, and tuned it to produce a figure close to 500 horsepower.\n\n"
        "The body is wider to fit racing tires. It has a deep front spoiler with fog lamps built in, fixed headlights instead of the pop-up units, side fins, a "
        "vented hood, a big rear wing and a roll cage. Despite all this, the car weighs not much more than a ton, because the rotary engine is compact and the "
        "standard car is already light.\n\n"
        "The result is exciting to drive, with the thin, high-pitched wail of a rotary at full tilt. Because the car is not a real racer, it comes with no "
        "history of its own, but it fits in well with the story of Mazda's racing efforts, which include the rotary-powered 787B that won at Le Mans in 1991." },
    { "rx8_concept_01 rx8_tmv_01",
        "The RX-8 concept cars of 2001 gave a first look at Mazda's plan to return to rotary sports cars, with a four-seat body, doors that open from the "
        "middle and a new kind of engine.",
        "When the RX-7 neared the end of its life, Mazda did not want to give up the rotary, which was its symbol. But the old turbocharged engine was too "
        "thirsty, and a two-seat sports car sold in limited numbers. So the company came up with the idea of a coupe that seated four, with a roomy cabin. The "
        "first hint came with a concept called RX-Evolv, in 1999.\n\n"
        "The concepts of 2001 showed more of the plan. They had rear-hinged back doors that opened with the front ones, with no pillar between, so people could "
        "get into the rear seats without difficulty. They also had a new rotary, the Renesis, with ports in the side of the housing, which burned cleaner and "
        "revved higher. The engine was set well back in the body, behind the front axle.\n\n"
        "The production car followed in 2003, and kept the main ideas of these shows. These concept versions were show cars, and they differed from it in their "
        "details. Their purpose was to prepare the public, and the sports car crowd, for a rotary that did not carry the usual turbo hiss." },
    { "rx8_lm_01",
        "A Gran Turismo what-if: an RX-8 dressed for Le Mans in the colors of the 787B, with a larger, wing-topped body and a rotary tuned for the long "
        "straights.",
        "The RX-8 had been designed as a sports car for the road, but a rotary engine and a low, rigid body made it a natural for the track. Gran Turismo's "
        "designers took the idea one step further and created a version for endurance racing. It is a game original, built for Gran Turismo, and was never "
        "entered at Le Mans.\n\n"
        "Its two-rotor Renesis engine is boosted by a turbocharger in this version, and is tuned for high power at the top of its rev range, the kind needed to "
        "hold full speed along the long Mulsanne straight. The body has a huge rear wing and an underbody tray at the front, which together give a lot of "
        "downforce. The shape is that of the RX-8 coupe, so it keeps its odd rear doors.\n\n"
        "The paint mimics the orange and green of the Mazda that won in 1991, in a nod to the company's most famous day. It is a car made to give pleasure to "
        "fans, and there is no more to it than that. Few things sound as good as a rotary racing car at full speed." },
    { "rx8_03 rx8_typee_03 rx8_types_03",
        "The RX-8 was the rotary sports car for the new century: a four-seat coupe with doors that open from the middle, an engine that revs to 9,000 rpm and a "
        "body that stays well balanced.",
        "When Mazda decided to replace the RX-7, it did not want to build another two-seater with a turbo. Instead it designed a car with four seats, a "
        "practical interior and a rotary that did not need a turbocharger. To make the back seats usable, the designers gave it small rear doors, hinged at the "
        "back, which open like a clamshell with no pillar in the way.\n\n"
        "The engine is called Renesis. It is a two-rotor Wankel with its intake and exhaust ports in the side of the housing, which makes it cleaner than the "
        "old rotary and lets it rev higher. Depending on the version it makes about 210 to 250 PS. The engine is mounted well behind the front axle, and the "
        "weight is divided almost equally between the front and the rear.\n\n"
        "The chassis was highly rated, and the car steered with quick, clean precision. It is more comfortable than the RX-7 was, and a little less rowdy. Its "
        "Renesis rotary won the International Engine of the Year award in 2003." },
    { "lutecia_renaultsport_20_02",
        "The Clio Renault Sport 2.0, sold in Japan as the Lutecia, is a small French hatchback with wide arches, a free-revving two-liter engine and a chassis "
        "that rewards a bold driver.",
        "Renault's sports division had already made two famous Clios, the 16V and the Williams. In 1999 it launched the first one to carry the Renault Sport "
        "name outright, built on the second-generation Clio shell and known in Europe as the 172, after its power rating in PS. It was a car for people who "
        "wanted their commute to feel like a rally stage.\n\n"
        "The engine is a 2.0-liter four-cylinder with sixteen valves and variable valve timing on the intake side, based on a unit from the larger Renault cars "
        "and reworked for this job. It makes 172 PS and drives the front wheels through a five-speed gearbox. At the front are struts, and at the back trailing "
        "arms, with firm settings and bigger brakes, and it rolls on light alloy wheels.\n\n"
        "The Clio is a small car, so every bit of its grip is felt through the wheel. It is quick on a twisty road, noisy and bouncy, with a hint of lift-off "
        "oversteer if the driver gets clumsy. French hot hatches had a loyal following for good reason, and this one is among the best from its period." },
    { "lutecia_sport_v6_01",
        "The Clio V6 is a hot hatch pushed to its limit: Renault took out the back seats, put a 3.0-liter V6 behind the driver and made a mid-engined car that "
        "looks like a family Clio on steroids.",
        "Renault Sport wanted a halo car for the second-generation Clio. There was no room for a big engine under the hood, so the engineers set it in the "
        "middle, where the rear seats had been. The engine, a three-liter V6 used in the larger Laguna, makes about 230 horsepower. It drives the rear wheels "
        "through a six-speed manual gearbox.\n\n"
        "Tom Walkinshaw Racing, the British firm that ran racing teams and built cars for Jaguar, was brought in to develop the car and build it in Sweden. The "
        "body is wide, with big air intakes behind the doors, and the suspension was designed for the new layout, with struts at all four corners. The tires "
        "are wider at the back than the front.\n\n"
        "The result is a short, wide car that accelerates quickly and turns in sharply. It also has a reputation for being a handful at the limit, because the "
        "engine sits behind the driver, and a driver who lifts off in a corner may find the tail coming round. It is a rare, loud and unforgettable car, and "
        "still one of the strangest hatchbacks ever made." },
    { "lutecia_sport_v6_2_03",
        "The second series of the Clio V6, shown in late 2002, kept the mid-engined formula and added power and better manners. The engine now makes about 255 "
        "PS.",
        "The first Clio V6 had thrilled and frightened people in equal measure. The reviews praised its looks and its speed, but warned that it could bite the "
        "unwary. Renault Sport listened. In October 2002, in Paris, it presented the revised version, known as Phase 2, and it addressed most of the "
        "complaints.\n\n"
        "The 3.0-liter V6 was tuned to make 255 PS, which is roughly 250 horsepower, and revs higher than before. The suspension geometry changed, and a new "
        "subframe was added at the rear, which makes the back of the car more stable. The wheels grew to 18 inches, and the front got a more aggressive look, "
        "with a new bumper and lights.\n\n"
        "The car is still short and tail-heavy, and it demands respect. But it is more predictable than the first one, and the extra power makes it a rapid "
        "machine on a twisting road. Its engine note is something special, a deep, hard-edged howl that fills the cabin. It is one of the great fun cars of the "
        "early 2000s." },
    { "lutecia_sport_race_00",
        "The Clio V6 Trophy was a one-make racing car: a Clio with a 3.0-liter V6 behind the driver, built by Renault for a series in which amateurs could race "
        "a mid-engined machine.",
        "Renault had run a Clio Cup for years, in which drivers raced front-drive hatchbacks. As the series grew, many entrants asked for something more "
        "powerful. The answer was a Clio unlike any other, with the engine from the Laguna moved to the middle of the car. It was developed in 1999 for the "
        "Trophy series.\n\n"
        "Tom Walkinshaw Racing, the company that was also running the Arrows Formula 1 team at the time, prepared the car. The V6 produced about 227 horsepower "
        "in this form, and the track was widened, with a redesigned suspension using struts at all four wheels. It had a roll cage, a racing seat and a "
        "stripped interior.\n\n"
        "The series was a success. It ran at famous tracks such as Monaco, Estoril and the Nurburgring, and the cars fought each other hard. Because they were "
        "all identical, it was a test of driver skill. Renault also sold a road version with the same layout, which had many of the same virtues and faults." },
    { "mini_one_02 mini_cooper_02",
        "The new MINI was launched by BMW in 2001. It looks like a modern copy of Alec Issigonis's 1959 classic, and it is a good deal bigger, but it has the "
        "same cheerful face and sense of fun.",
        "BMW owned Rover for some years and, when it broke the company up in 2000, it kept the Mini name. The company's engineers were told to build a new car "
        "that would recall the old one without copying it. It has big round headlamps, a short nose, and the wheels pushed right out to the corners, which "
        "gives it a very stable stance and gives the driver a sense of connection to the road.\n\n"
        "The body is much bigger than the 1959 car, partly because of modern safety rules, and the engine is a 1.6-liter four, built in Brazil and shared with "
        "Chrysler at the time. It sits across the nose and drives the front wheels. The suspension is firm and the steering quick, so the car has more go-kart "
        "feel than most of its rivals.\n\n"
        "It quickly became a hit across Europe and America. Buyers loved the looks, the fun and the long list of options that let them personalize it. The new "
        "Mini proved that nostalgia and modern engineering can work together, and it did much to make small cars fashionable again." },
    { "mini_cooper_s_02",
        "The Cooper S added a supercharger to the new Mini's 1.6-liter engine, plus a six-speed gearbox and firmer suspension. A scoop on the hood tells you at "
        "once that this one is a hot hatch.",
        "The Mini that BMW launched in 2001 was fun, but the company knew it needed a faster version. The Cooper name had long been linked to sportier Minis, "
        "and John Cooper, who built Formula 1 cars, had worked with the original makers on the first of them. The S went on sale in 2002 as a modern version of "
        "that idea.\n\n"
        "The engine is the same 1.6-liter four as in the other models, but it has an intercooled supercharger, which raises power to more than 160 horsepower. "
        "That is about 50 horsepower more than the Cooper. A six-speed manual gearbox sends it to the front wheels. The brakes are larger, and there is a "
        "stiffer set-up of the chassis, and the car comes with larger wheels.\n\n"
        "It is quick, and it corners like a go-kart, though the ride can be hard on bumpy roads. The supercharger whine is part of its character. It was a "
        "quick success, and showed that a small car could be a serious performer." },
    { "mini_cooper_13i_98",
        "The Mini Cooper 1.3i was one of the last of the original Minis: the 1959 design, with a fuel-injected 1.3-liter engine and the stripes and fog lamps "
        "that fans love.",
        "Alec Issigonis drew the Mini to be small and cheap, with the engine turned across the nose and the gearbox beneath it, so that most of the car was "
        "left for passengers. Front-wheel drive and a wheel at each corner gave it handling that astonished the world. In the 1960s the racing-car maker John "
        "Cooper helped to develop sporty versions that won the Monte Carlo Rally.\n\n"
        "The Cooper name was brought back in 1990, after a gap, and the car stayed in production in this form until 2000. The 1.3-liter engine is an old "
        "four-cylinder with overhead valves. With fuel injection and a catalytic converter, it makes about 60 horsepower, and a four-speed gearbox sends it to "
        "the front wheels. The suspension uses rubber cones, and it is small and light.\n\n"
        "It is not fast by modern standards, but in the Cooper the cheerful engine and tiny size make it a great deal of fun. After more than forty years it "
        "was still on sale, nearly unchanged." },
    { "mini_marcos_gt_70",
        "The Mini Marcos was a tiny fiberglass coupe built around Mini parts. It was light, slippery and cheap, and in 1966 one of them ran at Le Mans.",
        "Jem Marsh and Frank Costin started Marcos in 1959, and the company's name came from their two names. Costin was an aerodynamicist who had worked on "
        "race cars and aircraft, and he knew how a smooth shape could add speed without extra power. The Mini Marcos was their way of applying that idea to the "
        "most popular small car in Britain.\n\n"
        "The car has a one-piece fiberglass shell, a coupe shape with a low nose and a tapering tail, with the Mini's engine and gearbox, and its front "
        "subframe, fitted into it. Any engine from the Mini range could be used, and because the car weighs much less than a Mini, and slips through the air "
        "better, even a modest engine gave strong performance. It handles very well.\n\n"
        "In 1966 one finished the 24 Hours of Le Mans, an impressive result for a car with such a small engine. Production ran from 1965 to 1974, and several "
        "hundred were made, many of them supplied in kit form for buyers to put together. The design returned later in small numbers under a new name. It is a "
        "cheerful reminder of what British specialist makers could do." },
    { "minolta_toyota_88cv_89",
        "The 88C-V was Toyota's first Group C car with a V8 instead of a turbocharged four, a lightweight prototype that raced in Japan and at the World "
        "Championship round at Fuji.",
        "Toyota had raced Group C sports prototypes since the mid-1980s with a turbocharged four-cylinder engine. By 1988 the competition was moving ahead, and "
        "the four was lacking in power, economy and durability. So Toyota developed a new engine: a twin-turbo 3.2-liter V8, with a good spread of power and "
        "torque, which made it easier to drive and kinder on fuel.\n\n"
        "The engine was put into a new body made of carbon fiber. The car was short, with a narrow track, and in early tests it handled badly, so the engineers "
        "spent time fixing it. It made its racing debut in the All Japan Sports Prototype Championship in July 1988, where it ran at the front for a short time "
        "before retiring with a mechanical problem.\n\n"
        "At the World Championship round in Japan, it qualified well but finished far down. After the season the team made many changes and developed the car "
        "into the 89C-V, which kept the 3.2-liter V8. It was one early step in the long climb of Toyota's Group C program, and the new V8 was the base for "
        "later cars." },
    { "mugen_motul_civic_87",
        "The Mugen Motul Civic won its class in every round of the 1987 Japanese touring car season, giving Honda the constructors' title in Group A.",
        "Mugen is the tuning company founded by Hirotoshi Honda, the son of Honda's founder, and its name means without limit. The firm had been working on "
        "racing Hondas for years. The car it chose for Group A was the Civic Si, with its twin-cam 1.6-liter engine, which suited the class of 1.0 to 1.6 "
        "liters.\n\n"
        "The car carried the number 16, and was shared between Osamu Nakako and Hideki Okada. It raced in Division 1, for the smallest engines, but it was so "
        "quick that it passed bigger cars in the higher divisions as well. In the opening race, in the wet, its front-wheel drive helped it against rear-drive "
        "rivals, and it passed a BMW 635CSi on the way to second overall.\n\n"
        "At Tsukuba, in hot weather, it took second place overall again. It won its class in all six rounds, and so Honda received the title for constructors. "
        "A small hatchback beating much bigger and more powerful cars is a big part of why people remember it." },
    { "mugen_s2000_00",
        "This is a Honda S2000 as Mugen's engineers like it: more air in, better exhaust, a firmer suspension, and aerodynamics tested in a wind tunnel, with a "
        "carbon hood and hardtop.",
        "The S2000 was already a very good car when it went on sale in 1999, so there was little room to improve it. Mugen, the tuner started by Honda's "
        "founder's son and a racing constructor in its own right, saw it as a chance to show how a pure sports car could be made faster for the track. This "
        "version was made for circuit use but can be driven on the road.\n\n"
        "The changes to the 2.0-liter engine are limited to the intake and exhaust. A lightweight intake box increases air flow at high revs, and an exhaust "
        "with a 4-2-1 manifold and a titanium muffler lets the engine breathe more freely. The rest of the engine was left alone.\n\n"
        "The suspension is a height-adjustable kit with dampers whose settings can be changed, and special wheels. The front and rear aero parts make downforce "
        "at speed with little drag, and the carbon hood and hardtop save weight. The ride is firm and the exhaust a little loud, but in return, the car is very "
        "quick and precise on a circuit." },
    { "_190e_evo2_91",
        "The Evolution II was the wildest version of Mercedes' small sedan, a road-going homologation special with a huge rear wing, wide arches and a "
        "2.5-liter, 16-valve engine.",
        "In the mid-1980s Mercedes came back to racing with the compact 190 E. A 16-valve head, developed with Cosworth, was added to the 2.3-liter four to "
        "make the 190 E 2.3-16, and in 1986 it began to race in the German touring car series, the DTM. BMW's M3 soon proved faster, so in 1988 Mercedes "
        "enlarged the engine to 2.5 liters, and a limited road version, the Evolution, was sold in 1989.\n\n"
        "The Evolution II followed in 1990. Its fenders bulge to cover wide tires, the front has a deep spoiler, and the rear wing is so big it hangs over the "
        "tail. The engine was uprated to about 235 PS, and the car was tightened up all over. Only 500 were built, in order to meet the rules that required a "
        "certain number of road cars.\n\n"
        "On the track it paid off. In 1992 the racing version dominated the DTM season, and Mercedes drivers took the top places in the points. The Evo II is a "
        "car that looks like a family sedan which has been to the gym, and it is one of the best-loved Mercedes of its time." },
    { "a160_98",
        "The A-Class was Mercedes' first small front-drive car, a short, tall hatchback with a double floor that slides the engine beneath the passengers in a "
        "crash. This A 160 has the 1.6-liter engine.",
        "Mercedes had built big, expensive cars for decades. By the 1990s it wanted a car for city drivers, and for younger buyers who could one day move up to "
        "a larger model. It showed a study at Frankfurt in 1993, and the production car went on sale in 1997. The idea was to get as much room as possible into "
        "a very short body.\n\n"
        "The floor is a sandwich of two layers, with the engine and gearbox mounted at an angle in the front, so that they slide below the cabin in a "
        "collision. The 1.6-liter four-cylinder engine drives the front wheels. The seating position is high, giving a good view of the road, and the car feels "
        "solid at speed.\n\n"
        "Soon after the launch, magazines found that the car could tip over in a sharp swerve test. Mercedes stopped deliveries, added stability control and "
        "revised the suspension, and sold the car again within a few months. It was a very public lesson, and the A-Class survived it and sold in large "
        "numbers." },
    { "cl600_00",
        "The CL 600 is a big, quiet, powerful coupe, the two-door version of the S-Class with a V12 engine and an active suspension that almost removes body "
        "roll.",
        "Mercedes' large coupes are cars for people who have a lot of money and a long way to go. The CL of 1999 was based on the S-Class sedan, with a shorter "
        "wheelbase and a lower, smoother body. It looks sportier than the sedan, and has a long hood and a short deck. The doors are long, with no pillar "
        "between front and rear windows.\n\n"
        "The CL 600 has a 5.8-liter V12 with a single overhead cam on each side, about 360 horsepower, and a five-speed automatic. The car's technical party "
        "trick is Active Body Control, a suspension in which hydraulic cylinders at each wheel react to cornering forces, which keeps the body flat in corners. "
        "Despite its length of nearly 200 inches, the car is quite agile.\n\n"
        "The ride is smooth and the interior luxurious. Rivals included the Jaguar XK8. It is a car to cross a continent in comfort, but it also surprises in a "
        "sharper moment with its balance. Over time Mercedes added more powerful engines, including a twin-turbo V12." },
    { "clk55_00",
        "The CLK 55 AMG took the stylish CLK coupe and fitted a big, naturally aspirated V8. It is quick and surprisingly easy to drive in town, and good at "
        "going very fast in a straight line.",
        "AMG began as an independent tuning company in Germany, which made its name by racing Mercedes saloons in the 1970s and 1980s. After a partnership with "
        "the maker, its cars became official. The CLK coupe arrived in 1997, with the look of a smaller E-Class, and AMG's version followed with the 55 badge, "
        "which refers to the size of its 5.4-liter engine.\n\n"
        "The V8 has a single overhead cam per bank and makes about 347 horsepower, with a vast reserve of torque from low revs. A five-speed automatic sends "
        "the drive to the rear tires. The suspension is the standard type of the CLK, with double wishbones at the front and a multi-link layout at the back, "
        "but AMG stiffened it and gave the car wider tires.\n\n"
        "With stability control switched off, the rear tires will spin easily. But the engine is tractable at low speed, and the car is comfortable for daily "
        "use. It is a muscle car with manners. AMG's racing cars have a history in the German touring car championship, and this coupe carries on that "
        "tradition on the road." },
    { "clk_race_00",
        "In 2000 the German touring car series, the DTM, returned with new rules, and Mercedes entered the CLK with a 4.0-liter V8, rear-wheel drive and a body "
        "that only looks like a road car.",
        "The old DTM had been killed by costs in 1996. The new series, started in 2000, was made cheaper. Every car had a 4.0-liter V8 and rear-wheel drive, "
        "the tires and brakes were the same for all, and electronic aids such as ABS and traction control were forbidden. The gearbox came from Hewland or "
        "X-Trac.\n\n"
        "Manufacturers were allowed to give their cars the look of their road models, with the roof and the grille, but underneath each one was a tube frame "
        "with carbon fiber panels. Only the grille and the lights of the CLK come from the road car. It weighed about a ton, with an engine making roughly 450 "
        "horsepower.\n\n"
        "Mercedes put together a strong team, including Bernd Schneider, a former Formula 1 driver. The CLK took the title in the first year, 2000, and again "
        "in 2001. It was a very fast, loud car, and the racing was close. The DTM of those days put the old rivalries of the touring cars back on the grid." },
    { "e55_amg_02",
        "The E 55 AMG is a supercharged V8 in a plain-looking sedan: more than 450 horsepower, a limited top speed of 155 mph, and the manners of an ordinary "
        "E-Class.",
        "AMG had put a naturally aspirated V8 in the previous E-Class. For the 2002 model, based on the new W211 E-Class, the company added a supercharger, and "
        "the result was a big step up. The engine is derived from the one used in the SL 55, but is tuned for a slightly lower output, close to 470 horsepower.\n\n"
        "A five-speed automatic with AMG's Speedshift sends the power to the rear wheels, and you can change gear with buttons on the steering wheel. The "
        "suspension has Airmatic air springs, which AMG retuned to cope with the power. The brakes are large, with calipers that have much more pad area than "
        "the standard car's, and ventilated discs all around.\n\n"
        "On the road the car is deceptively quick. In second and third gear the tires can still break loose at full throttle. Yet it is quiet and comfortable, "
        "and it can cruise for hours. This was a car for people who wanted a fast sedan without drawing attention, and it changed the idea that AMG cars were "
        "only loud and harsh." },
    { "sl500_98",
        "The R129 SL was a very advanced roadster in 1989, with a pop-up roll bar and an electric roof. The SL 500 has the V8 version of its engine, which made "
        "it smooth and quick.",
        "The SL of the 1950s had been a racer, and by the 1970s it was a stylish luxury cruiser. The R129 appeared at the Geneva show in 1989, replacing a "
        "model that had been built for eighteen years. Designer Bruno Sacco shaped it, giving it a calm, graceful look that was still modern when production "
        "ended in 2001.\n\n"
        "It had many new features. The roof was electrically operated and folded completely out of sight behind the seats. A roll bar sat hidden behind the "
        "rear seats, and rose in a fraction of a second if the car began to flip over. The SL 500 came with a 5.0-liter V8 of around 300 horsepower. In 1998 it "
        "changed to a new modular SOHC V8, which was lighter and made much the same power.\n\n"
        "A five-speed automatic carried the power to the rear wheels. The SL is more of a grand tourer than a sports car, but it handles with grace and is "
        "stable at high speed. It was among the safest and most solid cars of its kind." },
    { "sl600_98",
        "The SL 600 was the top of the R129 range, a roadster with a 6.0-liter V12 engine. It was fast, smooth and very expensive, and it showed what Mercedes "
        "could do when cost was not a concern.",
        "The R129 SL arrived in 1989 with a V8. In 1992 Mercedes added a V12 engine, first developed for the S-Class, to the top of the range. This engine had "
        "a capacity of 6.0 liters and was remarkably smooth. With nearly 390 horsepower, the SL 600 became the flagship of the whole model line.\n\n"
        "It had the same equipment as the others: the electrically folding roof, the hidden roll bar that pops up when needed, a five-speed automatic gearbox "
        "and rear-wheel drive. The V12 was more powerful, and it had a particular character of its own. It delivered torque effortlessly, so the car pulled "
        "away quietly and quickly at any speed.\n\n"
        "It is a heavy car, and not a sports car, but at speed it is extremely refined. It is a showcase of engineering for its time, and many of the details "
        "first seen on it spread to the rest of the Mercedes range." },
    { "sl500_02",
        "The fifth-generation SL, the R230, arrived in 2001 with a folding metal roof, active suspension and brake-by-wire. The SL 500 has a 5.0-liter V8 and "
        "was the heart of the range.",
        "Mercedes uses the SL as a showcase for new technology, and the R230 follows that tradition. It is a very different car from the old SL. The soft top "
        "of the earlier cars was replaced by a folding metal roof, called Vario, which had first appeared on the smaller SLK. The roof folds into the trunk in "
        "seconds and makes the car quiet and secure when closed.\n\n"
        "The suspension is Active Body Control, shared with the big S-Class and the CL, which uses hydraulics to keep the body level. The brakes are controlled "
        "electronically, with no direct link from the pedal. The engine is a V8 of five liters with about 300 horsepower, with a five-speed automatic gearbox, "
        "and a seven-speed was introduced in 2004.\n\n"
        "The R230 weighs nearly two tons, but the active suspension makes it feel much lighter than that. It is a comfortable cruiser for long distances, and "
        "it can be driven quickly when needed." },
    { "sl55_amg_02",
        "The SL 55 AMG is the R230 SL with a supercharged 5.4-liter V8 and nearly 500 horsepower, a roadster that can hold a supercar's pace and seat two in "
        "luxury.",
        "Mercedes' tuning arm AMG put its 55 engine into many cars. In the SL, it is a supercharged 5.4-liter V8 with a single overhead cam on each bank, and "
        "it makes about 493 horsepower. The torque is huge, over 500 lb-ft, from low revs.\n\n"
        "The gearbox is a five-speed automatic with AMG's Speedshift, which shifts faster, especially when the driver uses the manual mode. The suspension is "
        "the same Active Body Control that all the R230s have, but AMG changed its settings to hold the body firmly and give better stability when the rear "
        "tires are close to their limit. At about 1,950 kg, the car is heavy.\n\n"
        "For all that, it feels like a much lighter car when you push the throttle. It goes from rest to high speed in a rush, and the engine has a deep, rich "
        "sound. It suited customers who liked the look and comfort of an SL but wanted the performance of a supercar. A more extreme SL 65 appeared a little "
        "later." },
    { "sl600_04",
        "The SL 600 of the R230 range has a twin-turbo V12, nearly 500 horsepower and a folding metal roof. It is the smooth and silent giant of the family.",
        "Mercedes added the SL 600 to the new SL line in 2003. It had a 5.5-liter V12, equipped with two turbochargers, the same engine used in the S-Class and "
        "CL. It makes about 493 horsepower and an enormous 590 lb-ft of torque, which arrives low in the rev range and holds up. It is more refined than the "
        "supercharged V8 of the SL 55, if not as sharp.\n\n"
        "All the technology of the R230 is on board: Active Body Control, which reduces roll in corners, Sensotronic brake-by-wire, and the Vario folding metal "
        "roof. The V12 works with a five-speed automatic gearbox, and the rear wheels drive. The car is heavy but remains calm and stable at speed.\n\n"
        "It is a long-distance cruiser with sports car acceleration. For some buyers the V12 had more cachet than a V8, even a very powerful one. The SL 600 "
        "rewards a driver who values silence and effort-free speed. It was the top of the range until AMG added an even more powerful SL 65 in 2004." },
    { "sl65_amg_04",
        "The SL 65 AMG has a 6.0-liter twin-turbo V12 with 604 horsepower and more than 700 lb-ft of torque, which made it the most powerful SL ever built when "
        "it appeared in 2004.",
        "AMG had made its name with big V8s, but by 2004 it was ready for a V12. The SL 65 is the R230 roadster with an engine taken to 6.0 liters and two "
        "turbochargers, derived from the one in the SL 600. It produces about 604 horsepower and 738 lb-ft of torque, which is the highest of any SL.\n\n"
        "The car uses the same technology as the others in the range: Active Body Control suspension, a folding metal roof and brake-by-wire. A five-speed "
        "automatic transmission handles the power. The rear tires can spin up at nearly any speed if the throttle is pressed hard.\n\n"
        "It is not a car for subtlety. It does everything in the largest way. Yet the cabin is quiet, the seats are soft, and it is a car that can be driven in "
        "town with ease. For those who wanted to own the fastest Mercedes roadster on sale, the SL 65 AMG was the answer." },
    { "slk230_komp_98",
        "The SLK was Mercedes' small roadster, with a folding steel roof that turned it from a convertible into a coupe in seconds. The 230 Kompressor has a "
        "supercharged 2.3-liter four.",
        "Mercedes introduced the SLK in the mid-1990s, and its name comes from three German words meaning sporty, light and short. It was aimed at the Porsche "
        "Boxster and the BMW Z3, and perhaps the Mazda Miata, which had shown that small roadsters could sell. It is based on the C-Class, with the wheelbase "
        "shortened.\n\n"
        "Its big idea was the Vario roof, a hardtop that folds into the trunk at the touch of a button. In the coupe form it is quiet and secure, and it takes "
        "just a few seconds to change. Few cars had this feature then. The engine is a 2.3-liter four with a supercharger, making 193 horsepower, with a "
        "five-speed manual or an automatic.\n\n"
        "The SLK was a big success worldwide. A V6 version followed in 2000. It is not as sharp as some of its rivals, but it is a stylish and well-made little "
        "car. Its retractable hardtop became a widely copied idea in later years." },
    { "slr_mclaren_03",
        "The SLR McLaren is a carbon-fiber supercar built by Mercedes with McLaren, with a supercharged V8 of more than 600 horsepower and a long hood that "
        "recalls the 300 SLR racers of the 1950s.",
        "Mercedes showed a concept in Detroit in 1999, and the world wondered if it would be built. The answer came in 2003, when the production version was "
        "shown at Frankfurt. McLaren, the Formula 1 team, shared the work. The name recalls the racing 300 SLR of 1955.\n\n"
        "The car has a carbon-fiber body shell, which keeps the weight to about 1,770 kg. The engine is a 5.4-liter V8 with a supercharger, built by AMG, with "
        "a dry-sump oil system and 616 horsepower. It drives the rear wheels through a five-speed automatic that has sport, comfort and manual modes. The "
        "brakes are carbon ceramic discs with Brembo calipers, and a brake-by-wire system controls them.\n\n"
        "The car is very quick. Mercedes claimed a time of 3.8 seconds to 62 mph and a top speed of 208 mph. It is not a delicate sports car, but a big and "
        "heavy grand tourer with great pace. The doors open upward like the old Gullwing. It is an expensive and unusual car for people who want something "
        "quite different from a Ferrari." },
    { "cougar_xr7_67",
        "The Mercury Cougar of 1967 was Ford's answer to a question: what if you gave the Mustang a longer body, a better ride and a luxury interior? The XR-7 "
        "was the upscale one.",
        "The Mustang arrived in 1964 and was a huge success. Mercury, Ford's mid-price brand, wanted a share, and so it made a longer and more elegant car on "
        "the same basic platform. The wheelbase was three inches longer. The body had a cleaner shape and hidden headlights behind a grille, and the ride was "
        "quieter and smoother than the Mustang's.\n\n"
        "The Cougar came only as a two-door hardtop, in a base version or the XR-7, which had a nicer interior with a wood-grain dash and toggle switches. It "
        "was sold with only V8 engines, because Mercury wanted to set the car apart from the Mustang, which offered sixes. The standard one was a 289 "
        "cubic-inch with about 200 horsepower, and there were bigger 390 versions with more than 300.\n\n"
        "A sporty GT package was available, and the car also raced in the Trans-Am series. It was a success from the start, and the Cougar remained in the "
        "Mercury range for many years. The idea was a Mustang with the quality of a Thunderbird." },
    { "mines_r34_00",
        "Mine's took the R34 Skyline GT-R, one of the best sports cars of its day, and tuned it to 592 horsepower without making it unfriendly to drive. This "
        "is the V-spec base car with the Mine's engine and suspension.",
        "Mine's is a Japanese tuner that has worked on the GT-R since the R32 of 1989. The company is known for tuning cars that remain usable on the road. It "
        "keeps the interior intact, without a roll cage, and the car keeps its power windows and other comforts. The GT-R of 1999 was a natural choice for "
        "another round.\n\n"
        "The engine is the RB26DETT, a 2.6-liter straight-six, with two turbochargers, replaced here by a pair of larger HKS units. With other changes, it "
        "makes about 592 horsepower. The tuning aims for smooth, linear delivery, not an on-off kick, so the car can be driven easily. The all-wheel-drive "
        "system sends the power where it is needed.\n\n"
        "The suspension is the company's own Esta system with special dampers, and the brakes are upgraded with racing discs and calipers from AP. A discreet "
        "body kit adds downforce at speed, and the car is stable at 186 mph. It is a fast car that is also happy in traffic, the kind of thing that Mine's "
        "built its name on." },
    { "mines_evo6_00",
        "Mine's tuned the Lancer Evolution VI into a street-legal racer: more power from a bigger turbo, Ohlins dampers, a fresh computer and none of the "
        "understeer of the standard car.",
        "The Lancer Evolution began as a rally homologation special. By the sixth generation, in 1999, it was also a favorite of track-day drivers, and many "
        "tuners worked on it. Mine's is one of the best-known in Japan. Its approach is to give a car more power while retaining the comfort and ease that a "
        "road car needs.\n\n"
        "The 4G63 engine is a 2.0-liter four with a turbocharger, and Mine's replaced the stock unit with an HKS GT2835. With a new exhaust and a revised "
        "engine computer, it makes a lot more power, and the character is rich in torque at low and middle revs. The new exhaust also gives it a better sound.\n\n"
        "The suspension has Ohlins height-adjustable shock absorbers, part of the Esta kit, and stronger anti-roll bars to keep the body flat. The "
        "four-wheel-drive layout and the yaw control of the Evo mean that it grips well, and it corners flat and balanced. It is a car that can be driven to a "
        "track, raced hard, and driven home again." },
    { "_3000gt_sl_95 _3000gt_sl_96 _3000gt_sl_98",
        "The plain 3000GT: the same low, wide, creased coupe as the turbo flagship, with a smooth 3.0-liter V6 under the hood and the drive going to the front "
        "wheels. It was for people who wanted the shape and the grand-touring manners without the boost.",
        "By the end of the 1980s Mitsubishi had money from a booming home market and something to prove. It wanted a grand tourer that could stand next to the "
        "best from Europe. The car went on sale in Japan in 1990 as the GTO and came to America in 1991 as the 3000GT. Chrysler sold a twin of it as the Dodge "
        "Stealth.\n\n"
        "The engine is a 3.0-liter V6 with twin cams and 24 valves, and it makes a bit over 220 horsepower without any help from a turbocharger. It is a quiet, "
        "even engine that suits a long road better than a short one. The body is wide and heavy for a coupe, with a long hood, broad hips and a waist that "
        "pinches in like the neck of a bottle. At any speed it looks bigger than the numbers say.\n\n"
        "Not every buyer wanted the gadgets or the turbo bills, and this version gave them the same body for less. Japan kept building the coupe, with a "
        "facelift along the way, until 2001. By then the market for large, heavy coupes had shrunk, and Mitsubishi had no successor ready." },
    { "_3000gt_mr_95 _3000gt_mr_98",
        "A sportier trim of the big Mitsubishi coupe, with the MR badge. MR stood for Mitsubishi Racing, and the company put it on its keener road cars. The "
        "shape is pure early 1990s: wide hips, a long nose and a short tail that ends in a neat lip.",
        "The car began as a statement. Mitsubishi had grown rich in the late 1980s and wanted a coupe that could show off what its engineers knew. It reached "
        "Japanese dealers in 1990 as the GTO and America a year later as the 3000GT. Chrysler used the same underpinnings for the Dodge Stealth, built in the "
        "same Japanese factory.\n\n"
        "Both years have the 3.0-liter V6 with 24 valves and twin cams, mounted across the nose. Strut suspension in front and a multi-link layout at the rear "
        "keep the heavy body in check, and the large wheels fill the arches. Two turbochargers and drive to all four wheels come with it. What the MR leaves "
        "out is the point: the four-wheel steering and the moving wings of the fullest version are gone, and some weight with them.\n\n"
        "Mitsubishi sold the coupe in several grades, and the MR is one a driver picks when the gadgets matter less than the feel. The badge goes back to the "
        "Galant GTO MR of 1970. The 1998 version carries the changes of the last facelift, with new lights and bumpers." },
    { "_3000gt_vr4_us_98 _3000gt_vr4t_us_95 _3000gt_vr4t_us_96",
        "The VR-4 is the full 3000GT: twin turbos, all-wheel drive, four-wheel steering and a body that changes shape as the speed climbs. It carried more "
        "technology than almost any car Japan sold abroad in 1991.",
        "A fast coupe from Mitsubishi was a surprise in itself. The company's name in America meant small sedans, and the 3000GT asked buyers to pay real money "
        "for a Japanese badge. Chrysler sold its twin as the Dodge Stealth, and for a while the Stealth was announced as the pace car for the 1991 Indianapolis "
        "500 until a Viper took the job instead.\n\n"
        "Two small turbochargers feed the 3.0-liter V6, each with its own intercooler, for for 280 PS, about 276 horsepower, on the Japanese rating. A viscous "
        "center differential splits the drive between the axles, and the rear wheels steer a few degrees along with the front ones to tidy up lane changes. "
        "Early cars also had flaps in the nose and a wing at the tail that moved with speed. The cost is weight: this is a car of well over 3,700 pounds, and "
        "it shows in a tight corner.\n\n"
        "Later cars gained a six-speed gearbox from Getrag and a little more torque. Few cars at the price offered that much speed and equipment." },
    { "gto_sr_95 gto_sr_96 gto_sr_98",
        "In Japan the big Mitsubishi coupe is called the GTO. The SR is the one with a V6 that breathes without turbochargers, in a body wide enough to put it "
        "in Japan's larger tax bracket.",
        "Mitsubishi borrowed the name from its own past. The Galant GTO of 1970 had taken the letters from Ferrari, who used them for Gran Turismo Omologato, "
        "meaning a grand touring car approved for racing. Twenty years on, the same letters went onto a very different car, a heavy, wide, front-drive coupe "
        "full of ideas from the engineering department.\n\n"
        "Power comes from a 3.0-liter V6 with twin cams, set across the nose and driving the front wheels. It makes a good deal less noise and fuss than the "
        "twin-turbo cars of the same family. The suspension is tuned for comfort first, and the fat tires deal with the rest. Over a long, fast road it is a "
        "calm and rather grand machine.\n\n"
        "The coupe stayed in production through the 1990s and was updated near the end with new lights and bumpers. The last ones left the factory in 2001." },
    { "gto_tt_95 gto_tt_96 gto_tt_98",
        "The Twin Turbo is the top of the Japanese GTO line: a 3.0-liter V6 with a turbocharger on each bank, drive to all four wheels and a computer-run "
        "suspension, all in one wide coupe.",
        "Mitsubishi had spent the 1980s learning about turbos, four-wheel drive and electronics in its rally and Galant programs. The GTO was where it showed "
        "them all at once. A concept called the HSR-II, shown at Tokyo in 1989, had previewed much of it, including an engine of this layout and moving "
        "aerodynamic flaps, and the road car followed it very closely.\n\n"
        "Japan's makers agreed among themselves not to sell cars above 280 PS, and this one sits right at the line, about 276 horsepower. In practice the "
        "torque mattered more, over 300 lb-ft, which comes in low and keeps the car moving without much use of the gearbox. In 1993 the engine was given a "
        "six-speed manual and a little more twist. Four-wheel steering and an exhaust with a valve that changes its note were part of the package.\n\n"
        "It was not a light car, and it never became a track weapon. As a way of covering ground fast and in comfort, in any weather, it did very well." },
    { "gto_tt_mr_95 gto_tt_mr_98",
        "The MR is the sportier grade of the twin-turbo GTO. MR stood for Mitsubishi Racing, a badge the company had used since 1970. It has the big V6 and the "
        "all-wheel drive of the other twin-turbos, and less of everything else.",
        "The GTO had been planned as Mitsubishi's technical showcase, and the Twin Turbo is where the showcase was fullest. A V6 with two turbochargers, a "
        "drivetrain that sent power to both axles, active aerodynamics and a suspension that adjusted itself were rare in 1990, and few makers had put all of "
        "it in one production car. It also made for a heavy one. The MR, which joined the line in 1994, drops the four-wheel steering and the moving "
        "aerodynamics to save weight.\n\n"
        "In the engine bay the 3.0-liter V6 puts out around 276 horsepower, the limit that Japanese makers observed in those years, with plenty of torque from "
        "low revs. It is still no small car, and it feels most at home on sweeping roads, where the all-wheel drive can use the power without drama.\n\n"
        "The 1998 car carries the final styling update. Both years give a skilled driver a very fast way to cover ground in any weather." },
    { "airtrek_turbo_02",
        "The Airtrek Turbo-R is a station wagon with the habits of a rally car. Under its tall body sits the same family of engine as the Lancer Evolution, and "
        "it was one of the odder things Mitsubishi sold in 2002.",
        "Mitsubishi launched the Airtrek in 2001 as a crossover, before most people used the word. It mixed the cargo space of a wagon with the raised seating "
        "and the all-wheel drive of an off-roader. The Turbo-R followed as the sporty one, and the only grade with a turbo and a five-speed automatic gearbox.\n\n"
        "The engine is a 2.0-liter turbocharged four from the 4G63 line used in the Lancer Evolution VII, adjusted for a heavier vehicle. It makes about 237 "
        "horsepower and plenty of torque from low revs. The drivetrain is a full-time four-wheel drive, with struts in front and a multi-link rear axle, as in "
        "the Evo. The springs are softer, though, and the body is allowed to lean over, which makes it a far easier vehicle to live with than the sedan.\n\n"
        "The idea was unusual, and a turbo Evolution engine in a family wagon never caught on widely. Mitsubishi later used the Outlander name for its "
        "crossovers." },
    { "colt_15_sportx_02",
        "The Colt came out in 2002 as a small, practical hatchback for city streets. The Sport X Version is the one for people who like a corner, with the best "
        "engine and a trim to match.",
        "It was built in cooperation with the Daimler-Chrysler group, which then owned a stake in Mitsubishi. The idea was to take on the Toyota Vitz and the "
        "Honda Fit in Japan, with a clever body, good safety and low fuel use. The car is under four meters long, with a tall roof and a flat floor so that "
        "four adults fit. Mitsubishi built it in Japan, and it was also sold in Europe.\n\n"
        "Mitsubishi offered it with a 1.3-liter or a 1.5-liter four and with front-wheel or all-wheel drive. In the Sport X the 1.5 has variable valve timing, "
        "Mitsubishi's MIVEC, and sends roughly 100 horsepower to the front wheels. It pulls best in the low and middle range of the rev counter. With an aero "
        "body kit and 15-inch wheels, the car loves a twisty road and does not mind being pushed.\n\n"
        "The Colt was never sold in the United States." },
    { "cz3_tar_tmv_01",
        "The CZ-3 Tarmac is a concept car. Mitsubishi showed it at the 2001 Tokyo Motor Show as a look at where a small, affordable hatchback might be going, "
        "and it was never built as shown.",
        "The proportions are those of a compact car with its wheels pushed out to the corners. The shape is tight and sharp, with short overhangs and a roof "
        "that falls away quickly. Its ideas were passed on to the production Colt, which kept some of the shape in a plainer form.\n\n"
        "As a concept it has no real engine specification that Mitsubishi released, and the Gran Turismo team made its own version for the game. In this form "
        "it is a show car with a promise: that a small Mitsubishi could be a real driver's machine and not just an economical runabout.\n\n"
        "Many concepts lose their edge on the way to the showroom, and this one is a fair example. The sharp, taut look of the show car was softened in the "
        "Colt that followed. It made a good argument that a small car can be fun to look at, and that economy and style need not be enemies." },
    { "cz3_tar_wrc_01",
        "This is a car that exists only in Gran Turismo. The team took Mitsubishi's CZ-3 Tarmac concept, a small show car from 2001, and made it into a rally "
        "car with a Lancer Evolution engine in the front.",
        "The result is a short, wide hatchback with a lot of power for its size. The turbocharged 2.0-liter four comes from the Lancer Evolution and is tuned "
        "to over 300 PS, with an air restrictor on the intake as the World Rally Championship rules of the time required. A big wing at the rear adds "
        "downforce.\n\n"
        "All four wheels are driven, and the system is a computer-controlled one that also moves torque from side to side, as the rally cars did. Because the "
        "car is so short and light, it turns in sharply and then bites hard at the exit of a corner. There is no real car behind it, so no race history to "
        "quote.\n\n"
        "It is best seen as a guess at what a Mitsubishi small-car rally effort might have looked like. A short wheelbase and a big engine make an excitable "
        "mix, and the game gives it to you without apology." },
    { "eclipse_gt_95",
        "The second Eclipse came from an unusual place: a joint venture between Mitsubishi and Chrysler in Illinois. It was a sporty front-drive coupe for the "
        "American market, and it gave up some of the rough edges of the first car.",
        "The first Eclipse of 1989 had pop-up headlights and a rugged, masculine look. For the second, Mitsubishi and Chrysler worked at Diamond-Star Motors, a "
        "plant they shared, and aimed at a wider crowd. The headlights became plain ovals under a smooth nose, the body grew wider and lower, and the dark, "
        "closed-in cabin was opened up. A sporty look was kept, but the mood was friendlier.\n\n"
        "The GT drives the front wheels, and a front-drive Eclipse is lighter and friendlier at the limit than the all-wheel-drive turbo that sat above it in "
        "the range. The rear suspension is a multi-link design. Fast, easy to drive and cheap to run, it was easy to live with every day.\n\n"
        "A convertible called the Spyder was added in 1996. The Eclipse sold in large numbers and became a favorite of young buyers and tuners in America." },
    { "eclipse_spyder_gts_03",
        "A sporty convertible with real seats in the back and a motor that stays out of the way. The Spyder is the open version of the third Eclipse, and the "
        "GTS is the version with all the extras.",
        "The third generation arrived in North America in the summer of 1999. Mitsubishi aimed it squarely at American buyers, and the Spyder joined the line "
        "in 2000. The coupe's lines were smoother and more modern than the second car's, with slim headlights and three slits along the flanks. The Spyder "
        "folded its electric top away and still held four people.\n\n"
        "The engine in the top version is a 3.0-liter V6 with a single camshaft per bank, making around 210 horsepower, and it drives the front wheels. The "
        "platform comes from the Galant, with struts at the front and a multi-link layout behind. For 2003 the GTS grade became the best Spyder, with leather "
        "seats, side airbags and anti-lock brakes as standard.\n\n"
        "It is a car for a sunny road and not for a lap record. The V6 gives smooth, strong pull, and the cabin has a jet-black, sporty dashboard with big "
        "round gauges." },
    { "eclipse_gt_06",
        "By 2006 the Eclipse had grown up. The fourth generation is bigger, rounder and more powerful than the cars before, and the GT with its 3.8-liter V6 is "
        "the quick one.",
        "Mitsubishi first showed it at the Detroit show in 2005. It was built in Illinois, as the earlier ones had been, and it carried the third generation "
        "styling a step further. A two-tone dashboard and seats gave the interior a flashier look than before. Space was a surprise for a coupe, with a rear "
        "seat adults could use and a deep trunk.\n\n"
        "The GT has a V6 with 263 horsepower and about 260 lb-ft of torque, a bigger engine than any Eclipse had before. It drives the front wheels through "
        "either a five-speed manual or an automatic. With such a heavy engine over the nose, the car understeers, but it reaches 60 mph in about six seconds, "
        "which kept it in the company of dearer sports cars.\n\n"
        "The 2.4-liter four-cylinder with variable valve timing made the cheaper cars. For years before the Lancer Evolution came to America, the Eclipse "
        "carried Mitsubishi's sporting reputation there." },
    { "fto_gr_94 fto_gr_97",
        "The FTO was Mitsubishi's answer to a question few other makers asked: what if a sporty coupe were small on the outside and front-drive, but still "
        "taxed as a big car? The GR is the one with the six-cylinder engine and a calm manner.",
        "The FTO name had been used on the rear-drive Galant Coupe FTO of 1971, and Mitsubishi revived it in late 1994 for a new coupe on the Lancer and Mirage "
        "platform. The body was short but wide, wide enough that Japan counted it in the largest size class, which was rare among front-drive sports cars. Its "
        "curvy styling, with bulging arches, won Japan's Car of the Year award that season.\n\n"
        "The GR has a 2.0-liter V6 with twin cams and 24 valves, tuned in the middle of the range, and it drives the front wheels. A five-speed manual is the "
        "traditional choice, but there was also a four-speed automatic with INVECS-II, a shift program that learned from the way you drove. Light steering and "
        "a stiff body made it a car that felt eager.\n\n"
        "Production ended in 2000, as buyers in Japan lost their taste for sports coupes. The FTO was one of the last of its kind." },
    { "fto_gpx_94 fto_gpx_97 fto_gpx_99",
        "The GPX is the FTO with the top six-cylinder engine, the one with variable valve timing. It was the sporty coupe that Mitsubishi liked to show off in "
        "the middle of the 1990s.",
        "The FTO came out in 1994 as a short, wide front-drive coupe, built from the Lancer and Mirage parts bin. Its pumped fenders, low nose and curved roof "
        "drew a lot of eyes, and Japan named it Car of the Year. The look was a break from the straight lines of the early 1990s.\n\n"
        "The engine is a 2.0-liter V6 with Mitsubishi's MIVEC system, which changes the timing of the valves so the engine pulls at low speeds and screams at "
        "the top. It makes around 200 PS and revs hard. The gearbox could be a five-speed manual or the INVECS-II automatic, an early transmission that adapted "
        "its shifting to the driver. Even with that power, the car is gentle with the steering and easy to drive near the limit.\n\n"
        "Later years brought small changes and new colors, but the character stayed the same. The FTO left the price lists in 2000." },
    { "fto_gpr_97 fto_gpr_99",
        "The Version R is the sharpest of the front-drive FTOs, a coupe set up for the road with a little of the track in its manners. It carries the best V6 "
        "Mitsubishi had at the time.",
        "The FTO was built to give Japan something between a compact and a big sports car. It used the Lancer and Mirage underpinnings but wore a much wider "
        "body, with pronounced hips and a short tail. The name had been used before, on the rear-drive Galant Coupe FTO of 1971, and was brought back for a "
        "front-drive car in 1994.\n\n"
        "For the R version, Mitsubishi used its MIVEC engine, a 2.0-liter V6 with variable valve timing that gives about 200 PS, and tightened up the chassis "
        "around it. Springs and dampers are firmer than in the ordinary car, and the whole car feels more direct. Because the power goes through the front "
        "wheels, you need to be careful with the throttle on the way out of a bend, and the car rewards neat steering.\n\n"
        "The FTO ended in 2000 without a direct successor. The Version R was the one that went furthest in showing what Mitsubishi could do with a "
        "front-wheel-drive layout." },
    { "fto_lm_race_00",
        "This one is a Gran Turismo creation. Mitsubishi never sold a touring car like this, so the game's makers imagined what a super-touring version would "
        "look like, with the Lancer Evolution engine in the nose.",
        "The real FTO is a front-drive coupe with a V6. Mitsubishi flirted with a bigger idea for it in 1998, when a heavily modified yellow one appeared at "
        "the Tokyo Motor Show. The team took the hint and built a racing version, with fenders that bulge over wide tires, a lip at the front and side skirts "
        "to keep the air under control, and a big wing on the tail.\n\n"
        "The engine is the turbocharged 2.0-liter four from the Lancer Evolution, tuned for durability, with about 394 horsepower and plenty of torque from low "
        "speeds, so it is not hard to drive. Power goes to all four wheels through an active torque-split system of the kind used in rallying, in place of the "
        "electronic differentials of the road Evolution.\n\n"
        "There is no racing record to speak of, since the car exists only in the game. What it shows is a coupe with the right proportions for the job." },
    { "galant_gto_mr_70",
        "A fastback coupe with a bold nose and a twin-cam engine, which was still a rarity on Japanese road cars. The Galant GTO of 1970 was Mitsubishi's way "
        "of telling the world it could build a proper sports coupe.",
        "Mitsubishi took the name from Ferrari, whose GTO of 1962 stood for Gran Turismo Omologato, a grand touring car approved for racing. It was a bold "
        "thing to borrow, and the coupe tried hard to live up to it. The body is a long, low fastback with four headlights in the nose, and its look owes "
        "something to the American pony cars of the day. A bright orange paint with a black stripe made the comparison hard to avoid.\n\n"
        "The MR was the top of the range. Its 1.6-liter four has twin camshafts, which was still a rarity on a Japanese road car, and twin-choke Solex "
        "carburetors. It makes about 125 PS and takes the coupe to roughly 200 km/h. A bigger 2.0-liter model came later and had more torque lower down, but "
        "the MR is the one that screamed when the pedal went down.\n\n"
        "MR stood for Mitsubishi Racing, and the Galant GTO MR was the first car to wear the badge." },
    { "galant_vr4_89",
        "The VR-4 was the Galant that Mitsubishi made to go rallying. It was a fast family sedan with turbocharged power, four-wheel drive and four-wheel "
        "steering, built to be sold so that it could race.",
        "In 1987 the Galant was redesigned as a sharp performance sedan, dropping its old luxury image. Mitsubishi had been quiet in the World Rally "
        "Championship since 1983 and wanted to return. An earlier try with a four-wheel-drive Starion never came to anything. The Galant, entered in Group A, "
        "which demanded a stock road car as a base, was the new plan.\n\n"
        "The recipe was four of everything, so the VR-4 name says: four-wheel drive, four-wheel steering, four-wheel anti-lock brakes and four valves per "
        "cylinder. Its 2.0-liter four-cylinder turbo, called the 4G63, made around 200 horsepower at first and was raised in steps over the next years. "
        "Full-time four-wheel drive let it beat many sports cars on a wet or loose road, and it came out ahead of the Skylines and Zs of its day.\n\n"
        "The VR-4 won rounds of the World Rally Championship, and also the Asia Pacific and All Japan rallies. Its engine went on to power the Lancer "
        "Evolutions of the 1990s." },
    { "hsr2_concept_89",
        "The HSR-II is a concept car. Mitsubishi built it to show the future of its biggest coupes, and it was never meant for sale. It carried so many "
        "computers that it was nicknamed the computer midship.",
        "HSR stands for Highly Sophisticated-transport Research. The first car was shown in 1987, and this second one followed at the Tokyo show in 1989. It "
        "looks like a smooth, modern coupe and was meant as a preview of where the Diamante and the GTO might go.\n\n"
        "Under the skin sits a new 3.0-liter twin-turbo V6 and a system that controls the drive to all four wheels, the steering at all four, the suspension "
        "and the brakes together. On top of that comes active aerodynamics: a chin spoiler, small canards and flaps, six moving parts that tilt the car's "
        "attitude the way an airplane's controls do. Seven computers run the whole thing, and they can also follow a course, follow another vehicle or park the "
        "car by themselves.\n\n"
        "Much of the idea did reach the road, and the GTO took the engine, the four-wheel steering and moving spoilers within a year or two. It shows what the "
        "engineers of the late 1980s thought a car would be able to do for its driver." },
    { "legnum_vr4_v_98",
        "A station wagon with 276 horsepower and a clever differential. The Legnum VR-4 is what Mitsubishi built when it wanted to beat Subaru at its own game, "
        "with plenty of cargo room and a fast car underneath.",
        "The Galant was Japan's Car of the Year in 1996, and the Legnum was added to the range as its wagon. The target was the Subaru Legacy, which had the "
        "market for fast estates to itself. Mitsubishi did not just stretch the rear of the Galant. The roof is higher, to give the passengers and the luggage "
        "more room, and the line-up favored a 2.5-liter engine, a size up from the Galant's.\n\n"
        "At the top is the VR-4, with a twin-turbo 2.5-liter V6 and all-wheel drive. Power is 276 horsepower and torque is plenty. It was given active yaw "
        "control, the rear differential that sends torque from side to side, at about the same time as the Lancer Evolution IV, plus stability control and a "
        "five-speed automatic gearbox. The price was close to that of a turbocharged Legacy, which was no accident.\n\n"
        "It was a quick way to move a family. The Legnum continued until 2002, and in later years the plain four-cylinder models, with direct injection, sold "
        "the most." },
    { "lancer_1600gsr_73",
        "The Lancer 1600 GSR was built to win rallies and priced to be bought. It is a light two-door sedan with an eager engine, and it started the story that "
        "ends with the Evolution.",
        "Mitsubishi had put out its first Lancer in 1973 as a small family car and developed the GSR as the sporting one at the same time. It was meant to race "
        "from the start, so only the two-door body was offered. The curved fenders and the waistline that rises towards the rear made many young drivers think "
        "of the Ford Escort, which was the car to beat in rallies.\n\n"
        "Its 1.6-liter four has a single camshaft and makes about 110 horsepower, remarkable for that size in 1973, and it is linked to a five-speed gearbox, "
        "still unusual then. The whole car weighs only about 825 kg, and it is about 4 meters long. The suspension was not new: a plain rigid axle at the back. "
        "Yet the balance is so good that drivers could throw it into a bend with confidence and slide it out of the next.\n\n"
        "It proved the point that a well-made simple chassis can beat a clever one. The GSR gave Mitsubishi its first great rally name." },
    { "lancer_1600gsr_rally_74",
        "This is the Lancer that won the Safari Rally. It is not much different from the car you could buy, but it has a more powerful engine and some rough "
        "treatment in the details.",
        "Mitsubishi entered the Lancer 1600 GSR in the Southern Cross Rally in Australia at the end of 1973, and it won. For the engine, the team changed the "
        "carburetor, fitted different camshafts and a free-flowing exhaust manifold, and the output rose a great deal above the road car's 108 horsepower. A "
        "light body helped to make it quick.\n\n"
        "In 1974 the Lancer went to Kenya for the Safari, probably the hardest event in the sport. It is a five-day run of thousands of miles over mud, rock "
        "and washed-out tracks. The engineers did not have the car ready in time, so it started unfinished and was worked on at service stops along the way. It "
        "won anyway, driven by Joginder Singh, a Kenyan of Indian descent. Singh and the Lancer won the Safari again in 1976.\n\n"
        "The oil crisis and tighter emissions rules put an end to Mitsubishi's competition work for a while, but the knowledge it gained passed to the "
        "Evolution cars many years later." },
    { "lancer_ex_1800gsr_ic_turbo_83",
        "The Lan-Turbo was the Lancer that finally went fast again. The second-generation sedan had started as a family car, and the turbo model turned it into "
        "something enthusiasts wanted.",
        "The second Lancer arrived in 1979 with the letters EX added to its name, so it was not confused with the front-drive Lancer Fiore. Its first form was "
        "plain. Then, in 1981, came the 1800 Turbo, the first turbocharged car Mitsubishi had ever sold. Everyone called it the Lan-Turbo, and it set the "
        "sporty image of the Lancer for years.\n\n"
        "The 1.8-liter four with a single cam made 133 horsepower with the turbo alone. In 1983 an intercooler was added to cool the air going into the engine, "
        "and power rose to 158 horsepower. The front suspension had a steeper caster angle, as on a sports car, and a new four-link axle held the rear. That "
        "made a boxy sedan into a car that could run with a Celica or a Z on a twisty road.\n\n"
        "The European version had a 2.0-liter and more power, and it was raced in the World Rally Championship. A third place in the 1982 Thousand Lakes Rally "
        "was a good result." },
    { "lancer_evo_gsr_92",
        "The first Lancer Evolution was a homologation special. Mitsubishi wanted a car that would be quicker on stages than its rivals, and the rules said it "
        "had to sell a certain number of road cars. So it built the Evolution.",
        "The recipe was simple. Take the compact Lancer sedan, which was light and stiff. Fit the turbocharged 2.0-liter four from the Galant VR-4, and the "
        "four-wheel drive that went with it. Add a limited-slip differential in the rear, a bigger intercooler and tough suspension. The result went on sale in "
        "October 1992 with 250 PS, and a weight of around 1,200 kg.\n\n"
        "It was not a polished car. Its engine had a short, sharp bite once the turbo woke up. A heavy steering feel, a rigid body and tires that gripped well "
        "made it a very rewarding thing to drive quickly on a bad road. The look was a bit plain, but fat wheels and a hood scoop gave away what it was.\n\n"
        "In 1993 it began to earn its place in the rally world, and the name Evolution became the first of a long line. Sales soon proved that a market existed "
        "for a rally car with a number plate." },
    { "lancer_evo2_gsr_94",
        "Nobody expected a second Evolution so soon, but the first sold out quickly. The Evo II is the same compact turbo sedan, revised in many small details "
        "and made a little quicker.",
        "Mitsubishi was already learning from rallying, and it passed what it had found on to customers. Power from the 2.0-liter turbo four went up to 260 PS. "
        "The wheels and tires were wider, the suspension was altered at the front and rear, and the rear wing was changed to give a better balance at speed.\n\n"
        "Still, it kept the same basic layout: front-mounted engine, four-wheel drive, a viscous center differential and a short, narrow body that weighed "
        "little more than a ton. The engine and drivetrain were arranged so that the gearbox had an extra shaft, which made it heavier but also more compact. "
        "That layout would be dropped after the next model.\n\n"
        "The Evo II was a refinement and not a revolution, which suited it. It made the first car a bit easier to live with and a bit more exciting, and it "
        "kept the Evolution name in the headlines while Mitsubishi prepared the real step forward." },
    { "lancer_evo3_gsr_95",
        "The Evolution III is the wildest looking of the early cars. After two quiet updates, Mitsubishi gave it a new nose, a tall rear wing and a lot more "
        "power.",
        "By 1995 the Evolution had a rally record to protect and a reputation to build on. Mitsubishi redrew the front bumper with bigger openings, to get more "
        "air to the intercooler and brakes, and fitted a larger wing on the trunk. The bodywork carries more aerodynamic parts than most road cars of that "
        "time, and the effect is of a car that has been to the gym.\n\n"
        "The engine, a 2.0-liter turbo four, was changed with a new turbocharger and a higher compression ratio, which brought power to 270 PS. It came with "
        "the same sort of drivetrain as the earlier cars, with four-wheel drive and a limited-slip rear differential. The weight stayed under 1,300 kg, so it "
        "was very quick in a straight line and ready to be thrown about.\n\n"
        "In 1996 Tommi Makinen won his first championship with the Evolution III, something that gave the cars great prestige. It was the last Evolution on the "
        "old platform." },
    { "lancer_evo4_96",
        "The Evolution IV is where the series changed its mind. A new Lancer body arrived in 1996, and Mitsubishi used the moment to rebuild the car around the "
        "engine and a clever differential at the back.",
        "The new sedan was smoother and cleaner than the winged III. The big change was underneath: the 2.0-liter turbo engine was turned around by 180 degrees "
        "in the engine bay, and the drivetrain lost the extra gearbox shaft of the older cars. That saved weight and wasted less power. The turbocharger got a "
        "twin-scroll housing, so it spooled sooner, and output reached 276 horsepower, the limit the Japanese makers set for themselves.\n\n"
        "The headline was AYC, short for Active Yaw Control. Instead of a mechanical limited-slip unit at the back, an electronically controlled differential "
        "can send more torque to the outer rear wheel in a turn, and the car swings around corners that would push a normal sedan wide. The Subaru Impreza had "
        "been the better handler, and this answered it.\n\n"
        "The larger body added about 90 kg, so on paper the car was not much quicker than before. In practice it was far easier to control, and it laid the "
        "base for the Evolution V." },
    { "lancer_evo5_gsr_98",
        "In January 1998 the Evolution grew up in size. The V is wider, stiffer and tougher than the IV, with fat fenders that put it in Japan's larger tax "
        "class and a look that says it is serious.",
        "Mitsubishi had a reason. Its rivals in the World Rally Championship were building proper rally specials under new rules, and the Evolution had to stay "
        "competitive in the Group A class, which was based on a production car. A wider body allowed wider tracks and tires, and it made room for stronger "
        "brakes. The wing at the back was bigger, and the front bumper was reshaped.\n\n"
        "The engine kept to the 276 horsepower limit, with more torque for better acceleration, about 275 lb-ft. A helical limited-slip differential was fitted "
        "at the front, and the dampers were of the inverted type. Together with AYC at the rear, the car could be driven hard, with the power laid down early "
        "in a corner. The ride was firm, which suited a smooth road more than the city.\n\n"
        "In 1998 Mitsubishi won the World Rally Championship for makers, with Tommi Makinen taking the drivers' title, and the V set the pattern for the sixth "
        "model the next year." },
    { "lancer_evo6_gsr_99 lancer_evo6_rs_99",
        "The Evolution VI is the developed form of the wide-bodied Lancer. It looks much like the V, but nearly every part has been refined, and many people "
        "call it the best of the line before the car got bigger again.",
        "It arrived in January 1999. The V had been criticized for a ride that was too hard for the city, and the VI softened it a little. The front bumper was "
        "reshaped to cool the engine and brakes better, and the engine got changes that made it respond faster and last longer under stress. Little of it shows "
        "from outside.\n\n"
        "The heart is still a turbocharged 2.0-liter four with four-wheel drive and the same 276 horsepower the Japanese makers would not go above. The GSR "
        "adds electronic yaw control at the rear, while the RS is the lean one, with a mechanical differential and little equipment. Where the numbers stay "
        "flat, the feel changed: the engine pulls cleanly, the gearbox is quick and the front end is sharper. Few cars of its size and price could keep up on a "
        "winding road.\n\n"
        "Tommi Makinen won his fourth world rally title that year, in a car based on this one. The Evolution VI sold well and became the one many fans remember "
        "with the most fondness." },
    { "lancer_evo6_tommi_rs_00",
        "A limited run of the sixth Evolution, named after the man who won four world rally titles in a row in Evolutions. This is the RS version, the plainer "
        "way to have the Tommi Makinen look and feel.",
        "Makinen won his titles from 1996 to 1999. As a thank-you, Mitsubishi released a special model in his name at the end of 1999, in a limited run. The "
        "idea was a road car shaped like a tarmac rally entry, so the suspension sits lower than the regular car's and the steering is quicker. The RS keeps "
        "the lean specification of any Evolution RS: less equipment, less weight, and a plainer cabin than the GSR.\n\n"
        "The engine uses a turbine made of a titanium-aluminum alloy, so the turbo spools up sooner and the peak torque arrives earlier in the rev range than "
        "on the regular car. The front bumper drops the fog lights for better airflow.\n\n"
        "It was Mitsubishi's first commemorative Evolution and the last of the second generation of Evolutions, built on the Evolution VI that had appeared "
        "earlier that year. The RS in its name points to a stripped, competition-minded car rather than a luxury one." },
    { "lancer_evo7_gsr_01 lancer_evo7_rs_01",
        "With the seventh Evolution, Mitsubishi started a new chapter. The car moved to a larger Lancer body and gained a second electronic differential.",
        "It went on sale in February 2001 with fresh styling and a stiffer shell. The biggest news was the ACD, the active center differential, working with "
        "the AYC at the rear to govern how torque flowed between all four wheels. That is the GSR; the RS is the stripped car, with simpler differentials and "
        "less equipment. Rally versions had a third active differential at the front, but the road car made do with two.\n\n"
        "The engine remains the 2.0-liter four with a turbo, close to the same output as before, because of the limit on power that Japanese makers held to. "
        "The shell is more rigid, and the wide tires make it feel purposeful the moment you sit in it.\n\n"
        "The Evolution VII also took the sport into the second half of the 2001 rally season, where Mitsubishi used it to replace the aging VI. It helped carry "
        "the series to a new audience abroad." },
    { "lancer_evo7_gta_02",
        "The Evolution for the driver who does not want to shift gears. The GT-A is the Evo VII with a five-speed automatic, a first for the series, made for "
        "people who had grown into the car.",
        "Mitsubishi had always sold the Evolution as a sharp tool for those who wanted to rally. The VII, with a stiffer shell and more refined chassis, was a "
        "good base for a calmer version too. The GT-A, introduced in 2002, was built for the more mature enthusiast, the kind of person who likes the speed but "
        "spends a lot of time in traffic.\n\n"
        "The car has the 2.0-liter turbocharged four and four-wheel drive of the VII. With the automatic, the engine's strong low-end torque comes in useful, "
        "and the quick-shifting gearbox allows manual control when you want it. It is a good match for a long drive, and the automatic spares the left leg in "
        "stop-and-go traffic. The shell is the stiff one of the other Evolution VIIs.\n\n"
        "It was never a favorite of the purists, but it showed that the Evolution could be a comfortable daily car and still get through a corner very quickly." },
    { "lancer_evo8_gsr_03 lancer_evo8_rs_03",
        "The eighth Evolution is the one that crossed the Pacific. American drivers had read about the Evolution for a decade and could not buy one. In 2003 "
        "that changed.",
        "The car went on sale in Japan in January 2003, with a new face that some thought less pretty than the VII's. Torque went up, to about 289 lb-ft, and "
        "the shell was stiffened again. The electronics were the main attraction. Japanese GSR cars have both the ACD and AYC differentials, while American "
        "buyers were given the center one alone. The RS is the stripped version, with simpler differentials.\n\n"
        "Under the hood the 2.0-liter turbocharged four makes 276 horsepower in Japan, where the voluntary limit still applied. The car is quick, composed and "
        "forgiving at the limit. The suspension takes bumps and still turns in fast.\n\n"
        "The Evolution VIII was a landmark. Mitsubishi had made a sports sedan with a racing past and sold it to a new country, and American enthusiasts "
        "finally got the car they had read about." },
    { "lancer_evo8_mr_gsr_04",
        "The MR is the Evolution VIII with the last details sorted out. Mitsubishi released it in February 2004 as the version for people who drove hard on "
        "real roads, and it became the choice of the spirited driver.",
        "Its letters link back across the years: MR stood for Mitsubishi Racing, a badge first worn by the Galant GTO of 1970. The changes sound small and add "
        "up to a lot. Bilstein dampers replace the standard ones, and an aluminum roof cuts weight high up in the car, which helps the handling.\n\n"
        "The mechanical parts are those of the VIII: a 2.0-liter turbocharged four with 276 horsepower, a six-speed gearbox, four-wheel drive and the active "
        "center and yaw control differentials. Because of the better dampers and the weight saving, the car feels tauter, and it stays flatter in a quick "
        "change of direction. There is no sense of added fuss. The extras are all about handling and weight rather than looks, which is how the Evolution "
        "always liked to spend money.\n\n"
        "It stood as the high point of the Evolution VIII." },
    { "lancer_wrc_03",
        "This is a tribute car and exists only in Gran Turismo. It is a Lancer Evolution dressed as a modern World Rally Championship machine, in the paint of "
        "the 1997 Evolution IV that won Tommi Makinen his second drivers' title.",
        "The shape is what catches the eye. The front fenders flare outward like those of a touring car on the German circuit, and the rear spoiler sits at the "
        "base of the back window to make room for a second wing above it. All those surfaces add downforce, and the car looks as though it is straining to hold "
        "itself on the road.\n\n"
        "Under the hood is a turbocharged 2.0-liter four from the Lancer Evolution VIII, with a ball-bearing turbo that brings back strong low-speed response, "
        "and about 296 horsepower. The livery recalls a year when the rules let rivals rebuild their cars, while Mitsubishi stayed with a car close to its road "
        "version and still won.\n\n"
        "The car in the game stands for the works rally program in its prime, more than for any particular car that took the start. Nobody would mistake it for "
        "a stock Lancer." },
    { "lancer_evo4_wrc_97",
        "In 1997 the rules of the World Rally Championship changed, and the new World Rally Cars could be rebuilt almost freely. Mitsubishi did not follow. It "
        "kept to a car close to the road model, and Tommi Makinen won the title with it anyway.",
        "Group A had already allowed turbos and four-wheel drive, so the Evolution IV was a rally car almost as it left the showroom. Mitsubishi added a better "
        "rear suspension with double wishbones and a sequential gearbox, a first for an Evolution. Its 2.0-liter turbo engine sat heavy over the front axle and "
        "made the car push wide, which AYC, the active differential at the rear that moves torque from wheel to wheel, was installed to cure.\n\n"
        "Makinen won rounds including Portugal, Catalonia, Argentina and Finland, and he took his second drivers' title in a row with it. The team answered the "
        "new rules with a plain message: a car that is close to the road model is good enough if it is driven well.\n\n"
        "It was the sort of success that made people like the Evolution as much as they respected it. A plain car had beaten rally specials." },
    { "evo6_wrc_99",
        "The Evolution VI rally car arrived as the defending champion. Mitsubishi had won everything in 1998, and in 1999 it tuned the car to be even stronger "
        "and kept a four-wheel-drive Lancer at the front.",
        "Changes to the engine made it respond faster and last longer through a hard rally. To keep it stable at high speed, a double rear wing was fitted, "
        "which supplied a great deal of extra downforce. The base was the road-going Lancer Evolution VI, with a turbocharged 2.0-liter four limited by a "
        "restrictor, and active differentials to move torque around.\n\n"
        "On its first outing in Catalonia, Tommi Makinen finished third. The wins came in New Zealand and in Italy at San Remo, and the season went down to the "
        "final round in Britain. Makinen crashed out there, but the drivers who needed to beat him also failed to finish, and he kept his championship. It was "
        "his fourth in a row.\n\n"
        "By then the other manufacturers had faster cars, and in 2001 Mitsubishi moved on to the Evolution VII. The sixth had done its job well." },
    { "minica_dungun_zz_89",
        "A tiny hatchback with more engineering than some sports cars. The Minica Dangan ZZ filled Japan's kei class to its limit, and Mitsubishi put in every "
        "clever idea it had.",
        "Kei cars are small by law: in 1989 the engine could be no bigger than 550 cc, and the body had to fit a tight box. The fifth Minica swapped the sharp "
        "edges of its predecessors for a round, friendly shape that hid its size. The Dangan was the sporting version, a three-door runabout. In the ZZ, the "
        "engine is a 548 cc three-cylinder with a turbocharger and an intercooler, and it makes 63 horsepower, the most the class allowed.\n\n"
        "Each cylinder has five valves, three for intake and two for exhaust, which is unusual even in big sports cars. It also has separate electronic fuel "
        "injection for every cylinder, roller rocker arms, a balance shaft and a water-cooled oil cooler. All this went into a car that was small and light "
        "even by kei standards.\n\n"
        "Its rival was the Suzuki Alto Works, which was a little lighter. The Minica still outran most cars with a 1,000 cc engine, and it was loved by those "
        "who enjoyed a small car at full throttle." },
    { "mirage_1400glx_78",
        "The Mirage was Mitsubishi's first front-wheel-drive small hatchback, and the company put everything it had into it. The market was full of Civics and "
        "Golfs, and this was Mitsubishi's way of showing that it could compete.",
        "The car was shown at the Tokyo show in 1977 and went on sale in 1978 as a three-door, with a five-door a few months later. The engines were a "
        "1.2-liter and a 1.4-liter four, with about 70 and 80 horsepower. The GLX is a better equipped grade of the family car, with a good sound system, and "
        "it makes no claim to be a sports model. A hotter 1600 GT came out in 1979 and went rallying.\n\n"
        "The clever part is the gearbox. A two-range Supershift unit adds a Power and an Economy mode to a four-speed, so the driver has eight ratios to choose "
        "from. The suspension has struts at the front and Mitsubishi's own trailing arms at the rear, and the body is short, straight-edged and light, at under "
        "800 kg.\n\n"
        "It was a modest car with a lot of space in it, and it laid the foundations for the hatchbacks that came after. Later cars with a turbo made the Mirage "
        "a name in hot hatches." },
    { "mirage_cyborg_zr_97",
        "The Cyborg was the hot Mirage, and the ZR the fully equipped version of it. It is a small hatchback with a surprisingly high-revving engine, and a "
        "good one to drive.",
        "The fifth Mirage appeared in 1995. By then the family hatchback had been through several generations, and Mitsubishi took the careful route, polishing "
        "what worked. The three-door has a round, friendly shape and was offered in many versions. The four-door shared its body with the Lancer, with "
        "straighter lines that suggest the Lancer Evolution was already in mind.\n\n"
        "The Cyborg has a 1.6-liter four with two camshafts and MIVEC variable valve timing. It produces about 175 PS, a very high figure for the size of the "
        "engine, and revs willingly. The ZR is the well-equipped one, with power windows and 15-inch wheels. Its sister, the RS, is a stripped model built as a "
        "base for competition.\n\n"
        "The car is light and quick to change direction, and it makes a good case for the small hot hatch. It gave Japan a sporty Mirage until the model line "
        "ended." },
    { "pajero_parisdakar_rally_85",
        "The Pajero was a tough off-roader that Mitsubishi sent into the world's longest rally. The Paris-Dakar was a test of endurance across the Sahara, and "
        "it was the best advertisement a four-wheel-drive car could have.",
        "Mitsubishi first entered the Dakar in 1983, with a car prepared by the French firm Sonauto, and did very well in the first attempt. The company soon "
        "learned to build its own. Later the factory cars were purpose-built, with a tube frame, double wishbones and a turbocharged four-cylinder engine "
        "mounted behind the front axle.\n\n"
        "The car here is the early kind, a production Pajero turned into a rally machine. It has bigger fuel tanks, raised and strengthened suspension, extra "
        "lights and a roll cage. A short wheelbase and strong low-speed torque make it nimble on sand dunes, and its weight is kept low by stripping out the "
        "interior.\n\n"
        "The Pajero won the Dakar for the first time in 1985 and would be a favorite for many years. The race made the name known to people who had never seen "
        "a desert, and gave the Pajero its reputation for toughness." },
    { "pajero_evo_sp_03",
        "The Pajero Evolution is to the Dakar Rally what the Lancer Evolution was to the World Rally Championship. It is a Pajero built for the toughest desert "
        "race, and it won it more than once.",
        "Mitsubishi had been racing in the Dakar for years. In 1997 the Pajero Evolution was introduced, a road-going model made so the rally car could be "
        "approved under the production rules. A Pajero took the Dakar that year, with Kenjiro Shinozuka, the first Japanese driver to win the race, and "
        "finished in the top four places of its class.\n\n"
        "The rally version has a large V6, four-wheel drive and a raised, long-travel suspension, with the weight kept as low as possible. Long dunes and rocky "
        "tracks demand strong parts and plenty of ground clearance, and a Pajero has both. When the class was widened to include the super production cars, the "
        "car could still stay ahead of newer competition.\n\n"
        "In 2002 and 2003 the Pajero Evolution took overall victories in the Dakar, with Hiroshi Masuoka at the wheel. Together, those wins made one of the "
        "great runs in off-road racing." },
    { "starion_4wd_gpb_84",
        "The Starion 4WD is the rally car that never raced as it should have. Mitsubishi built it in secret in the early 1980s to fight the four-wheel-drive "
        "Audis, and then the rules and the schedule got in the way.",
        "Audi's quattro had shown how much a four-wheel-drive car could do. Mitsubishi, running its Lancer EX turbo in the rally championship at the time, took "
        "notice and started working on its own. It used the Starion, a turbocharged rear-drive coupe, as a base. The aim was to qualify it in Group B, which "
        "meant building 200 road cars.\n\n"
        "Under the hood is a turbocharged four-cylinder, bored out from 2.0 to 2.4 liters, with an output of about 355 horsepower. The four-wheel drive is full "
        "time, with a center differential that uses a viscous coupling. It was a serious machine, meant to take on the strongest cars in the sport.\n\n"
        "Development ran late, and the car missed the deadline to be approved for Group B. It started in a French rally, where it won its class, and on a trial "
        "basis in the last round of the world championship. Then Mitsubishi stepped away from the series. The Starion 4WD remains a Group B car that never "
        "really ran." },
    { "i_concept_03",
        "The i is a small car with an unusual layout. It is about as short as a city car can be, and it puts its engine behind the seats instead of up front. "
        "In 2003, it was still a concept.",
        "Mitsubishi presented it as a vision of what a city car could be. The body is a tall, rounded bubble with a long wheelbase and wheels pushed to the "
        "corners, which gives a roomy cabin for the size. Mitsubishi used a small three-cylinder engine, mounted low and behind the driver, to drive the rear "
        "wheels.\n\n"
        "The layout has some real advantages. With the weight at the back, the rear wheels have plenty of grip for traction, the front wheels are free to "
        "steer, and the turning circle is tiny. The flat floor leaves space for people and luggage. In the corners the car feels balanced, if not exactly fast.\n\n"
        "With no engine in the nose there is also more room there to absorb a crash. It is an odd mix of a toy and a serious piece of design, and it does not "
        "look like any other car in the game." },
    { "nike_one_04",
        "A concept car that exists only in Gran Turismo 4, built around the Nike name and a guess at what a sports car might be in the year 2022. It never ran "
        "on a real road or a real track.",
        "Not every car in the showroom has a history. This one has a date instead. The name looks eighteen years past the game, to 2022, and the car is a "
        "design study made for the series with the Nike brand on it, a what-if about how a fast car might look in a later era.\n\n"
        "Because it was drawn and modeled for the game, there are no factory drawings to quote and no production line to point at. Treat its numbers as the "
        "game's own. No engineer ever signed off a drawing for it, and no prototype was ever tuned on a test track. It is a design exercise that happens to be "
        "drivable.\n\n"
        "Its job is to be driven. Take it onto a track and it behaves like a very fast Gran Turismo car, with no racing record, no owners and no auction price "
        "behind it. That is its own kind of freedom. Nobody can say it was better in the old days, because it has none." },
    { "nismo270r_94",
        "Nismo's 270R of 1994, a black S14 Silvia turned into a limited street special with a stronger turbo four, a firmer chassis and a body kit that made "
        "sure you were noticed.",
        "By 1994 Nismo, Nissan's motorsport arm, had started selling whole cars and not only parts. The 270R was among its first full cars. It was built in a "
        "tiny run, about thirty cars, for people who wanted a factory-backed tuner Silvia and were happy to pay for the name on the tail.\n\n"
        "The 270 is the power in metric horsepower, roughly 266 in American terms, from the familiar 2.0-liter SR20DET. Nismo got there with its own camshafts, "
        "an intercooler and a new engine computer, and it kept the low-speed torque so the car stayed easy in traffic. A stronger clutch and driveshaft came "
        "along to carry the load. The ride sat a little lower and firmer, with better bushings.\n\n"
        "Outside, the vented hood and big rear wing did the talking. Every car was painted black, with a white line along each side. It is a small car with a "
        "big idea: that a maker could sell the tuned version itself." },
    { "nismo400r_96",
        "The Nismo 400R of 1996, the GT-R that Nismo built to show it still knew the car best: a stroked 2.8-liter engine, about 400 metric horsepower, and a "
        "run of only 99 cars.",
        "By the middle of the 1990s, outside tuners were making fast R33 GT-Rs and getting the headlines. Nismo answered with its own, a complete GT-R of its "
        "own, priced like an exotic at around $100,000. The number in the name is the output in PS, which is about 395 horsepower.\n\n"
        "The engine is the heart. Nismo started from the RB26DETT and bored and stroked it to 2.8 liters, using its own crankshaft and pistons and what it had "
        "learned in Group A and GT racing. The turbos were N1-type units run at higher boost. A twin-plate clutch handled the torque, and the driveshaft was "
        "made of carbon fiber to save weight. Bilstein shocks and thicker anti-roll bars kept the chassis in step.\n\n"
        "Only 99 were built, which is why you see it in a showroom and not in a parking lot. A titanium muffler took off a little more weight. For Nismo it "
        "settled an argument: the factory could still out-tune the shops." },
    { "fairlady_z_aero_02",
        "A Z33 Fairlady Z dressed in Nismo S-tune style parts, a concept built by Gran Turismo to show what Nissan's returning sports car could look like with "
        "a little attention from the tuners.",
        "When the Z33 Fairlady Z came back in 2002, the Z name had been out of the showrooms for a couple of years, and every tuner in Japan wanted a piece of "
        "it. This car comes from the Gran Turismo side, a showpiece finished with the kind of aerodynamic parts Nismo sold for the new Z.\n\n"
        "Underneath it is the Z33 layout: a 3.5-liter VQ V6 in front, rear-wheel drive, a six-speed manual gearbox, and a platform that Nissan also used for "
        "the V35 Skyline. S-tune is Nismo's name for its street-level package. It normally means better breathing for the engine, a freer exhaust, a "
        "recalibrated engine computer, lower and firmer springs, and aero panels around the body.\n\n"
        "As a concept it has no racing record to speak of. It is best taken as an early look at the Z33 in the tuning world, where the car would soon become a "
        "common sight at track days and drift events." },
    { "nismo_fairlady_z_ztune_03",
        "Nismo's Z-tune package for the Z33 Fairlady Z of 2003, a factory tuner version of Nissan's new sports car with a stronger V6, a sharper chassis and "
        "body parts to match.",
        "Nismo, Nissan's motorsport and tuning arm, treated the Z33 as a chance to build another proper sports car. The new Z was cheaper and lighter on its "
        "feet than the Z32 it replaced, so there was a lot to work with. The Z-tune name tells you which car it was made for.\n\n"
        "The base is a 3.5-liter VQ V6 driving the rear wheels through a six-speed manual, on the same front-midship layout as the Skyline of that period. "
        "Nismo tuning of that kind goes after the same things every time: an engine that breathes more freely, a computer that suits it, a stiffer and lower "
        "suspension, and bodywork that holds the car down at speed.\n\n"
        "Nismo had tuned Skylines and Silvias for years, and the Z-tune brought the same treatment to the new Z. For a driver the point is simple. It is a Z33 "
        "with the volume turned up." },
    { "nismo_gtr_lm_95",
        "A one-off road version of the Nismo GT-R that raced at Le Mans, with wide fenders and rear-wheel drive. It was built to satisfy the rulebook, not to "
        "sell.",
        "In 1995 Nismo took a GT-R to Le Mans in the GT class. The rules asked for a road-going version of any car entered, and Nissan did not want to build "
        "many. So it made one. The car was registered in Britain, and it is among the rarest GT-Rs of all.\n\n"
        "The odd thing is the drive. Every Skyline GT-R sold to the public had four-wheel drive, but this car sent its power to the rear wheels only, as the "
        "race cars did. The 2.6-liter twin-turbo RB26DETT was close to the standard one, and the cabin stayed nearly stock. The body was where the work went: "
        "the fenders were widened to take bigger tires, and the hood got vents and the nose got a large opening to let out heat.\n\n"
        "The race cars ran at Le Mans in 1995 and again in 1996, the second time with a much stronger engine, and they finished both years. Neither was close "
        "to winning overall. The road car is mostly a curiosity, proof that the rules were read to the letter." },
    { "r34_gtr_rtune_99",
        "Nismo's R-tune for the R34 GT-R of 1999, a factory tuner version with a reworked engine, a bigger turbo, a firmer chassis and a downforce panel under "
        "the nose.",
        "The R34 Skyline GT-R arrived in January 1999 as the most developed version of the line, and Nismo went straight to work on it. The R-tune package was "
        "for people who wanted more than the road car gave and would use it on the track. R-tune was Nismo's track-minded menu.\n\n"
        "Nismo rebuilt the engine, which it called the R1, around the RB26DETT: new turbo, racing camshafts, balancing and port work, a bigger intercooler, and "
        "a better radiator and oil cooler. The output went well past 400 horsepower. A twin-plate clutch handled it. The chassis got stiffer shocks and "
        "bushings, more front camber, race brake pads and hoses, and bodywork with a panel under the nose to add downforce.\n\n"
        "It was a car for the track day, not the commute. Nismo built it to show that the R34, already the strongest road Skyline, still had more in it than "
        "Nissan had put there." },
    { "r32_gtr_stune_00",
        "Nismo's S-tune for the R32 GT-R, sold around 2000 for owners who wanted the old Godzilla to keep up with newer cars without turning it into a race "
        "car.",
        "By 2000 the R32 was a decade old, and its owners were hard to separate from it. Nismo, which had been tuning GT-Rs since the Group A days, offered the "
        "S-tune menu as a way to refresh one: more power, more response, a stiffer feel, and nothing that ruined everyday use.\n\n"
        "The engine was the S1, built around the RB26DETT, a 2.6-liter twin-turbo six. Nismo gave it new camshafts and a different engine computer, and a "
        "free-flowing exhaust with the pipes laid out evenly from the turbos back to the collector. Output came to close to 400 horsepower while the engine "
        "kept good torque at low revs. The clutch and the limited-slip differential were strengthened to match, and the suspension sat only a touch lower with "
        "stiffer bars.\n\n"
        "The result was a GT-R that was quick but easy to place. Drivers said you could take it to the track, run all day and drive home." },
    { "_180sx_x_96",
        "The 180SX Type X, the turbocharged hatchback version of Nissan's small rear-drive coupe. It shares its chassis with the Silvia and gives away very "
        "little in fun.",
        "The 180SX appeared in 1989 as the Silvia's hatchback sister, with pop-up headlights and a big glass tailgate. The 180 came from the 1.8-liter turbo "
        "four it started with. It sold in the shadow of the Silvia for a while, and then people noticed how good it was to drive.\n\n"
        "By the mid-1990s the Type X was one of the turbo trims on offer. It has the 2.0-liter SR20DET, a turbo four with around 200 horsepower, driving the "
        "rear wheels through a five-speed manual. The suspension is struts in front and a multi-link layout behind, the same clever setup that made the S13 and "
        "S14 Silvias so easy to slide. A limited-slip differential helps when you do.\n\n"
        "The car has a second life in drifting. Cheap, light and balanced, it became a standard weapon in Japanese sideways contests, and owners often swapped "
        "on the nose of a Silvia and called the result a Sileighty. A Type X in good order is a good place to start." },
    { "_240sx_silvia_us_96",
        "The 240SX of 1996 is the American version of the S14 Silvia, with a larger four-cylinder and no turbo. It trades some noise and some speed for easy "
        "daily driving.",
        "Japan kept the best Silvia engines at home. The United States got a different recipe. Nissan took the S14 body, a little wider and longer than the S13 "
        "it replaced, and fitted the 2.4-liter KA24DE, a twin-cam four with plenty of torque and not much of a rev appetite. It makes somewhat over 150 "
        "horsepower and sends it to the rear wheels.\n\n"
        "Underneath it is a proper rear-drive sports coupe. The front has struts, the rear a multi-link layout, and the car is light enough that the modest "
        "power is lively. A limited-slip differential was offered. The S14 grew in size over the S13, and some fans felt it lost a little sparkle in doing so, "
        "although the extra width helps stability.\n\n"
        "The 240SX never had the turbo power of the cars sold in Japan, but that did not matter to the people who liked it. They bought it for the handling, "
        "found out how well it responds to boost and a swap of the engine, and made it a favorite on American drift courses." },
    { "_240sx_180_us_96",
        "Nissan sold the Silvia and 180SX family in America as the 240SX, with a 2.4-liter four in place of the Japanese turbo. It is a light, rear-drive "
        "coupe, with a hatch shape and pop-up lamps.",
        "Nissan's small rear-drive coupe went to the United States in 1989. Rather than ship the small turbo four from Japan, the company chose a bigger and "
        "calmer engine, a 2.4-liter four. It gave strong low-speed pull and good durability, and kept the price low. The body kept the sharp lines and flip-up "
        "headlights that made the Japanese cars popular.\n\n"
        "The chassis is the part that counts. It is a front-engine, rear-drive layout with struts at the front and multi-link rear suspension, light and well "
        "balanced, and with a limited-slip differential on some versions. Without turbo power it is not a fast car, but it is an honest one. It gives clear "
        "feedback, and it goes where you point it.\n\n"
        "That honesty has kept it alive. American enthusiasts tuned and raced it for years, and many fitted the Japanese SR20DET in place of the original four. "
        "Whatever is under the hood, the car is still a good teacher." },
    { "_240rs_gpb_rally_85",
        "Nissan's 240RS rally car, a rear-drive Silvia built for Group B with a 2.4-liter four. It came a little late, and the era of four-wheel drive passed "
        "it by.",
        "In the early 1980s Nissan had a strong rally record, and Datsuns had won on the Safari Rally. When Group B arrived, the company needed a new car. It "
        "chose the Silvia, a light, rear-drive coupe, and gave it a 2.4-liter engine, the FJ24, with four valves per cylinder and about 240 metric horsepower.\n\n"
        "To be accepted, the 240RS had to be built in a set number as a road car, and Nissan made about two hundred of them. The rally version used fiberglass "
        "for the hood, trunk lid and fenders, plastic for most windows and a stripped interior, which brought the weight to a bit under a ton.\n\n"
        "The three works cars ran the 1983 Safari and all retired with engine trouble. A private entry came in fourth. Nissan developed an improved car, but "
        "Group B was going to turbocharged all-wheel drive, and a rear-drive naturally aspirated car had little chance. Group B itself was shut down after the "
        "accidents of 1986." },
    { "silvia_240rs_83",
        "The road version of Nissan's 240RS, a small run of Silvia coupes built so that a rally car could be entered in Group B. It is one of the rarest "
        "rear-drive Nissans of the 1980s.",
        "To enter a car in a rally class, a maker has to show that it can sell it. In the early 1980s Nissan did this in the simplest way. It built around two "
        "hundred road-going 240RS cars and put them on sale, almost all in Europe, so that the competition version could run in Group B.\n\n"
        "The recipe is unusual. The body is the third-generation Silvia, a light coupe. The engine is the FJ24, a 2.4-liter twin-cam four with four valves per "
        "cylinder, sitting in front and driving the rear wheels. Panels such as the hood and trunk lid are made from fiberglass-reinforced plastic, and the "
        "windows are lighter than glass. The car keeps the Silvia's shape and not much else.\n\n"
        "Rallying moved to turbocharged all-wheel drive, and the 240RS never became the winner Nissan wanted. Today it is a collector's item, remembered for "
        "its rarity and as one of the last rear-drive attempts at the top level of the sport." },
    { "_240zg_71 fairlady_240zg_71",
        "The Z with a long nose. The 240ZG added a plastic extension to the front and flared fenders to the successful Z coupe, and it is the version people "
        "picture when they hear the number 240.",
        "The first Z came to Japan in 1969, with a campaign inside Nissan led by Yutaka Katayama, who ran the company's American sales and was sure that the "
        "market wanted a real sports car. The Z was low, long and affordable, with a straight-six, and its price was one the Europeans struggled to match. In "
        "1971 came the G-nose version for the Japanese market.\n\n"
        "The 240 is the engine size, 2.4 liters, in a single-cam inline-six with around 150 horsepower. The suspension was independent at all four corners, "
        "with struts in front, and a manual gearbox drove the rear wheels. The long nose and the bolted-on fender flares gave the car a stance that people "
        "still copy.\n\n"
        "The Z was also a rally car. It won the East African Safari Rally in 1971 and again in 1973, a punishing event that tested the toughness of the engine "
        "more than anything. The G-nose car is one of the most wanted Japanese classics of its age." },
    { "_300zx_2by2_us_98 _300zx_2seat_us_89 _300zx_2seat_us_98",
        "The Z32 300ZX, a wide, low and fast Nissan coupe from the turn of the 1990s, with a 3.0-liter V6 mounted well back and, in its best form, twin "
        "turbochargers.",
        "By the end of the 1980s Nissan was in a fast-moving race with Toyota and Honda to build the best Japanese sports car. The Z32 was its answer. It was "
        "the first complete redesign of the Z, with a wide, flat body instead of the long, narrow shape of the earlier cars, a size aimed at the whole world "
        "and not only Japan.\n\n"
        "The 3.0-liter VG30 V6 sits low and far back, close to the front axle, so that weight divides nearly evenly between the wheels. The naturally aspirated "
        "engine makes a little over 200 horsepower, and the twin-turbo makes about 300 in its American form. The turbo cars also had four-wheel steering. "
        "Nissan's engineers fitted an ABS system that did not kick back through the pedal, advanced for the time.\n\n"
        "The price was high, as with most Japanese flagships then. Nissan won titles in American IMSA racing with a 300ZX Turbo, and then the Z went quiet when "
        "the economy slumped. Only a few years later it returned, with a new engine and a new look." },
    { "_350z_03 fairlady_z_s_02 fairlady_z_st_02",
        "The Z33, Nissan's return to the affordable sports car: a 3.5-liter V6 up front, rear-wheel drive, a six-speed manual and a price that undercut the "
        "Europeans. It sold as the 350Z abroad and the Fairlady Z at home.",
        "By the end of the 1990s Nissan was short of money and the Z had been out of the showrooms for a time. When Carlos Ghosn took over, one of the first "
        "jobs was to bring it back. A concept appeared at the Detroit show in January 2001, and the real car followed the next year, looking a lot like it.\n\n"
        "It is a two-seat coupe on Nissan's FM platform, which it shares with the V35 Skyline, and that sharing is what kept the cost down. The engine is the "
        "3.5-liter VQ35DE, rated at close to 280 horsepower, and the car is short and stiff, with a wide track and good weight balance. Brembo brakes were on "
        "the better versions, and a limited-slip differential was available.\n\n"
        "The Z33 did what the original did in 1969. It showed that a fast, simple and good-looking coupe could be bought by ordinary people. Sales were strong, "
        "and tuners everywhere took it up straight away." },
    { "_350z_roadster_03 fairlady_z_roadster_03",
        "The Z33 with the roof taken off. A power-operated cloth top folds away behind the two seats, over the same 3.5-liter V6 and rear-wheel-drive layout as "
        "the coupe.",
        "Nissan added the open car in 2003, soon after the coupe. The Z had always been a coupe first, but its biggest market was California, where the open "
        "version made obvious sense. The Z32 had also been offered as a convertible in its day, so the idea was not new.\n\n"
        "Taking the roof off a coupe means making up the lost stiffness somewhere else, so the Roadster has extra bracing under the floor and around the cabin. "
        "It makes the car a little heavier than the coupe, but not by much. The top works from a switch and stows under a hard cover that keeps the lines "
        "clean. The engine is the same VQ35DE, putting out close to 280 horsepower, and a six-speed manual was available.\n\n"
        "Driving it is mostly about the sound. A V6 of this kind gives a smooth, strong note that you hear better with the top down, and the car stays composed "
        "in corners. It suits a long road and a free weekend." },
    { "_350z_gt4_05",
        "A special 350Z sold in Europe to mark the release of Gran Turismo 4. Under the paint it is the regular Z33, with the stronger V6 that came after the "
        "first cars.",
        "Gran Turismo and Nissan worked together for years, and the Z33 was in the game in several forms. For the launch of the fourth game in Europe in 2005, "
        "Nissan made a limited edition of the car with Gran Turismo identity, so that players could buy the real thing they had been racing on screen.\n\n"
        "It was based on the 350Z of the time, a two-seat coupe with a 3.5-liter VQ V6 giving close to 300 horsepower in the later cars, driving the rear "
        "wheels through a six-speed manual. The chassis is the same one as every Z33: double wishbones in front, a multi-link layout behind, a wide track and a "
        "short wheelbase, and Brembo brakes. The edition was about trim and appearance more than about changing the way the car drives.\n\n"
        "It is a small piece of history for the series. It was a limited road car sold in Europe to celebrate a video game, and the same car sits in that "
        "game's garage." },
    { "_350z_lm_us_02 z_tmv_lm_01",
        "A Z33 imagined as a Le Mans prototype: wide, carbon bodied, with a twin-turbo V6 and a big wing. It exists only in Gran Turismo, a what-if from the "
        "design team.",
        "The Z had history in endurance racing. In the early 1990s the Z32 300ZX Turbo won titles in America's IMSA GT series, in its famous red, white and "
        "blue paint. When the Z33 was revealed, the Gran Turismo team asked what a modern one might look like on a track like Le Mans or Daytona, and built "
        "this car for the game.\n\n"
        "Nobody built it in real life. It follows the layout of a GT1-era prototype. The body is a carbon composite shell, much longer and wider than the road "
        "car, about 175 inches long and 78 wide, with a large front splitter and a rear wing. The engine is a twin-turbo version of the 3.5-liter VQ, producing "
        "around 590 horsepower, with racing double-wishbone suspension and bigger ventilated brakes.\n\n"
        "It never raced, so there is no result to quote, only the pleasure of driving a car that could only exist in the game. The shape, though, still carries "
        "the Z's proportions: long hood, short tail, and a low cabin." },
    { "bluebird_1600dx_67",
        "The Bluebird 510, the Nissan that taught the world that a Japanese family car could be modern. This is the plain 1600 Deluxe, the one without the "
        "sporting trim.",
        "Nissan merged with Prince in the 1960s and the 510 shows what the two companies did with each other's ideas. Launched in 1967, it dropped the old "
        "frame for a unibody shell, put an overhead-cam engine in front and gave it independent suspension all around. In its price class that was a very short "
        "list.\n\n"
        "The 1.6-liter L16 four is a single-cam unit, simple and strong, driving the rear wheels. Suspension is MacPherson struts in front and semi-trailing "
        "arms behind, a layout Nissan would use for years, and front disc brakes were available. The Deluxe version is the comfortable model of the line. The "
        "sportier SSS added twin carburetors and a floor shift.\n\n"
        "The 510 sold well around the world, and in America as the Datsun 510 it became a cult favorite among club racers, who loved how much grip a cheap "
        "sedan could have. This is its quiet side, with no stripes and no fuss." },
    { "bluebird_1600sss_rally_69",
        "The 510 Bluebird in rally dress, the car that gave Nissan its first outright win on the East African Safari. It is a small, light sedan that beat "
        "bigger and faster machines with toughness.",
        "Nissan had won its class on the Safari in 1966 and wanted the overall title. The new 510, on sale in 1967, was a better base for the job than the old "
        "410. It had an overhead-cam engine, independent suspension all around, and a light body, which suits a rough road.\n\n"
        "Against bigger rivals it gave away speed on the straights. It won time back on the winding stretches, where the handling helped, and it was strong "
        "enough to survive the mud, rivers and potholes that wrecked cars on the Safari. The works cars used the 1.6-liter L16 engine with sporting parts.\n\n"
        "The result came in 1970, when a works 510 took the Safari overall. It is a car that won because it lasted, which is exactly the kind of win the Safari "
        "used to demand. The same sedan was sold to ordinary families, and the sporting SSS at the head of the range was a version they could order." },
    { "bluebird_ht_1800sss_79",
        "The 910 Bluebird, a boxy, straightforward rear-drive sedan and coupe with a plain face and big windows. This 1800SSS hardtop is the sporting version.",
        "The 510 of the late 1960s had set a high bar for the Bluebird name, a worldwide success that people still talk about. When the 910 arrived in 1979 "
        "Nissan chose to play it safe. It used simpler styling, large windows, a plain grille and conventional mechanical parts, and offered it as a four-door "
        "sedan or a two-door coupe, with engines of 1.6, 1.8 and 2.0 liters.\n\n"
        "The SSS is the part to know. It has rack-and-pinion steering, and a semi-trailing arm suspension at the back, with ventilated front disc brakes for "
        "stopping. All of that made the 910 more agile than its size suggests, and the 1.8-liter four in the SSS makes it lively enough to enjoy.\n\n"
        "Sales started slowly and then picked up as new versions arrived, including a turbocharged 1800 that made around 130 horsepower. The 910 was the last "
        "Bluebird with rear-wheel drive, since the next generation changed to the front wheels, and for some fans that makes it the end of an era." },
    { "be1_87",
        "The Be-1, a small retro-styled Nissan built on the March, made in a limited run that sold out almost at once. It was the first of the company's Pike "
        "Cars.",
        "Nissan showed a concept called the Be-1 at the 1985 Tokyo Motor Show, and the public liked it so much that the company built it. Production began "
        "about fifteen months later. The name came from an in-house label, B draft number one. The Pike Car programme was meant for small, shapely cars that "
        "would feel fresh.\n\n"
        "Underneath is a first-generation March, with its platform, engine and gearbox, so the Be-1 is no sports car. What is different is the body, with soft "
        "curves, rounded lamps and a tiny, friendly face, and the electric canvas roof. The engine is a 1.0-liter four with about 50 horsepower.\n\n"
        "The run was limited to 10,000 cars, built mostly by hand, and it was gone within days. It changed what a Japanese maker could do with a small car, and "
        "led to the PAO, the Figaro and the S-Cargo." },
    { "pao_89",
        "The PAO, Nissan's second Pike Car, a small retro hatchback with a canvas roof and a look borrowed from the little European cars of the 1960s. It was "
        "built in a limited run and sold in 1989.",
        "After the Be-1 sold out, Nissan decided to try again. Nissan showed the PAO in Tokyo in 1987, and it went on sale in early 1989. The idea was the same "
        "as before: take a cheap, ordinary small car and give it a body that makes people smile. This time Nissan set no fixed number. It took orders for three "
        "months, then built every car that had been requested.\n\n"
        "Under the skin it is the March once more, with the chassis, engine and gearbox of the three-door car. Nissan put its effort into style, not speed. The "
        "body panels have flat surfaces, round lights and small details such as exposed hinges, and the roof is canvas that can be opened.\n\n"
        "Nobody bought a PAO to go fast. The 1.0-liter engine barely pushes it along. It was meant for short trips, as a friendly object that people would want "
        "to park in front of their door. For that, it was ideal." },
    { "cube_x_98",
        "The first Cube, a tall, boxy little Nissan from 1998 that was built on the March and was made for city life. It gave small-car buyers a taller seat "
        "and a lot more headroom.",
        "By the late 1990s Japanese buyers wanted small cars with more space inside. Nissan took the platform of the March and gave it a tall, square body and "
        "a big rear hatch. The result was cheap, practical and, with its upright shape, a little comic. It looked like nothing else on the road, and nothing "
        "about it tried to look fast.\n\n"
        "The engine was a small four, around 1.3 liters, and a continuously variable automatic was common. Mechanically it was simple: front-wheel drive, "
        "struts in front, a light torsion beam at the back. That left the real work to the body. The cabin was airy, with a tall roof and upright seating.\n\n"
        "The Cube was not meant to win races, and nobody wore a helmet to drive one. Its place in history is as the start of a family of boxy Nissans, that "
        "carried on through later Cubes." },
    { "cube_ex_2wd_02",
        "The second-generation Cube, a roomy, softly boxy little Nissan with a lopsided rear window and a lounge-like cabin. This front-drive CVT version is "
        "the plain, easy one.",
        "Nissan introduced the new Cube in 2002, on the same platform as the March, and it kept the idea of a short car with a tall cabin. The styling changed "
        "from sharp edges to soft ones, and an odd asymmetric rear window made it look friendly and different. The interior was designed more like a living "
        "room than a car.\n\n"
        "FF means front engine and front-wheel drive, with the power going through a CVT, a gearbox with no fixed gears that keeps the engine at a good speed. "
        "The engine is a 1.4-liter four. The suspension is simple but well tuned for comfort and for the short wheelbase. There are lots of storage spaces and "
        "the cabin is far taller than a car this size needs.\n\n"
        "It sold very well in Japan and shows what Nissan was good at then: small ideas for ordinary life. You do not buy a Cube for speed, but it will carry a "
        "lot of shopping and a lot of grins." },
    { "z32_300zx_2seat_tt_89 z32_r_2by2_tt_98 z32_s_2seat_tt_98",
        "The Fairlady Z of the Z32 generation, Nissan's wide, low V6 coupe with twin turbos. At home it was a Fairlady Z, and it ran into the next decade as a "
        "rival to the best of Europe.",
        "When the Z32 appeared in 1989, Japan had a gentlemen's agreement on power that kept road cars to about 280 metric horsepower, and the twin-turbo Z sat "
        "right at the limit, near 276 in American terms. Every Japanese flagship of the day quoted that same figure, so the numbers were hard to compare.\n\n"
        "The engine is the VG30DETT, a 3.0-liter V6 with a turbocharger for each bank of cylinders, and it is mounted well back behind the front axle for "
        "balance. The body is much wider than the older Zs, which gives the car a firm stance in corners. It has multi-link suspension and the Super HICAS "
        "system, which steers the rear wheels a little to help turn-in. A five-speed manual gearbox was standard.\n\n"
        "The Z32 was made until 2000 in Japan, and then the Z left the showrooms for about two years before the Z33 arrived." },
    { "razo_silvia_01",
        "A Silvia S15 raced in the JGTC's smaller GT300 class by the body-kit maker C-West, and driven by Naofumi Omoto and Yasukichi Yamamoto in 2001.",
        "The Silvia was a regular sight in Japan's Grand Touring Car Championship. The S13 ran in the first season in 1993, the S14 followed, and the S15 "
        "arrived in 1999. Nismo built the engine and the body for private teams, and the cars were usually seen in the GT300 class, for smaller and cheaper "
        "machines.\n\n"
        "C-West is a company that makes aerodynamic parts. In 2001 it bought an S15 that had been a Nismo works car and entered it from the second round of the "
        "season, with its own front and rear fenders. In a class where power is limited, more downforce also means more drag, which cuts top speed, so the "
        "parts were shaped to balance the two. Early S15s had suffered from understeer, a problem of the front-engine layout, and more rigid bodies and wider "
        "front tires helped to cure it.\n\n"
        "Naofumi Omoto shared the car with Yasukichi Yamamoto, a champion of the Super Endurance series. It ended its first season 16th in the standings. A "
        "body-kit maker got to prove its parts on a racing grid, which was the point." },
    { "calsonic_gtr_00",
        "The Calsonic R34 GT-R of the 2000 JGTC season, a car rebuilt around a much lower engine after Nissan saw its rivals start to pull away from it.",
        "Nissan went into 2000 worried. Honda and Toyota had caught up, and the heavy iron-block six of the GT-R was working against it. So the engineers "
        "shortened the engine and moved the steering column, which used to pass under the oil pan, to get the six lower in the chassis. The center of gravity "
        "dropped sharply, and the car changed much more than most year-to-year updates.\n\n"
        "Some people thought the lower engine would break its mounts the first time a car went off the road. In the event the changes worked. The blue Calsonic "
        "car, number 12, carried Kazuyoshi Hoshino and Satoshi Motoyama. It won at Mine in round six and finished third in the standings.\n\n"
        "The Calsonic blue is among the oldest liveries in Japanese racing. The R32 wore it in Group A, and this car carries it forward into a class with "
        "strict weight rules and fierce competition." },
    { "calsonic_skyline_gtr_gpa_93",
        "The blue Calsonic R32 GT-R from Group A, the car that won race after race in Japan's touring car championship in the early 1990s and made the Skyline "
        "a national hero.",
        "The R32 GT-R was designed from the start to win Group A. The rules required a car built in big numbers, with a few hundred extra allowed for an "
        "improved model, and Nissan used that rule for the Nismo GT-R of 1990, with metal turbochargers in place of ceramic ones. That gave the race team a "
        "legal car, and a good one.\n\n"
        "Underneath was the 2.6-liter twin-turbo RB26DETT, which produced well over 500 horsepower in race tune, and the ATTESA four-wheel-drive system, so the "
        "car found grip when rivals could not. Its chief opponent was the Ford Sierra RS500 Cosworth, a rear-drive turbo car that could not match the GT-R's "
        "grip.\n\n"
        "Kazuyoshi Hoshino drove the Calsonic car with a style that fans loved, lifting a wheel over the curbs. From 1990 to 1993 the R32 GT-R won every race "
        "in the series, until Group A ended and the car went on to other racing. Few racing liveries from Japan are as easy to recognize." },
    { "loctite_gtr_00",
        "Loctite Zexel's R34 GT-R from the 2000 JGTC season, a car that was close to the championship and lost it on the last day, with a handicap and a fast "
        "Honda against it.",
        "After two straight titles, Nissan went into 2000 with the feeling that rivals were catching up. The engineers moved the steering column away from the "
        "oil pan, put the engine lower, then reworked the underbody and the suspension and added aerodynamic aids. On track it was nearly a different car from "
        "the one that raced the year before.\n\n"
        "Erik Comas and Masami Kageyama drove the Loctite Zexel car, and they started well, winning the first round. They did not win again, but a string of "
        "consistent finishes built up points, and they arrived at the last race, at Suzuka, in the lead of the standings.\n\n"
        "There the series' weight rule hit them. The leaders carry ballast, and they had 70 kilograms added for the final race. They could not hold off the "
        "Honda NSX and finished second, in the championship and on the day. It is a good example of how the handicap system worked." },
    { "penzoil_gtr_99",
        "The Pennzoil Nismo GT-R of 1999, the first R34 raced in the JGTC and the car that gave Erik Comas the drivers' championship in a year when it won only "
        "one race.",
        "Nissan first raced the R32 in the JGTC, then the R33, which took both titles in 1998. For 1999 it changed to the new R34. The wheelbase was 55 "
        "millimeters shorter, which helped agility. A shallower oil pan and a fuel tank moved inside the frame lowered the weight and improved balance.\n\n"
        "The new car met stronger competition than Nissan had expected, and it did not win until the fourth round of the season. It never won a second race "
        "that year, which is unusual for a champion. What it did have was reliability. It collected points steadily, while others hit trouble, and that was "
        "enough.\n\n"
        "Comas drove the Pennzoil car, and he took the drivers' title, his second in a row, at the end of the season, a champion made by consistency and not by "
        "speed alone. The R34 racer began its career as a title winner, and the next season it would be rebuilt around a lower engine." },
    { "pennzoil_gtr_01",
        "The 2001 Pennzoil Zexel R34 GT-R, a third year of development on the same chassis, lower and better shaped, and run with sharper strategy than its "
        "rivals.",
        "Having made big changes to its R34 racer for 2000, Nissan continued in 2001. The engine was lowered by another five percent, which helped the center "
        "of gravity, and the rear fenders were reshaped for better airflow. Nissan was fighting rivals whose cars were getting faster all the time.\n\n"
        "The team did well by thinking. At the fourth round at Fuji, a circuit that suited the GT-R, the weather changed in unexpected ways, and Nissan's setup "
        "and preparation left rivals struggling. In the Pennzoil Zexel car, Comas and Kageyama led early, while Michael Krumm and Tetsuya Tanaka won in the "
        "Xanavi GT-R, a Nissan one-two.\n\n"
        "Both GT-Rs stayed in the title chase to the final round, where Comas and Kageyama fell a little short of winning the crown back. The R34 was getting "
        "old, and this season shows how long it could still be made to compete." },
    { "xanavi_gtr_01",
        "The Xanavi Hiroto GT-R of 2001, a Nismo car that won a round, led for a while, and finished fifth in the end. It was reliable, and not quite quick "
        "enough.",
        "Nissan could have changed its engine between seasons, since the JGTC let a maker switch to another of its own. It looked at a lighter unit but decided "
        "to keep the iron-block six of the R34, even knowing the heavy engine hurt the weight balance. Instead it worked on the car around it.\n\n"
        "The 2001 car was based on the 2000 version, with an even shorter engine to lower the center of gravity and new body panels for better aerodynamics. "
        "Its best feature was reliability. Nissan fielded three GT-Rs, a pair from Nismo and a third run by Impul. The Xanavi car, number 22, had Michael Krumm "
        "and Tetsuya Tanaka sharing it. They were fourth in round one, third in round two, and won round four.\n\n"
        "After that the weight handicap caught up with them. Heavier cars slow down, and rivals were improving. They stayed in the title chase until the last "
        "race, where an accident and a sixth place put them fifth for the year." },
    { "xanavi_nismo_gtr_03",
        "The Xanavi Nismo GT-R of 2003, a race car that kept the R34 shape but replaced the old iron six with an aluminum V6. It won the championship.",
        "The road R34 went out of production in 2002, and Nissan used the moment to start again under the skin. The RB26 was swapped for the VQ30, an "
        "all-aluminum V6, which sat lower and lighter, and the gearbox moved to the back as a transaxle to improve weight distribution. It raced in half-ready "
        "form in 2002.\n\n"
        "For 2003 the car was finished, with pipe frames added in front and behind the cabin, and the result was a car with outstanding handling. Some called "
        "it a cornering machine. Nismo ran two cars again and Impul one.\n\n"
        "The Xanavi number 23 car of Satoshi Motoyama and Michael Krumm had no wins that year, but it scored every time, which counts in a series that adds "
        "weight for success. They won the drivers' championship, and Nismo took the team title. Other GT-Rs won races as well, and the new car was a clear "
        "success." },
    { "motul_pitwork_z_04",
        "The Motul Pitwork Z, Nismo's 2004 JGTC car, from the first season in which a Fairlady Z replaced the Skyline GT-R as Nissan's top-class racer.",
        "By 2004 the GT-R had been the standard of Nissan's JGTC effort for years, and the Z33 took over. About half the parts, including the engine and the "
        "gearbox, came from the GT-R racer. Even the basic pipe-frame layout was carried over, and the Z, a wider car on a shorter wheelbase, took the place of "
        "the GT-R.\n\n"
        "The Z cornered better than the GT-R, but it was twitchy and harder to set up for different circuits. New rules reduced the size of the air "
        "restrictors, which cut power and caused difficulties against the Toyota Supra. Four Zs entered that season: two from Nismo, one from Impul and one "
        "from Hasemi.\n\n"
        "Number 22, the Motul Pitwork car, ran with Masami Kageyama and Michael Krumm at the wheel. The team took the constructors' title for Nismo, though its "
        "drivers ended in ninth place in the standings. It was a year of change that worked in the end." },
    { "falken_gtr_nur_04",
        "Falken's R34 GT-R, entered in the Nurburgring 24 Hours for five years from 2001. It is a wide, tough, carbon-clad GT-R built for the Green Hell and "
        "for little else.",
        "Falken, the tire maker, brought a Skyline GT-R to the 24 Hours race at the Nurburgring in each year from 2001 to 2005. Its starting point was an R34 "
        "that had been set up for Super Taikyu, Japan's endurance series. The Ring is long, bumpy and fast, and the car had to be made to suit.\n\n"
        "The tires are wider, so the fenders are wider as well. Carbon fiber replaced the steel of the hood, doors and trunk lid. The all-wheel-drive system "
        "stayed, which helps on the damp, changing surface of the Eifel. The engine was a Nismo-tuned RB26DETT stretched to about 2.8 liters. It is still a "
        "GT-R in every way that counts.\n\n"
        "The drivers were nearly the same four men each year: Roland Asch, an experienced German who knew the Ring well, Dirk Schoysman, who tested cars for "
        "Nissan and had many laps of the Ring behind him, Tetsuya Tanaka, who also drove in the JGTC, and Takayuki Kinoshita. The car made a strong showing "
        "every year and finished fifth overall in 2002 and 2004, the best result for a Japanese car at the race." },
    { "exa_canopy_las_88",
        "The Exa Canopy, a small three-door Nissan with a tall, wagon-like roofline. This is the L.A. version of the sporty Type S, a small car with a fun "
        "idea.",
        "The Exa was the Pulsar's sister with a different shape. Nissan dropped the Pulsar name from the badge so that the car would stand out, and it did. The "
        "reason was the body. The Exa came as a low coupe or as the Canopy, with a taller roof over the rear that gave it the look of a small wagon. Japan sold "
        "the two separately, while America got the roof-swap idea as the Pulsar NX.\n\n"
        "Underneath it was an ordinary Pulsar, which is no bad thing. The engine was a twin-cam four of 1.6 liters with fuel injection, giving around 120 "
        "horsepower in its day, driving the front wheels through a five-speed manual or a four-speed automatic. A cheaper 1.5-liter single-cam engine came "
        "later.\n\n"
        "A roof with removable panels weakens a body, so Nissan stiffened the structure, and many owners found the Exa sharper than the Pulsar for that reason. "
        "It was quick in a modest way, and the two-body trick was the part everyone remembered." },
    { "fairlady_2000_68",
        "The Fairlady 2000, the open two-seater that Nissan built before the Z: a 1967 roadster with about 145 metric horsepower and a five-speed gearbox, a "
        "lot for a Japanese car of its day.",
        "Nissan's sports car story begins with the Datsun Sports of 1959 and the Fairlady 1500 of 1962, named after the musical. They were pleasant but not "
        "fast. In 1967 the company put a much better engine in the same shape, and the Fairlady 2000 became one of the first real Japanese sports cars.\n\n"
        "The engine is a 2.0-liter four with an overhead camshaft, giving about 145 metric horsepower. The five-speed manual has Porsche-type synchromesh, and "
        "top speed is above 120 miles per hour, a number that mattered then. A taller windshield was fitted in autumn 1967 to meet American safety rules, and "
        "some people thought it spoiled the lines.\n\n"
        "It is a car you drive with some respect. The rear end likes to slide out when you press the throttle in a bend, and the way to enjoy it is to catch "
        "that slide early. The car was built for little more than two years, and it is remembered as the best open Nissan of the decade." },
    { "fairlady_z_280zl_2s_78",
        "The second-generation Z, the S130, in its Japanese 280Z-L form: a two-seat hatchback coupe with a 2.8-liter six, built for long, easy drives.",
        "The first Z was such a hit that Nissan was careful not to spoil it. When the S130 appeared in 1978 it looked a lot like its predecessor, with the same "
        "long-hood stance, because the shape had become the Z's identity. The sports car market in Japan had been hurt by emissions rules, and the new Z showed "
        "that the segment was not finished.\n\n"
        "The engine is the L28, a 2.8-liter single-cam straight-six with fuel injection. Emissions rules held its power down, so the car depends on torque and "
        "toughness, and it pulls well from low revs. That toughness won American drivers over, who liked that it kept going. The hatchback is also practical, "
        "which makes the Z a real tourer: it takes luggage and goes on motorways all day.\n\n"
        "A T-bar roof arrived in 1980, and later cars offered two-tone paint, which suited the beaches of California. For a few years Japan also got a "
        "turbocharged 2.0-liter model, a sign of things to come in Nissan's range." },
    { "fairlady_z_300zx_83",
        "The third-generation Z, the Z31, which swapped the old straight-six for a V6 and kept the long-nosed shape. This 300ZX Turbo of 1983 was the most "
        "powerful car in Japan at the time.",
        "The Z had changed little for years, and its fans were attached to the layout. Nissan kept the outline, with pop-up headlights and a long hood, and "
        "replaced almost everything beneath. The new engine was the VG30, Nissan's first V6, short enough to be mounted farther back, which improved the weight "
        "balance and made the car more agile.\n\n"
        "In turbo form it gave about 230 metric horsepower and plenty of torque across most of the range. That made it the strongest Japanese production engine "
        "of its time. The engine was tuned for strong acceleration rather than for a peak figure. A smaller 2.0-liter turbo V6 was sold as well, and buyers who "
        "wanted a straight-six had the RB20DET in the 200ZR, which was lighter and revved with real enjoyment.\n\n"
        "The Z31 was updated in 1986, with new bodywork, and a naturally aspirated 300ZR was added. The Z31 stayed on sale until 1989, when the Z32 replaced "
        "it." },
    { "gtr_concept_tmv_01",
        "The GT-R Concept of autumn 2001, revealed without warning by Carlos Ghosn at the Tokyo show as a promise that the GT-R would return after the R34.",
        "When production of the R34 was winding down, fans worried that the GT-R name had gone. Nissan was recovering under Ghosn. On October 24, 2001 he "
        "walked onto the stage at the Tokyo show and uncovered a new concept. There had been no hints before it, and the room reacted.\n\n"
        "The shape was low and wide, with a long hood and short tail, which suggested an engine placed far back behind the front axle. Nissan said little about "
        "the mechanical parts, but the layout pointed to a front-midship design with all-wheel drive, or possibly rear drive. The concept was a look at the "
        "car's design language more than a finished car.\n\n"
        "Nissan gave no price and no output, only a look at where the GT-R might go next. The roofline pointed to a 2+2 and not a pure two-seater, and the big "
        "wheels and tires promised handling to match. In the game it also became the basis for a race version." },
    { "gtr_concept_lm_01",
        "A Le Mans version of the 2001 GT-R concept, wider and fiercer, with a twin-turbo V6, made by Gran Turismo to imagine the GT-R in the GT1 class. It "
        "never raced.",
        "The 2001 Tokyo concept showed what the next GT-R might look like, and fans were quick to ask what it would be like on a racetrack. The Gran Turismo "
        "team made its own answer. The basic body is the same, but there is a big new grille, bulging fenders and a stance that makes the car look ready to "
        "fly.\n\n"
        "Under the skin it is a racing car in the style of the late 1990s GT1 cars, and the body is much wider than the road concept. The engine is a 3.5-liter "
        "twin-turbo V6 giving around 590 horsepower. The driver sits further back to improve the balance, inside a roll cage built to racing rules.\n\n"
        "It is a what-if and nothing more. Nissan had left Le Mans after the R390, and the new GT-R was years away. As a game car it lets you drive an idea "
        "that Nissan never had to build, with the weight and the power of a real prototype." },
    { "march_12c_5d_03 micra_12c_5d_03",
        "The third-generation Nissan March, known as the Micra in Europe: a small, rounded five-door hatchback with a 1.2-liter engine and a cheerful face.",
        "Nissan showed a concept called the mm in 2001, and the next March was clearly its descendant. It arrived in 2002, the first full redesign for ten "
        "years, and it was a hit with its round headlights, soft shape and choice of colors. People used it as a commuter car and also as a surprisingly good "
        "load carrier.\n\n"
        "The car is much larger than the one it replaced, which gives more room inside, even though a few bags is still about all the trunk will hold. The "
        "1.2-liter CR12DE is a twin-cam four, a modern small engine with around 80 horsepower. It is paired with a five-speed manual or a four-speed automatic, "
        "and the front wheels do the driving. The handling is light and easy.\n\n"
        "The car is not for track days, but in a city it is hard to fault. It is very easy to park, cheap to run, and has a pleasant interior. For many buyers "
        "that is more than enough, and it made the March one of Nissan's most popular small cars." },
    { "march_g_2wd_3dr_99",
        "The second-generation March, the K11, in its three-door G form: a round, small and clever Nissan city car that won over Europe as the Micra.",
        "The K11 arrived in 1992 and replaced a car that had already sold well in Japan. It was designed to be smooth and friendly, and it was a clear break "
        "from the boxy small cars of the 1980s. It was voted European Car of the Year in 1993, a rare prize for a small car.\n\n"
        "The car sits on a short wheelbase, with a small transverse four-cylinder engine in front driving the front wheels, struts at the front and a simple "
        "torsion beam at the rear. Engines were between 1.0 and 1.3 liters, so it is more about economy than speed. The three-door shape keeps it light and "
        "compact, and the cabin is airy for its size.\n\n"
        "In Japan the March was also the base for a one-make racing series, the March Cup, where drivers with stock cars fought in close packs. Europe's Micra "
        "was built at Nissan's plant in Sunderland, England." },
    { "primera_20te_90",
        "The first Primera, a Nissan sedan from 1990 with a front-drive chassis tuned like a European one. Its stiff ride annoyed some Japanese buyers and "
        "delighted drivers.",
        "Nissan wanted to make a car in the style of the European sports sedans, and the Primera was the test. The company studied the handling of its European "
        "rivals, and then built a car with a taut suspension and sharp steering. Some in Japan found the ride too firm. Nissan stayed with it.\n\n"
        "The 2.0Te is the good one, with the 2.0-liter twin-cam SR20DE four and about 150 horsepower. It has good torque and a quick response to the throttle. "
        "The front suspension is a multi-link design, which was rare in the class, and the car held the road well at speed. It was also built in England, at "
        "Nissan's plant in Sunderland.\n\n"
        "Enthusiasts said it was more European than the Europeans, and the phrase stuck. In America a version of it was badged the Infiniti G20. It is not a "
        "flashy car, but it taught Nissan what a good front-drive sports sedan was supposed to feel like." },
    { "primera_20v_01 primera_20v_us_01",
        "The 20V is the sport version of the third-generation Primera, with a high-revving 2.0-liter four, a six-speed manual and styling made in Europe. It is "
        "a front-drive sedan that wants to be driven.",
        "The new Primera of 2001 was bigger than the old one, aimed at the European family-car segment, and it was in a harder fight than before. Nissan Design "
        "Europe drew the exterior, with long flowing lines, and the interior was made in Japan, with a central display and controls.\n\n"
        "Most Primeras were sold with a smooth QR engine and an automatic. The 20V is the exception. It has the SR20VE, a 2.0-liter four with variable valve "
        "timing, making about 200 horsepower and revving high. The six-speed manual was the first Nissan had fitted to a front-wheel-drive car. It gives a car "
        "that is more aggressive than its family looks suggest.\n\n"
        "The suspension was tuned to match, and the car handles well for a sedan of its size. It was a late and serious attempt at a sports sedan, and it "
        "remains one of the better front-drive Nissans, even if few people noticed at the time." },
    { "r390_race_98",
        "The R390 GT1, the car with which Nissan went to Le Mans to win. It is a carbon-fiber prototype designed by Tony Southgate and built with TWR, and in "
        "1998 it finished third.",
        "Nissan had been in endurance racing for years, and in 1997 it decided to attack the GT1 class at Le Mans. It teamed up with Tom Walkinshaw's company "
        "in England. Tony Southgate, who had drawn Jaguar's Group C winners, designed the car, and it used the 3.5-liter twin-turbo V8 that Nissan had "
        "developed for Group C.\n\n"
        "The body is a carbon-composite monocoque. The first cars in 1997 were entered without enough testing and did poorly, and for 1998 Nissan made large "
        "changes: ABS and traction control, and a new gearbox from X-Trac in place of the old one. With more time on the track, the cars came to Le Mans better "
        "prepared.\n\n"
        "Porsche, Toyota, Mercedes and BMW were all there. Porsche took the first two places, and the number 32 R390 came third, Nissan's best finish at the "
        "Sarthe. It was the high point of a long effort." },
    { "r390_road_98",
        "The R390 road car, a street-legal supercar made so that a racing car could enter Le Mans. It is a carbon-fiber GT1 with a trimmed cabin, and no record "
        "of it ever being sold.",
        "In the 1990s the Le Mans rules asked for race cars to be based on road cars. Nissan took advantage of a rule that allowed any car to race as long as "
        "it met the safety requirements, and built a road R390 to meet the letter. It was Nissan's first true supercar, shown in May 1997.\n\n"
        "It was developed with TWR in England. The body is the same carbon composite monocoque as the racing car, and so is the twin-turbo 3.5-liter V8. In the "
        "road car it is detuned to about 345 horsepower, while the race car made more. The cabin was made more civilized, with proper trim.\n\n"
        "The car was registered in Britain and shown at Le Mans on the test day. A second one with an improved body followed in 1998. Its price was said to be "
        "over a million dollars, yet nobody is known to have bought one. It exists as a rule exercise on wheels." },
    { "r89c_89",
        "The Nissan R89C, a Group C sports prototype with a twin-turbo V8 and a Lola chassis. It was the car that brought Nissan up to speed with the leaders "
        "of endurance racing.",
        "Nissan had raced in Group C since 1983 without much to show for it. In 1989 the company started again. It built a new twin-turbo 3.5-liter V8, the "
        "VRH35, and asked Lola in England to design the chassis. The car that resulted was the R89C.\n\n"
        "It was built like a Formula One car, with the engine and gearbox bolted directly to the carbon monocoque and used as parts of the structure. That is "
        "unusual in endurance racing, where cars are heavy, but this one weighed about 900 kilograms. Nissan took it to Europe for the world championship and "
        "to Japan for the national series.\n\n"
        "It was quick enough to keep up with Porsche and Mercedes, but Nissan only joined mid-season, and the team struggled to find the right setup. Its best "
        "result in both series was third. Three cars were entered at Le Mans that year. The next year Nissan dominated the Japanese series." },
    { "r92cp_92",
        "The R92CP, the last of Nissan's turbocharged Group C cars, built for Japan's national series at a time when the rest of the world had banned turbos.",
        "Group C was the top sports-car class of the 1980s. Nissan had the engine for it, a new 3.5-liter twin-turbo V8, and built the R89C around it. The "
        "company raced it in the world championship, in Japan and at Le Mans, and began to work on its own chassis.\n\n"
        "The FIA then revised the rules and banned turbocharged engines from the world series. Nissan started work on a new car for overseas races. But the "
        "Japanese championship stayed on the old rules to the end of 1992, so the turbo engine lived on there, and the R92CP was created for that fight.\n\n"
        "The engine was revised and gave around 900 horsepower in race trim, with much more for qualifying. The car had a large amount of downforce. It took "
        "the Japanese championship that year, a fitting last season for the turbo prototypes in Japan." },
    { "silvia_65",
        "The first Silvia, a hand-built coupe drawn by a German designer and sold in tiny numbers. It was a great car in an era when Japan was not ready for "
        "it.",
        "In the 1960s new styles were coming into Japan, and Nissan wanted a fashionable personal coupe. The Silvia, code CSP311, used the engine, frame and "
        "suspension of the Fairlady 1600 sports car and put a closed body over them. Albrecht von Goertz, who had designed for BMW, drew the shape.\n\n"
        "The result is clean and almost sculpted. The body looks as if it had been cut from a solid block with a sharp knife, with no decoration and no fuss. "
        "To Japanese eyes in a country that looked to Italy for style, this was a surprise coming from Germany. The 1.6-liter engine gave sporty performance, "
        "but the beauty came first.\n\n"
        "It was far too early. Few people in Japan wanted a coupe as a lifestyle choice, and with its handmade body and high price, the buyers who could afford "
        "one preferred imports. About five hundred were built in three years. It was the pioneer of Japan's specialty coupes, and the Silvia name came back a "
        "generation later." },
    { "mm_r_tmv_01",
        "The mm-R is a racing version of Nissan's mm concept, made by Gran Turismo for the game. It is a small March built as a one-make cup racer, with more "
        "power than the real ones had.",
        "Ever since the first March of 1984 there has been a one-make race series for it in Japan, the March Cup. The cars are almost standard, so that drivers "
        "decide the result. When Nissan's mm concept appeared in 2001 as a preview of the next March, the Gran Turismo team made its own racing car from it.\n\n"
        "It is not a copy of the Cup car. The Cup cars have nearly stock engines, but the mm-R has a 1.2-liter four tuned to around 138 horsepower. It has a "
        "roll cage, but keeps the dashboard and rear seats in line with the cup rules. Struts hold the front and a simple beam axle the rear, on firmer springs "
        "and dampers and at a lower ride height. The brakes are ventilated discs and the gearbox is the standard five-speed.\n\n"
        "Because the car is light, the power is plenty. It is a fine car for learning to carry speed, in the same way that real one-make cars teach it. It was "
        "made for the game, and it has no real racing record." },
    { "s13_ks_88 s13_ks_91",
        "The S13 Silvia K's, the turbocharged top model of the car that made small rear-drive coupes cool again in Japan. It is light, balanced and quick "
        "enough to scare you.",
        "When the Silvia S13 arrived in May 1988 it swept past the Honda Prelude and became the best-selling Silvia ever. It won the Japan Car of the Year "
        "award, and it was a date car as much as a driver's car, with a smooth, fashionable body in an age of easy money.\n\n"
        "The 1988 K's has the 1.8-liter CA18DET turbo four with about 175 metric horsepower, and the 1991 car the 2.0-liter SR20DET with about 205. Either way "
        "it drives the rear wheels, with struts in front and a multi-link layout behind. Rear-wheel steering was an option. At about 1,150 kilograms the car "
        "feels light, and the balance is excellent, so it responds to the throttle in a way that few cars at this price can match.\n\n"
        "Many Japanese drivers learned to drift in an S13. The car was cheap, the parts easy to find and the chassis forgiving, so it became the standard drift "
        "car. Its weakness is age, but a good K's still rewards a driver who wants to find the limit." },
    { "s13_silvia_qs_88 s13_silvia_qs_91",
        "The Silvia Q's, the naturally aspirated S13: the same sharp coupe as the turbo K's, but cheaper, calmer and a good deal easier to live with every day.",
        "The S13 came out in 1988 and was an instant success among young buyers, who liked the clean lines and the fact that it was rear-drive. Nissan sold it "
        "in several grades. K's was the sporting turbo, and Q's and J's were the ones for people who wanted looks without the cost of insurance and fuel.\n\n"
        "In the Q's a twin-cam four without a turbo sends its power to the rear wheels: the 1.8-liter CA18DE with about 135 metric horsepower in 1988, then the "
        "2.0-liter SR20DE with about 140 from 1991. The output is modest, but the car weighs little over a ton, so it feels lively. The suspension is struts in "
        "front and a multi-link layout behind, the same as the turbo model, and the chassis was a pleasure to throw around.\n\n"
        "That is the car's lasting appeal. A Q's cannot overpower its tires, so you learn to use the whole range of a rear-drive coupe, and it forgives "
        "mistakes. Many owners later fitted the turbo engine from the K's, and the car is still a good place to learn." },
    { "s14_silvia_ks_aero_93 s14_ks_aero_96",
        "The S14 Silvia K's Aero, the turbo version of Nissan's larger, wider second act for the Silvia. It has a body kit from the factory and a stronger "
        "engine than its predecessor.",
        "When the S14 appeared in October 1993 Nissan wanted more sport in the package. The body is wider than the S13, about 68 inches across, with broader "
        "tires, and it grew a little in length and height too. The pop-up headlights of the S13 gave way to fixed lights, and a large rear spoiler sat on the "
        "tail.\n\n"
        "The K's has the 2.0-liter SR20DET turbo four, making around 220 metric horsepower, with 16-inch wheels. It drives the rear wheels, with a limited-slip "
        "differential, struts at the front and a multi-link suspension behind. The Aero parts are the bumpers and side skirts that give the car its look. The "
        "car feels more stable than the S13, though less nimble.\n\n"
        "The S14 sold less well than the S13 and some fans never took to its shape, which makes it a bargain among drifters. It carried on the family "
        "tradition, and it was the car that held the line until the S15 returned to a smaller size." },
    { "s14_silvia_qs_aero_93 s14_silvia_qs_aero_96",
        "The S14 Silvia Q's Aero, the naturally aspirated version of Nissan's second-generation coupe, with the Aero body kit and a twin-cam 2.0-liter engine.",
        "The S14 appeared in 1993 as a bigger and wider Silvia, and Nissan hoped to repeat the success of the S13. The wider body gave more stability and more "
        "room inside. The Q's was the plain, naturally aspirated model.\n\n"
        "The engine is the SR20DE, a 2.0-liter four with two overhead cams and no turbocharger, at around 160 horsepower. Power goes to the rear wheels. The "
        "suspension is the same layout as the turbo car, with struts in front and multi-link behind. The Aero kit adds smooth bumpers and skirts. Compared with "
        "the turbo version it is easier on fuel and brakes.\n\n"
        "On the road it is a good, balanced coupe that does not demand much. It is a little softer than the S13, and the wider body helps it hold a line. "
        "People who wanted more power could add a turbo, and many did, because the SR20 was one of the best-liked engines of its time." },
    { "s15_specr_aero_99",
        "The Spec-R, the turbocharged top version of the last Silvia. The S15 came back to a compact size, and this is the one with a six-speed gearbox and "
        "about 250 horsepower.",
        "The S14 had struggled, so in January 1999 Nissan went back to basics. The S15 is shorter, narrower and stiffer than its predecessor, closer in spirit "
        "to the popular S13. It was meant to be a driver's car, not a luxury coupe, and the body is a good deal more rigid than the old Silvias.\n\n"
        "The SR20DET turbo four of the Spec-R makes around 250 metric horsepower and 202 pound-feet of torque, and it sends it to the rear wheels through a "
        "close-ratio six-speed manual and a helical limited-slip differential. The suspension keeps the layout of the older cars, with improvements throughout. "
        "The Aero version has the front and rear bumpers and a rear wing.\n\n"
        "The S15 was the end of the line. When emissions rules tightened in 2000, the Silvia struggled to meet them, and production stopped in 2002. As the "
        "last of the family, and the best balanced, the Spec-R is among the most sought-after cars of its type." },
    { "s15_silvia_specs_aero_99",
        "The Spec-S, the naturally aspirated version of the S15 Silvia: the same compact rear-drive coupe as the turbo Spec-R, with a calmer engine and a lower "
        "price.",
        "The S15 was introduced in January 1999 as a return to the compact size and simple purpose of the S13. It had a stiffer body than the S14, with a "
        "better chassis, and the Silvia was meant to be an enjoyable car for people without a large budget.\n\n"
        "The Spec-S uses the SR20DE, a 2.0-liter four with twin cams, rated at about 163 horsepower and 141 pound-feet of torque. Drive goes to the rear "
        "wheels, through a manual or automatic box. The Aero bodywork, with its own bumpers and side skirts, gives it a more modern look. Despite the modest "
        "power the Spec-S was a good-handling car that rewarded careful driving.\n\n"
        "The Spec-S is the sensible version, with fewer repair bills than the turbo and less to go wrong. Production ended in 2002, and few small rear-drive "
        "coupes were left after it." },
    { "silvia_varietta_00",
        "The Silvia Varietta, a convertible version of the S15 with a folding metal roof, built in small numbers from the naturally aspirated Spec-S.",
        "Nissan added the Varietta to the S15 range in 2000 to widen the appeal of the Silvia. It was built from the Spec-S, the non-turbo version, and instead "
        "of a cloth top it used a rigid roof that folded into the trunk, which was a clever idea for a small coupe. It was made by Autech, Nissan's "
        "special-vehicle arm.\n\n"
        "The engine is the 2.0-liter SR20DE four, around 163 horsepower, driving the rear wheels. The chassis is the stiff S15 body with reinforcements to make "
        "up for the lost roof. The metal roof gives the car a quiet cabin when closed and a bright one when open, though it adds weight and takes up the trunk.\n\n"
        "It arrived at the end of the Silvia story, and S15 production stopped in 2002. The Varietta was built in small numbers and is an unusual car, a sporty "
        "coupe that turned into a small roadster at the push of a button." },
    { "skyline_1500dx_63",
        "The Skyline 1500 Deluxe of 1963, a plain family sedan from the Prince company that promised to need almost no maintenance. It was an ordinary car with "
        "a very unusual boast.",
        "Today we expect a car to run without fuss. In the early 1960s it was a boast. The Skyline 1500 Deluxe, launched in November 1963, was built around an "
        "engine that the maker claimed would need no disassembly or repair for two years. It was a simple car designed to be dependable for ordinary people.\n\n"
        "The body is a plain three-box shape with straight lines, big windows and clear instruments. The mechanics are simple too, with a modest 1.5-liter "
        "engine and no clever suspension. A three-speed gearbox was standard, and a four-speed with a floor lever was offered in 1965.\n\n"
        "That floor lever came from the racing Skyline of the 1964 Japanese Grand Prix, and from this point the Skyline name belonged to motorsport. The 1500 "
        "is a modest start, a car that was brought out to be reliable, and it is hard to see in it the fast road cars that came later." },
    { "skyline_2000gtb_67",
        "The Skyline 2000GT-B, the small Prince sedan that was given a six-cylinder engine and a longer nose so that it could take on Porsche at the Japanese "
        "Grand Prix. It is the ancestor of every GT-R.",
        "Prince had been beaten at its home race, and it wanted revenge. In 1964 a Skyline GT led a Porsche 904 for a short time on one lap, an astonishing "
        "sight, and the road version appeared in February 1965 as the 2000GT-B. The more basic version was called the GT-A.\n\n"
        "The engineers took the light Skyline 1500 and stretched its nose by about eight inches to fit the 2.0-liter six from the larger Gloria. In the GT-B it "
        "has three twin-choke Weber carburetors, six barrels for six cylinders, and makes around 125 horsepower, with a top speed near 112 miles per hour. A "
        "floor shift is standard.\n\n"
        "It was a small car with a big engine, and nothing else in its class felt like it. From this model the line ran straight to the GT-R, which arrived a "
        "few years later with a racing engine. Fans called the racing version Ska-G." },
    { "skyline_sport_coupe_60",
        "The Skyline Sport, a hand-built Prince coupe drawn by Giovanni Michelotti, made in very small numbers in the early 1960s. It is one of the most "
        "elegant Japanese cars of its time.",
        "In the early 1960s Japanese cars had little reputation for beauty. Prince Motor Company set out to change that and asked Giovanni Michelotti, the "
        "Italian stylist, to help. He produced two designs on a bare Prince chassis, a coupe and a convertible, and the cars were built after the prototypes "
        "were shown.\n\n"
        "Almost every part was made by hand, which made the car costly, and only about sixty were built. The chassis was taken from the Gloria sedan, with a "
        "four-cylinder engine of 1.9 liters. The shape is simple and light, with a thin roof and a long, low body that looks Italian. Prince was also the maker "
        "of the first Skyline sedan of 1957, and this car was meant to give the name some glamor.\n\n"
        "It never became a volume car. Its value is as proof that Prince could build something handsome, and it stands near the start of the story that led to "
        "the Skyline GT and, after the merger with Nissan, to the GT-R. It is a rare, quiet beginning to a loud family." },
    { "kpgc110_skyline_gtr_73",
        "The Kenmeri GT-R, the second Skyline to wear the GT-R badge and the shortest-lived. It was on sale for only a few months and never raced anywhere.",
        "The Skyline of 1972 got the nickname Kenmeri from a television commercial, and it was an immediate hit. The body is smooth and clean, with the four "
        "round tail lights that still say Skyline. It was larger than the earlier boxy car, nicknamed Hakosuka, and looks bigger than it is.\n\n"
        "The GT-R returned in January 1973 with the same S20 straight-six as the earlier GT-R, a twin-cam engine with four valves per cylinder that was nearly "
        "a racing engine in a road car. It made about 160 horsepower. The suspension was struts in front and semi-trailing arms behind.\n\n"
        "It ought to have won races. The trouble was that emissions rules were coming in, and the S20 was too wild to clean up. After three months and 197 cars "
        "Nissan stopped production, and the car never went to a race track. The GT-R name rested for sixteen years, until the R32 arrived in 1989." },
    { "v35_skyline_coupe_350gt_03",
        "The Skyline Coupe 350GT, the two-door V35 of 2003: a rear-drive grand tourer with a 3.5-liter V6 that has little to do with the Skyline that came "
        "before.",
        "With the eleventh Skyline in 2001 Nissan changed the letter in its code, from R to V, and abandoned the old straight-six. The car was built on a new "
        "platform called FM that also underlies the Z, and it was meant for the world market, where it was sold as the Infiniti G35.\n\n"
        "The coupe followed the sedan in January 2003. It has the VQ35DE, a 3.5-liter V6 that is smooth and strong, with around 280 horsepower, and a choice of "
        "a six-speed manual or an automatic. The suspension is independent all around, the layout is front engine with rear drive, and it shares many parts "
        "with the Fairlady Z, which brings costs down.\n\n"
        "It is a very capable and comfortable car. To purists it is not a true Skyline, since the GT-R is missing, but as a GT for fast, long journeys it is "
        "excellent, and it showed where Nissan was going." },
    { "skyline_300gt_01",
        "The V35 Skyline Sedan 300GT, the first of Nissan's new-style Skylines: a four-door rear-drive car with a V6 where the straight-six used to be.",
        "The V35 was announced in June 2001 and was a big break with the past. The R code was dropped, the straight-six was gone, and the car moved onto "
        "Nissan's new FM platform, a front-engine, rear-drive base designed to be used by everything from sedans to SUVs. In America the car was sold as the "
        "Infiniti G35.\n\n"
        "The 300GT has a 3.0-liter V6 from the VQ family. Nissan's V6 engines of this period were smooth and well-regarded, and this car sends its power to the "
        "rear wheels through an automatic gearbox. The ride is comfortable, the cabin is quiet and the car feels more like a luxury sedan than a sports one.\n\n"
        "It is less exciting than its ancestors, but it was a sales success, and it laid the groundwork for the coupe. Fans of the old Skylines did not all "
        "like it. Nissan thought it was the right move for the market." },
    { "skyline_350gt8_02",
        "The Skyline Sedan 350GT-8, the strongest of the V35 sedans, with a 3.5-liter V6 and a sporty tune. It brought real speed to the family four-door.",
        "The V35 sedan arrived in 2001 with a 2.5- and a 3.0-liter engine, and in 2002 Nissan added the VQ35DE, a 3.5-liter V6. It was a bigger engine than the "
        "Skyline had used for a long time, and it made the car a serious performer.\n\n"
        "The 3.5-liter delivers close to 270 horsepower and a lot of torque, through an Extroid toroidal CVT that has an eight-step manual mode. The car is "
        "front-engine and rear-drive, built on the FM platform that is shared with the Z, and it has independent suspension all around. The sedan handles "
        "better than a family car of this size has any right to, and the V6 is smooth right up to the limit.\n\n"
        "It does not look like a performance car, which is part of its appeal. It carries four adults, is quiet at speed, and surprises people who think of the "
        "Skyline only in terms of GT-R. It is the car for someone who wants a sports sedan with no fuss." },
    { "r34_skyline_gtr_00",
        "The R34 Skyline GT-R, the last of the line before Nissan left the Skyline behind: a shorter, stiffer R33 with a refined twin-turbo six and four-wheel "
        "drive.",
        "The R34 appeared in January 1999, and it was the car Nissan had been working toward through the whole series. It sat on a wheelbase shorter than the "
        "R33's, with a far more rigid body, and it had new aerodynamics.\n\n"
        "Under the hood is the familiar RB26DETT, the 2.6-liter twin-turbo six, rated at the usual 280 metric horsepower that Japanese makers observed by "
        "agreement. The all-wheel-drive system is ATTESA E-TS, which sends most of the power to the rear until the tires start to slip, and a six-speed manual "
        "gearbox does the shifting. Nissan also fitted a multi-function display in the dash, which could show boost, temperatures and other data.\n\n"
        "It was the last Skyline GT-R, and fans still treat it as a high point. Production ended in 2002, and the V35 Skyline that followed was a very "
        "different kind of car." },
    { "r34_gtr_v_99",
        "The V-spec version of the R34 GT-R, with the extra hardware that Nissan reserved for buyers who meant to use the car hard: active differential, aero "
        "under the nose and stiffer settings.",
        "The R34 was introduced in January 1999, and from the start Nissan offered it in two forms. The V-spec was the one to have. It cost more, and it gave "
        "the driver parts that came straight from the race program.\n\n"
        "It has the same 2.6-liter twin-turbo RB26DETT and six-speed manual as the standard car. The V-spec adds an upgraded ATTESA E-TS Pro four-wheel-drive "
        "system with an active limited-slip differential at the back, stiffer suspension, and aerodynamic parts, among them a front panel under the car that "
        "creates downforce and reduces lift at speed. The result is a car that stays settled at very high speed.\n\n"
        "On a track the V-spec is a very good car and quite forgiving, since the electronics are doing so much of the work. It is a fast and capable thing that "
        "turns hard drivers into good ones." },
    { "r34_gtr_v2_00",
        "The V-spec II is the R34 GT-R with the carbon-fiber hood and its air duct, a small change that made the best road Skyline a little lighter and a "
        "little more purposeful.",
        "Nissan updated the R34 GT-R V-spec in 2000, a year after the launch. The new V-spec II kept all the hardware of the original and added a hood made "
        "from carbon fiber, with a NACA duct in it. The weight saving is small, but a lighter nose makes the front end react faster.\n\n"
        "Everything else is as in the V-spec. The 2.6-liter twin-turbo RB26DETT, rated at 280 metric horsepower on paper though many were stronger, sends its "
        "power through a six-speed manual to the ATTESA E-TS Pro four-wheel-drive system with active rear differential. The suspension is stiff and the body "
        "carries an aerodynamic panel beneath the nose.\n\n"
        "The V-spec II is the R34 that most people picture. It was a fixture of the Gran Turismo games, and a four-wheel-drive coupe that could keep up with "
        "supercars at a fraction of the price." },
    { "r34_gtr_m_01",
        "The M-spec is the R34 GT-R for people who wanted a smoother ride. It has the V-spec's hardware but Ripple Control dampers, and a more luxurious cabin.",
        "Not everyone who bought a GT-R wanted to feel every crack in the road. Nissan offered the M-spec for buyers who spent more of their time on public "
        "roads than on circuits. The car keeps the V-spec's drive hardware, but the suspension has Ripple Control dampers, tuned for a supple ride.\n\n"
        "The 2.6-liter twin-turbo RB26DETT is unchanged, with the same 280 metric horsepower and six-speed manual transmission. What changes is the ride, which "
        "is more supple, and the interior, which has heated leather seats. The car is still all-wheel drive with the ATTESA system, and still very fast.\n\n"
        "The M-spec shows how much range the GT-R had. It could be a harsh track tool, or a long-distance express that you could drive in a suit. The two cars "
        "share most of their parts, and the difference shows over a bump." },
    { "r34_skyline_v2_n1_00 r34_skyline_gtr_v_n1_99",
        "The N1 version of the R34 GT-R, a homologation special for the production-car racing class, with a stronger engine and a bare-bones approach. It is "
        "the one for the circuit.",
        "Nissan uses the N1 name for GT-Rs that are meant to be raced in the Japanese endurance series for lightly modified production cars. To be allowed to "
        "race, the car has to be sold to the public, so Nissan makes a limited number with parts that the race teams want.\n\n"
        "The engine is the N1 version of the RB26DETT, with a reinforced block and turbochargers with metal turbine wheels, designed to survive harder use than "
        "the standard car. Around it is the usual four-wheel-drive layout and a six-speed manual transmission. Nissan quoted the same 280 metric horsepower as "
        "for the standard car, but the engine can handle much more.\n\n"
        "For collectors the N1 is the rare and honest version of the R34, built for a purpose and not for show, and one that makes the most sense on a circuit "
        "rather than on a street." },
    { "r34_gtr_v2_nur_02 r34_skyline_gtr_m_nur_02",
        "The Nur was the final R34 GT-R, a special series of 2002 that carried an engine with parts from the N1 racing program. It was named after the "
        "Nurburgring, where Nissan tested its cars.",
        "In 2002 Nissan was ending production of the Skyline GT-R. The R34 had been on sale for more than three years, and the company wanted to say goodbye "
        "with a special edition. It was named for the Nurburgring, the circuit that had been used to develop the GT-R since the R32.\n\n"
        "The Nur has an engine with N1 components, which means a stronger block and metal-turbine turbochargers, and the rest of the car reflects the final "
        "version of the R34 chassis. It is a four-wheel-drive car with a six-speed manual gearbox and the usual 280 metric horsepower, though its engine has a "
        "lot in reserve. The body and suspension are those of the V-spec II or M-spec, and Nissan built it as a limited series on top of those cars.\n\n"
        "It is a farewell, and that makes it one of the most wanted R34s. The GT-R name went quiet after it." },
    { "r34_skyline_gtr_sc_mp2_99 r34_skyline_gtr_sc_mp3_00",
        "An R34 GT-R finished in one of Nissan's special color-shifting paints. The car underneath is the standard GT-R, the twin-turbo, four-wheel-drive "
        "Skyline of 1999 and 2000.",
        "M.N.P. stands for Midnight Purple. The R34 came in a range of paints, and the Midnight Purple finishes were color-shifting ones, so the body looked "
        "purple in one light and a different color in another, a trick done with special pigments. The II was used on 1999 cars and the III on 2000 cars, and "
        "they made the GT-R look unlike any other car in the car park.\n\n"
        "Mechanically nothing differs from the normal R34. The engine is the 2.6-liter twin-turbo RB26DETT with the 280 metric horsepower that Japanese makers "
        "allowed themselves, and the power goes to all four wheels through the ATTESA system and a six-speed manual gearbox. The chassis is very stiff, and the "
        "car is quite balanced and precise.\n\n"
        "It is a detail that makes owners smile, a paint that makes a very fast car look like something from a jeweler's window." },
    { "r32_skyline_gtr_n1_91 r32_skyline_gtr_v_n1_93",
        "The N1 version of the R32 GT-R, built so that the car could race in Japan's production-car class. It has race-ready engine hardware in a road coupe.",
        "Nissan made the R32 to win Group A, but it also wanted to race in the national class for lightly modified production cars, called N1. For the rules a "
        "certain number had to be sold. The N1 GT-R was made in a limited run, and it was the one for people who intended to race.\n\n"
        "The engine is the RB26DETT, the 2.6-liter twin-turbo six, with the reinforced parts and metal-turbine turbochargers of the N1 specification, and it "
        "makes the same 280 metric horsepower as the road car on paper. The car is meant for racing, so it is kept simple, with the four-wheel-drive ATTESA "
        "system in place.\n\n"
        "It is a car for the kind of driver who wants a real racer, and who would rather have a bare cabin than a quiet one. The N1 was rarer than the standard "
        "car, and private teams used it in racing. The race-bred parts make it one of the most desired R32s." },
    { "r32_skyline_gtr_v_93",
        "The V-spec was the improved R32 GT-R of 1993: the same twin-turbo, four-wheel-drive Skyline, now with Brembo brakes and 17-inch BBS wheels from the "
        "factory.",
        "The R32 GT-R came back in 1989 after sixteen years without a GT-R, in the shape of a 2+2 coupe. It had the 2.6-liter RB26DETT twin-turbo six, rated at "
        "280 metric horsepower, and the ATTESA E-TS four-wheel-drive system, and it changed Japanese sports cars. The magazines in Australia called it "
        "Godzilla.\n\n"
        "In 1993 Nissan added the V-spec. It has Brembo brakes and 17-inch BBS wheels, and it keeps the Super HICAS rear-wheel steering. Everything else is the "
        "same, which means a body that is compact and clean, a rear that is very stable at speed, and an engine that pulls hard.\n\n"
        "The R32 made its name in racing. It won every race in Japan's Group A series for four years, and it took the Bathurst 1000 in Australia in 1991 and "
        "1992. The V-spec was a late improvement on a car that was already ahead of its rivals." },
    { "r32_gtr_v2_94",
        "The R32 GT-R V-spec II of 1994, the final form of the first modern GT-R, with wider tires on top of an already formidable chassis and a body that "
        "still looks compact today.",
        "When the R32 GT-R arrived in 1989, it ended a long absence of the GT-R badge and surprised the world with its performance. It had a 2.6-liter "
        "twin-turbo straight-six, four-wheel drive and four-wheel steering. Nismo made a limited version, and then the V-spec and V-spec II took the car "
        "further.\n\n"
        "The V-spec II has everything the V-spec had, including the Brembo brakes and the ATTESA drive system, and it adds wider tires for more grip. The "
        "engine, at 280 metric horsepower, is unchanged. It is a car with very few weak points, a compact body and a chassis that responds to small inputs.\n\n"
        "It was the last of the R32s, and the one that most owners would choose if they wanted the car in its final form. When the R33 arrived, many drivers "
        "argued that the older car was lighter and more fun, and some still do. It is the best of the first GT-R era." },
    { "r33_skyline_gtr_n1_95",
        "The N1 R33 GT-R, the version made for the production-car racing class: a tough, simple GT-R with an engine built to take a lot of abuse on track.",
        "The R33 came out in 1995 as a larger and heavier car than the R32, and Nissan had to prove that it was still the best. Part of that proof was in "
        "racing. The N1 version was created to be used in the production-car endurance series, and a number had to be sold to the public.\n\n"
        "It has the 2.6-liter RB26DETT, with the N1-specification parts such as reinforced internals and metal-turbine turbochargers. Output is quoted at the "
        "usual 280 metric horsepower, though race teams got much more. The car carries ATTESA four-wheel drive and a five-speed manual transmission, and Nissan "
        "kept the interior spare.\n\n"
        "The N1 is the version to choose if you wanted to race an R33, or if you wanted the car with the best parts. It is rarer than the regular car, and it "
        "shows how seriously Nissan took its GT-R for the circuit." },
    { "r33_skyline_gtr_v_95 r33_skyline_gtr_v_96 r33_gtr_v_97",
        "The R33 GT-R V-spec, the version with the full performance package: an upgraded four-wheel-drive system, an active differential and stiffer settings, "
        "on a car that was faster than the R32.",
        "Nissan introduced the R33 GT-R in January 1995. People worried that it might not live up to the R32, but it did, and it proved the point with a "
        "television advertisement showing it lapping the Nurburgring 21 seconds faster than its predecessor. The hood and front fenders are aluminum.\n\n"
        "Under the hood is the 2.6-liter twin-turbo RB26DETT with 280 metric horsepower, mated to a five-speed manual transmission. The V-spec gets the ATTESA "
        "E-TS Pro system with an active limited-slip differential at the rear, upgraded brakes, and tuned suspension. The result is a car that goes around "
        "corners more flatly and sticks better than the standard model.\n\n"
        "The R33 is a bigger and heavier car than the R32, and it never had the same following, but it is more stable and more refined. It was a car for long, "
        "fast drives, and it has gained admirers with time." },
    { "r33_skyline_gtr_v_lm_96",
        "The Vspec LM Limited, a special R33 GT-R sold in 1996 to mark Nissan's Le Mans effort, with its own blue paint and a limited run for fans of the race "
        "cars.",
        "Nismo raced a GT-R at Le Mans in 1995 and returned in 1996 with a much faster one. To mark the occasion Nissan produced a limited edition of the road "
        "car, and gave it a commemorative name. It was a way to show the connection between the road GT-R and the race cars.\n\n"
        "The car is a V-spec, so it has the 2.6-liter twin-turbo RB26DETT, five-speed manual transmission, ATTESA E-TS Pro four-wheel drive, active rear "
        "differential and the stiffer chassis of the top model. The special touch is the paint, a blue called Champion Blue that links it to the race cars.\n\n"
        "It is mostly a tribute, and a chance to buy a piece of the history. Nobody mistakes it for a race car, but it shows how the two programs fed each "
        "other. The racing cars were rear-drive specials that are quite unlike the road car, but the LM Limited is a regular GT-R wearing the right color." },
    { "r31_skyline_gtsr_87",
        "The GTS-R, the Skyline that Nissan made to win Group A in the late 1980s. It was a two-door coupe with a turbo six, made in a run of 800, and it paved "
        "the way for the R32 GT-R.",
        "The R31 Skyline arrived in 1985 as a sedan and even a wagon, and loyal fans were not pleased. It lacked the sporty feel of the earlier cars, but "
        "Nissan quickly made it better, and the best of all was the GTS-R of August 1987, sold in a run limited to 800.\n\n"
        "It was made to win in Group A touring cars. Nissan took the RB20DET, a 2.0-liter turbo six, and fitted a larger T04E turbocharger and a stainless "
        "exhaust manifold, which brought it to around 210 metric horsepower. It was given its own designation, RB20DET-R. The body and suspension were also "
        "revised, and the car was rear-drive.\n\n"
        "It raced in Group A and did well there. Fans wondered why it was not called the GT-R, but the real answer arrived with the R32 two years later, when "
        "the name finally came back. The R31 is a small, forgotten chapter of the story, and a hint of what was coming." },
    { "r32_skyline_gtst_m_89 r32_gtst_m_91",
        "The Skyline GTS-t Type M, the turbocharged two-liter R32 for people who wanted the Skyline's style and speed without paying for a GT-R. It is a "
        "rear-drive coupe with a smooth six.",
        "The R32 Skyline of May 1989 was the car that gave the GT-R its foundation, and the regular Skylines benefited from the work. The body is sharp and "
        "clean, and the car is more tightly built than the R31 that it replaced.\n\n"
        "The GTS-t has a turbocharged version of the RB20 inline-six, making around 210 metric horsepower, and a five-speed manual. The Type M is the sporting "
        "version of the model, with bigger brakes and wheels than the base car to go with the engine. The rear wheels do the driving, and the chassis is "
        "balanced and fun to throw around. The GTS-t was a favorite of young drivers.\n\n"
        "It is a good example of what the Skyline was before the GT-R was reborn, a sports coupe that you could drive every day. It is now a popular choice for "
        "drifters, who prize its engine and its balance." },
    { "r32_skyline_gts25_s_91",
        "The GTS25 Type S, the naturally aspirated 2.5-liter R32 Skyline: a rear-drive coupe with a smooth six, sporting suspension and a little less fuss than "
        "the turbo.",
        "In 1991 Nissan updated the R32 Skyline with a new 2.5-liter engine, the RB25DE. The GTS25 was the version that used it, without a turbo. It is a coupe "
        "on the same body as the GT-R and the turbo GTS-t, so it shares the clean lines and the strong structure.\n\n"
        "The engine makes around 180 metric horsepower, and it is a very smooth and willing inline-six that sounds good as it approaches the red line. The Type "
        "S is the sporty trim, with firmer suspension, and the power goes to the rear wheels. The chassis was well sorted, and a high level of grip made it "
        "easy to enjoy.\n\n"
        "It is the one for the driver who does not need a turbo, a relaxed car that makes a lovely sound on a long run and still enjoys a good road with a few "
        "bends in it. Some owners have fitted turbos later, but in its original form it is a pleasant and honest sports coupe." },
    { "r30_skyline_ht2000_turbo_rs_83",
        "The Skyline 2000 Turbo RS of 1983, the first turbocharged Skyline RS: a rear-drive hardtop with a twin-cam four that put it at the front of the "
        "Japanese power race.",
        "The sixth-generation Skyline, introduced in 1981, got a new DOHC four-cylinder engine in its RS version, the FJ20, which was Nissan's answer to Toyota "
        "in the race for power. The first RS was naturally aspirated, and in 1983 Nissan added a turbocharger, and the Turbo RS was born.\n\n"
        "The FJ20ET makes about 190 metric horsepower, which was a lot in those days, and it puts the car at the top of the power table. A few months after its "
        "debut Nissan removed the grille, giving the front end a smooth face. That change led to the nickname Tekkamen, meaning iron mask. The rear wheels "
        "drive, and the car was light and quick.\n\n"
        "It was popular, and in Japan it was promoted with commercials that featured the American actor Paul Newman, who was also a racing driver. It was a car "
        "with real appeal that helped Nissan show what it could do with a turbo." },
    { "r30_skyline_ht2000_rsx_tc_84",
        "The Skyline RS-X Turbo C, the ultimate R30: a turbo twin-cam four with an intercooler, making over 200 metric horsepower in 1984 and powering the Iron "
        "Mask Skyline to the top.",
        "In February 1984, Nissan added the final model to the R30 Skyline RS line. The Turbo C had the same 2.0-liter FJ20 engine as the Turbo RS, but with a "
        "new intercooler to cool the air from the turbo. The C stands for cooler.\n\n"
        "With the intercooler the compression ratio was raised from 8 to 8.5, and the power rose to about 205 metric horsepower, with even more torque. It was "
        "the most powerful Skyline of its day. It is a light, rear-drive hardtop, and the extra torque is what you feel first. You can spot the car by the "
        "small air intake in the front spoiler.\n\n"
        "It never wore a GT-R badge, but its fans do not mind. The Turbo C is among the most loved of the old Skylines, a fast, simple car that is still "
        "popular with enthusiasts. With a four-cylinder engine up front, it is also a good deal lighter than the six-cylinder Skylines that followed it." },
    { "stagea_25t_rs_fours_98",
        "The Stagea 25t RS Four S, a Nissan station wagon with a turbo six, all-wheel drive and a sports suspension. It does the shopping, and it can also do a "
        "fast lap if asked.",
        "Nissan built the Stagea, a boxy, upright wagon, for Japan in 1996. The roofline and sharp corners make it look a little like a Volvo, and about 189 "
        "inches long and 69 wide, it is a sizeable car.\n\n"
        "The 25t has the RB25DET, a 2.5-liter turbocharged straight-six, which was a favorite engine of the period. The RS Four S version adds the ATTESA "
        "all-wheel-drive system. It has multilink suspension at the front and the rear, and the rear tread is widened for stability.\n\n"
        "It is the car for someone who wants a family wagon that is quick on a wet road. It was practical and roomy, and it had the kind of performance and "
        "grip that most wagons of its era never offered, which is why people still talk about it. It shares much with the Skyline of its day, and the RS Four S "
        "was the version aimed at drivers." },
    { "stagea_260rs_autech_98",
        "The Stagea 260RS, an Autech special that dropped the GT-R's engine into a station wagon. It is a family hauler with a Skyline GT-R heart, and almost "
        "nobody notices.",
        "Autech is Nissan's specialist for custom vehicles, and it took the Stagea wagon and gave it the best engine in the family, the 2.6-liter twin-turbo "
        "RB26DETT from the Skyline GT-R. The name comes from the 2.6 liters, and the car had the 280 metric horsepower and big torque of the GT-R.\n\n"
        "The rest of the car was upgraded to match. The suspension has multi-link layouts at both ends, with a wider rear track, and special springs and shocks "
        "made to cope with the engine. The pillars of the body were strengthened, and the car has all-wheel drive.\n\n"
        "It is one of the strangest and best of the 1990s Japanese cars. It carries the same engine as the GT-R and also luggage, which makes it a sleeper, a "
        "car that looks like a common wagon and goes as fast as a sports car. A traffic-light rival would never see it coming, and the quiet looks are the "
        "whole joke." },
    { "stream_z_04",
        "A Nissan 350Z rebuilt by Japan's Option magazine and its tuning friends for one job: a flat-out run across the Nevada desert at a very high average "
        "speed. A one-off, never for sale.",
        "Option is a Japanese magazine and video series about tuned cars, and its staff like a big idea. In 2004 they took a car to the Silver State Classic "
        "Challenge for the second year in a row. It is a timed run on a closed stretch of Nevada highway, where the whole point is to hold a huge average speed "
        "for about ninety miles. This was the second Stream Z.\n\n"
        "It starts from the Z33 Fairlady Z, but the body wears a wider, longer kit from Top Secret, shaped to keep the car planted at speeds where a stock Z "
        "gets light. JUN, a shop with real racing history, enlarged the V6 and added a big single turbocharger. A roll cage, a custom suspension and stronger "
        "brakes complete the job.\n\n"
        "Power claims run close to 1,000 horsepower. Treat that with the respect due to any dyno figure, and treat the car as what it is: a tuner's special "
        "built for one kind of race, and not for the road." },
    { "opel_astra_race_00",
        "Opel's entry in the revived DTM of 2000: a coupe in Astra clothes with a V8 and rear-wheel drive underneath. It looks like the road car and shares "
        "almost nothing with it.",
        "The German touring car series had died with the ITC at the end of 1996. It came back in 2000 with new rules and a promise of simpler, cheaper cars. "
        "Opel signed up with the Astra coupe, a handsome two-door that Bertone built for the road.\n\n"
        "Only the outline is shared. The racing car is a purpose-built shell with a 4.0-liter V8 at the front, about 450 horsepower, driving the rear wheels "
        "through a sequential six-speed gearbox. It weighs about a metric ton, which is nothing for a car with that much power. Front-drive hatchbacks do not "
        "race like this.\n\n"
        "Team Phoenix ran the cars and took a one-two finish in the opening races at Oschersleben. Manuel Reuter ended the season second in the drivers' "
        "standings, behind Bernd Schneider's Mercedes, and Opel missed the teams' title. The two-door shape with its long doors and big rear wing became one of "
        "the faces of the new series." },
    { "opel_calibra_race_94",
        "The Calibra that Opel raced in the DTM and ITC: a four-wheel-drive V6 touring car that took the drivers' title in 1996, just as the series was being "
        "closed.",
        "Opel's road Calibra of 1989 was a sleek coupe on Vectra underpinnings, known for a very slippery shape. As a touring car it needed more. The rules of "
        "the early 1990s allowed four-wheel drive, and Opel took the chance. The racing Calibra got a 2.5-liter V6 developed with Cosworth and all-wheel drive "
        "underneath.\n\n"
        "Wide arches, a deep front splitter and a big rear wing set it apart from the road car. Joest Racing, better known at Le Mans, developed the chassis. "
        "With well over 400 horsepower and four driven wheels it could leave a corner like nothing else on the grid, and it was costly to run.\n\n"
        "Opel entered it in the last DTM race of 1993, at Hockenheim, and it scored points on its first outing. Its best year came in 1996, when the DTM had "
        "become an international series and Manuel Reuter won the drivers' title. Then the manufacturers pulled out, the championship stopped, and the car was "
        "done." },
    { "opel_corsa_comf_14_3dr_01",
        "The Corsa was Opel's small family car in its third generation, a three-door hatchback with a 1.4-liter engine. It is a car for errands, and a good "
        "example of how that job is done.",
        "Opel launched the Corsa in 1982 against small European rivals like the Ford Fiesta. The third generation arrived in 2000 with a longer wheelbase than "
        "the car before, which gave the cabin a little more room for knees.\n\n"
        "It uses a front-drive layout with struts in front and a simple twist-beam axle at the back, and the rear seats fold to make room for bulky loads. The "
        "1.4-liter four-cylinder makes about 90 horsepower, plenty for a car that weighs about a ton. Comfort here is the name of the trim level, which adds "
        "the little extras that make a commute easier.\n\n"
        "In Britain this car wore a Vauxhall badge, and in Japan it went by the name Vita. It never won a race, and it was never meant to. It was meant to make "
        "a daily commute go smoothly, and it sold in large numbers across Europe." },
    { "opel_speedster_00",
        "Opel wanted a sports car and had no time to build one. So it borrowed Lotus's, and the result is one of the few small roadsters from a mass-market "
        "German maker.",
        "The Speedster shares its structure with the Lotus Elise: an aluminum tub made of extruded sections held together with glue, with the engine sitting "
        "behind the seats and the drive going to the rear wheels. Lotus builds it at its plant in Norfolk, England. The shape is Opel's own, with an angular "
        "nose and a plain, flat tail.\n\n"
        "The engine is a 2.2-liter four-cylinder, with about 145 horsepower, and the whole car weighs less than 900 kg. That is enough to be quick, and the "
        "steering has no power assist, so every ounce of road comes straight up the wheel. The roof is a cloth top you put on by hand, if you must.\n\n"
        "In Britain it is sold as the Vauxhall VX220. It is loud, rough around the edges and has only two seats, and for the people who bought one, those were "
        "exactly the reasons." },
    { "opel_speedster_turbo_00",
        "The Speedster with a turbocharger. Opel took a light Lotus-built roadster and gave it a lot more power, and the result is a much quicker car.",
        "Like the standard Speedster, the Turbo uses the Lotus Elise's bonded aluminum chassis, with the engine sitting behind the seats and the drive going to "
        "the rear wheels. The shape is Opel's. The difference is the engine: a 2.0-liter turbocharged four-cylinder from the Opel range, with about 200 "
        "horsepower, in place of the 2.2 that the base car carries.\n\n"
        "Opel added the turbo car in 2003. It cut the time from a standstill to 60 mph to under five seconds, and top speed is around 150 mph, with larger "
        "brakes to deal with it. The car weighs a bit over 900 kg, so there is no ballast to hide behind.\n\n"
        "The turbo power arrives with a delay and then in a rush, which is not what you want in a wet corner, so it rewards a driver who plans ahead. In "
        "Britain it was sold as the Vauxhall VX220 Turbo." },
    { "opel_tigra_16i_99",
        "The Tigra is a small, round two-door coupe based on the Corsa. It was Opel's answer to people who liked a Corsa but wanted something with more fun in "
        "its looks.",
        "Opel showed the idea at Geneva in 1993 and put it in showrooms the next year. It uses the Corsa B floor, which means front-wheel drive, struts in "
        "front and a simple twist-beam axle behind. The body is the work of Opel's own design studio. A big glass tail and a short nose gave it a rounded, "
        "bubble-like look.\n\n"
        "The 1.6-liter four-cylinder with four valves per cylinder makes about 105 horsepower, which is fine for a car of about a ton. It handles lightly and "
        "politely rather than sharply. Ventilated discs in front and drums behind do the stopping, and the body feels stiff for its size, which you notice on a "
        "bad road. There are rear seats, but they are for small people or for bags.\n\n"
        "It sold well in Europe, and in Britain it wore a Vauxhall badge. A very different Tigra, with a folding steel roof, followed in 2004." },
    { "opel_vectra_32v6_jp_03",
        "The Vectra C came out in 2002 as a grown-up family sedan, and the 3.2-liter V6 was the big engine when it launched. This is the version sold in Japan.",
        "Opel designed the new Vectra on a platform it shared with Saab and Fiat, so it is longer and stiffer than the car before. Chassis engineers worked on "
        "ride and noise, and an optional system could change the damper settings as the road changed. Front-wheel drive is standard, and the design is smooth "
        "rather than sharp.\n\n"
        "The 3.2 V6 has four valves per cylinder and produces about 210 horsepower, so there is more than enough for the road. A Vectra with this engine is "
        "quiet at a cruise and covers a lot of ground without effort. It sells on the idea that a sedan with a big engine can be comfortable and still go "
        "quickly.\n\n"
        "The range also included a hatchback and a wagon, but the sedan is the one that carries the big V6, and it has a large trunk to go with it. It was not "
        "a sports car, and Opel never claimed it was." },
    { "vauxhall_calibra_race_94",
        "The four-wheel-drive Calibra racing car in Vauxhall clothes: the same machine that Opel ran in the German touring car series, with a British badge.",
        "Vauxhall and Opel sold the same cars under two names, and the Calibra was one of them. The road car was a smooth front-drive coupe. The racing car kept the outline and little else.\n\nUnder the wide arches is a 2.5-liter V6 with well over 400 horsepower, driving all four wheels. Opel built it for the German touring car championship, where the rules allowed this sort of engineering, and the cars were among the most complicated of their day.\n\nIn Britain the Calibra was known as a stylish company car with a slippery shape. This one carries Vauxhall's name down its side and makes a noise no company car ever made. Its grip out of slow corners is its best weapon." },
    { "vauxhall_corsa_comf_14_3dr_01",
        "Britain knew this small hatchback as a Vauxhall. It is light, simple and easy to drive, and it was many a new driver's first car.",
        "The third Corsa arrived in 2000, and in Britain it carried a Vauxhall griffin on its nose where the rest of Europe had Opel's lightning bolt. Under the badge they are the same car.\n\nThe 1.4-liter four-cylinder makes about 90 horsepower and drives the front wheels. The car weighs about a ton, so that is enough for town and for a motorway now and then. Struts in front and a twist beam behind keep it simple and cheap to look after.\n\nA great many British drivers learned the road in a Corsa. It is slow by the standards of this game, which is a good reason to start with it: it teaches you to keep your speed." },
    { "vauxhall_tigra_16i_99",
        "A small coupe on the floor of the Corsa, with a big glass tail. In Britain it was a Vauxhall and a fashionable one.",
        "The Tigra began as a show car in 1993, and it went on sale the year after with hardly a line changed. British buyers got it with a Vauxhall badge.\n\nBeneath the round body is the Corsa of the day, with front-wheel drive and struts in front. The 1.6-liter engine has four valves per cylinder and about 105 horsepower. The car is light, so it feels livelier than the number suggests, though it looks faster than it goes.\n\nThe rear seats are for bags or for very patient friends. Nobody minded: people bought a Tigra for its shape." },
    { "vauxhall_vectra_32v6_jp_03",
        "Vauxhall's big family sedan with the biggest engine it came with: a 3.2-liter V6 and front-wheel drive.",
        "The Vectra was the car that British salesmen covered the country in. The second one to carry the name in Britain came out in 2002, larger and stiffer than the car before, and the 3.2-liter V6 sat at the top of the first range.\n\nIt has four valves per cylinder and about 210 horsepower, and all of it goes to the front wheels. On a long straight road the Vectra is quiet and quick. In a tight corner the front tires have two jobs at once, so be gentle with the throttle.\n\nIt is the same car as the Opel Vectra, down to the last bolt apart from the badges." },
    { "vauxhall_vx220_00",
        "A light two-seat roadster that Lotus built for Vauxhall, on the Elise's aluminum chassis. Nothing else with a Vauxhall badge felt like it.",
        "Vauxhall was known for sensible cars, and then in 2000 it sold this. The VX220 has a bonded aluminum tub related to the Lotus Elise's, and Lotus put it together at its plant in Norfolk.\n\nThe 2.2-liter four-cylinder sits behind the seats and makes about 145 horsepower. The car weighs less than 900 kg, so it needs no more. The steering has no power assistance and tells you everything the front wheels feel.\n\nEuropean buyers knew it as the Opel Speedster. It never sold in large numbers, and some buyers could not see past the badge. The ones who drove it did." },
    { "vauxhall_vx220_turbo_00",
        "The VX220 with a 200-horsepower turbo engine. It is light and very quick, and one of the fastest cars Vauxhall had sold.",
        "Take a roadster that weighs little more than 900 kg and give it a 2.0-liter turbocharged engine with about 200 horsepower. That is the VX220 Turbo, which joined the range in 2003.\n\nThe aluminum chassis, the mid-mounted engine and the rear-wheel drive are the same as in the plain car. The power is not. It comes in with the turbo and pushes hard through the middle of the rev range, and 60 mph is gone in about five seconds.\n\nBe smooth with it. The engine sits behind you, and if you lift off in the middle of a fast corner the tail will want to come round. Opel sold the same car as the Speedster Turbo." },
    { "opera_z_04",
        "A Nissan Fairlady Z tuned by Opera Performance, a Japanese shop with close ties to the makers of Gran Turismo. It is aimed at grown-ups, and it is "
        "quieter than a typical tuner car.",
        "The idea here was a Z that a person could drive to work and then take to a circuit. All the interior trim and comforts stayed, and the body was "
        "stiffened to cut down the noise and shake that reach the cabin, as well as to sharpen the car's response.\n\n"
        "The suspension is adjustable, so the owner can set it firm for the track or soften it for the road. The engine was taken apart, balanced and rebuilt "
        "without large changes to the internal parts, which makes it smoother rather than much stronger, and a light titanium muffler replaced the stock one. "
        "The aerodynamic parts were designed by Polyphony Digital, the studio that makes the game.\n\n"
        "It is a concept tuning car, a proposal more than a product. The result is a Z that feels more solid, quieter and more precise than the car it began "
        "as, without losing its everyday manners." },
    { "opera_s2000_04",
        "A Honda S2000 stripped and rebuilt by Opera Performance, with data from Gran Turismo guiding the choices. The result is a roadster that feels like an "
        "oversized go-kart.",
        "The game's makers share a close link with this tuner. They fed tire size, gear ratios and weight into the simulation, ran virtual laps around a track "
        "and then built the combination that worked best. Few cars can claim that their design started in a game.\n\n"
        "The body got a roll cage and a good deal of reinforcement, including places that racing rules do not allow in some classes, so it flexes very little. "
        "The 2.0-liter four-cylinder was rebuilt with new camshafts, individual throttles and a tuned exhaust, and it makes about 50 more horsepower than "
        "before, most of it high in the rev range. The S2000 was already a high-revving engine.\n\n"
        "Then came the weight loss. Carbon fiber replaced the fenders and doors, plastic took the place of glass in the side windows and the windshield, and "
        "the car lost a great deal of weight in total. Honda's roadster was always light and rewarding, and this one makes it more so." },
    { "zonda_c12_00",
        "Horacio Pagani grew up in Argentina, worked on carbon fiber at Lamborghini and then started his own company in Italy. The Zonda was his first car, and "
        "it was named after a hot wind that blows down from the Andes.",
        "Pagani had long admired Juan Manuel Fangio, the Argentine five-time world champion, and his first plan was a car in the champion's honor. It grew into "
        "the Zonda, which was shown at Geneva in 1999. The chassis is a carbon fiber tub with pushrod suspension at the corners in the manner of a racing car. "
        "Pagani was a carbon specialist, and it shows.\n\n"
        "The engine is a Mercedes-AMG 6.0-liter V12 sitting right behind the seats, with about 390 horsepower and a sound that reaches the next county. A "
        "five-speed manual gearbox sends the power to the rear wheels. The car weighs well under 1,400 kg.\n\n"
        "Few were made, and each was built nearly by hand in the small Pagani workshop near Modena. The first Zonda showed that a very small company with the "
        "right engine and the right materials could stand next to Ferrari and Lamborghini." },
    { "zonda_c12s_00",
        "The first answer to a simple question: what if the Zonda had more of everything? The C12 S took the 1999 car and gave it a much larger engine.",
        "Horacio Pagani's company had shown its first car at Geneva in 1999. The S followed in 2000 with a V12 from Mercedes-AMG enlarged to 7.0 liters, an "
        "engine that makes about 550 horsepower and a very large amount of torque.\n\n"
        "Mercedes-AMG again supplied the engine, and from outside the car looks almost the same as the first one. The chassis stayed what it was, a carbon "
        "fiber tub with pushrod suspension, and the body panels are carbon as well. The weight stays low, and a mid-engine rear-drive car with this much power "
        "and light weight does not forgive a clumsy right foot. The driver still shifted gears by hand.\n\n"
        "The C12 S was built in small numbers and sold to collectors who wanted a road car with the manners of a racing car. Pagani was still a very small firm "
        "in those years, and each car was a big event for it." },
    { "zonda_c12s_gmv_02",
        "The Zonda with its V12 grown to 7.3 liters. Same shape, same carbon fiber tub, and more of everything under the rear deck, for buyers who wanted the "
        "last bit.",
        "By 2002 Pagani had been building the C12 S for two years. Mercedes-AMG, who supply and tune the V12, enlarged it again to 7.3 liters, which brought a "
        "little more power than the 7.0 that came before. The engine is still bolted behind the seats and drives the rear wheels through a manual gearbox.\n\n"
        "The body is carbon fiber, and the interior is part spaceship, part Italian leather shop. Pushrod suspension and large brakes make sure the chassis can "
        "keep up. The car stays light for its size, so it needs only a gentle touch of throttle in the middle of a corner. A heavy foot asks the rear tires for "
        "more than they have.\n\n"
        "Pagani built very few of them, each by hand, and the price made it a rare sight even in the richest cities. A buyer could choose nearly any detail of "
        "it, and the workshop would make it." },
    { "zonda_race_00",
        "A racing Zonda. Pagani took his carbon fiber road car and prepared it for endurance racing, and the one that results looks like something from the "
        "Group C era.",
        "Starting from the Zonda C12 S, the engineers trimmed the car to fit GT racing rules. The body was narrowed a little from the road car's wide stance, "
        "the interior was stripped, and the weight came down. There is a diffuser under the tail and aerodynamic parts at both ends, and a sequential six-speed "
        "replaced the road car's manual gearbox.\n\n"
        "Under the long rear deck is the Mercedes-AMG V12, retuned for racing and making more power than in the road car, and big Brembo brakes pull the car "
        "up. The carbon tub of the Zonda does the same job here as it does on the road: it stays stiff and the car stays predictable at speed.\n\n"
        "The racing career was short, and the car never became a front-runner. It drew a lot of attention for its shape alone, long and low like the sports "
        "prototypes of the decade before." },
    { "panoz_esperante_race_98",
        "Daniel Panoz liked the idea of an American sports car with old-school looks and modern engineering. Then he put it on the track against Porsche and "
        "Mercedes.",
        "The Esperante GTR-1 raced in the top GT1 class at Le Mans and in international GT racing from 1997. It looks like a racing car from the 1960s, with a "
        "long hood, a short tail and a set-back cockpit, but the substance is current. The chassis is a carbon fiber tub designed by Reynard, with pushrod "
        "suspension at both ends in the manner of a single-seater.\n\n"
        "The V8 sits at the front. It is a Ford-based 6.0-liter, built by Roush, the NASCAR specialists, and puts out about 600 horsepower. The transmission "
        "sits at the rear, with the gearbox and differential in one unit, so weight is spread well between the axles.\n\n"
        "The car did not win Le Mans, but it showed that a small Georgia company could build a front-engine car that stayed with the best of its day. The open "
        "Panoz prototypes that followed kept the engine in front as well." },
    { "pescarolo_c60_03",
        "Henri Pescarolo won Le Mans four times as a driver, three in a row for Matra in the early 1970s and once more for Porsche in 1984, and then started "
        "his own team. In 2001 he raced a prototype built around a Courage chassis and a Peugeot engine, and then he kept improving it.",
        "Courage, a French constructor, introduced the C60 for the new LMP900 class of 2000. Pescarolo's team took the chassis and fitted a turbocharged "
        "3.2-liter V6 from Peugeot, an engine that Peugeot had designed for its own sports car plans. The car made its debut at Le Mans in 2001.\n\n"
        "Pescarolo enlarged the rear wing to the largest size the rules allowed and asked the designer Andre de Cortanze, who had designed the Peugeot 905, to "
        "restyle the rest of the car. The cars wore the Sony PlayStation logo. Le Mans in those years belonged to Audi's R8, and a French privateer with one "
        "engine supplier and a modest budget had to be clever about everything else.\n\n"
        "In its first season at Le Mans one car retired and the other finished well down the order. A private team up against the factory budgets of Audi and "
        "Bentley needed good answers, and in the following years this car supplied them." },
    { "pescarolo_c60_lmp1_04",
        "The next stage of Pescarolo's story. The team threw out the turbo V6 and put in a naturally aspirated Judd V10, and then it began to catch the factory "
        "Audis.",
        "Henri Pescarolo's small team had raced the Courage C60 chassis for a few seasons with a Peugeot turbocharged V6. For 2004 it switched to a Judd V10, a "
        "high-revving engine that was more responsive. It answers the throttle at once, which helps out of slow corners, where the old turbo engine paused "
        "before it pulled. The PlayStation sponsorship remained, and so did the chassis, which had been refined by Andre de Cortanze.\n\n"
        "At Le Mans in 2004 the Pescarolo cars ran among the leaders for much of the race, keeping pace with the Audi R8s. The best of them finished fourth, "
        "behind three Audis, which was a fine result for a private team of this size. The French rally champion Sebastien Loeb would later drive for the team.\n\n"
        "That a private team could run so close to Audi's factory effort was one of the stories of the race." },
    { "_106_rally_03",
        "A Peugeot 106 with everything taken out. The Rallye is the lightest and simplest of the 106 range and was meant for motorsport, with a price to match.",
        "Peugeot launched the 106 in 1991 as its smallest car, and many versions followed. The Rallye was sold as a base for club racing and rallying, so "
        "equipment is simple, sound deadening is minimal and the car is as light as a 106 gets, about 900 kg. It is lighter than the S16, the hot hatch that "
        "sat above it.\n\n"
        "The 1.6-liter four-cylinder has one overhead camshaft and about 100 horsepower, with close ratios in the five-speed gearbox. It is not a lot, but with "
        "the weight so low the car feels lively and eager. The steering is direct and quick, and in a corner it behaves like a go-kart, with a tail that wants "
        "to step out when you lift off.\n\n"
        "Many club drivers started their rally careers in this car, which is simple and light. It is a car that rewards good habits and shows up bad ones." },
    { "_106_s16_03",
        "The sporty version of Peugeot's smallest car, with a 1.6-liter 16-valve engine and a lively, slightly tail-happy character that shows itself on any "
        "back road.",
        "The 106 appeared in 1991, and the S16 followed the earlier XSi as the one to buy if you wanted a hot hatch with a small price tag. The engine has two "
        "camshafts and four valves per cylinder, and makes about 118 horsepower. It spins to more than 6,000 rpm with a happy sound, and the five-speed gearbox "
        "has short, quick shifts.\n\n"
        "The suspension is simple: struts up front and a trailing-arm axle behind. That is all it needs. This kind of car is known for tucking its nose in "
        "under hard braking and letting the tail slide when the driver lifts, and a skilled driver can use that deliberately. It weighs about a ton.\n\n"
        "It was less raw than the Rallye, and a good deal more of a daily car, but it kept the light, lively behavior that made the 106 famous. Citroen sold a "
        "close cousin as the Saxo VTS, so the same maker offered two versions of this idea." },
    { "_205_t16_85",
        "To go rallying in Group B, Peugeot needed a road car, and the road car had to be built in numbers. The 205 Turbo 16 was the result: a small hatchback "
        "with the engine moved to the middle.",
        "The rules asked for 200 road cars to be built so that a racing version could be approved. Peugeot Talbot Sport, run by Jean Todt, took the 205 body "
        "and changed almost everything beneath it. The rear seat and the front-drive layout were gone. A turbocharged 1.8-liter four-cylinder was set across "
        "the car behind the driver, and four-wheel drive was added.\n\n"
        "On the road it makes about 200 horsepower. It has wide plastic fenders and a cabin that is smaller than it looks, because the engine takes up the "
        "space behind the seats. Double wishbones hang each wheel. It is hard to see the sweet, round 205 in it, but the headlights are the same.\n\n"
        "The road car existed to make the rally car legal, and it did that job. The rally cars won the world championship for Peugeot two years running. The "
        "street version is a rare and prized souvenir of that era." },
    { "_205_t16_rally_85",
        "Group B was the fastest, wildest era of rallying, and for two seasons the little Peugeot 205 Turbo 16 beat everyone in it. It was a small hatchback "
        "only in outline.",
        "Jean Todt ran Peugeot's sports department, and he put designer Andre de Cortanze to work on a car for Group B. The 205's body shell went on top of a "
        "tube frame, with a turbocharged 1.8-liter four-cylinder mounted across the middle behind the driver. Four-wheel drive gave it grip on gravel and snow "
        "that front-drive cars could not match. Each wheel hangs on double wishbones, and the long travel is what lets it fly over crests.\n\n"
        "The first wins came in 1984, and then the car took over. Timo Salonen took the drivers' title in 1985 and Peugeot the makers' title. In 1986 Juha "
        "Kankkunen added another drivers' title, and Peugeot again won the makers'.\n\n"
        "By the end of 1986, after several terrible accidents, Group B was banned. Peugeot's cars had won on ability, but the rules that made them possible had "
        "gone." },
    { "_205_t16_wrc_ev2_86",
        "The Evolution 2 is the last and fiercest of the Turbo 16 line. Group B allowed a maker to build twenty special cars with changes of any kind, and "
        "Peugeot used them to make a wilder car.",
        "The Evo 2 started as the Turbo 16 and added power and lost weight. The turbocharged four-cylinder, still about 1.8 liters, was pushed well past 400 "
        "horsepower, and the body was lightened and fitted with huge wings at the front and rear that press the car into the ground. Four-wheel drive and "
        "double wishbones at every corner are the same, but nearly everything else was adjusted. Inside there is a roll cage, a pair of racing seats and not "
        "much else, because every kilogram counts.\n\n"
        "It was staggeringly quick on any surface, and it was also a handful, with big power arriving in sharp bursts and very little room for a mistake.\n\n"
        "The Evo 2 raced in 1985 and 1986, the years of Peugeot's two titles. Then the class was banned, and a car built to those rules had nowhere left to go." },
    { "_206_rc_03",
        "The 206 RC is the hottest standard 206, with a high-revving 2.0-liter engine and a chassis tuned for people who like to drive. Europeans knew a "
        "similar car as the 206 GTi 180.",
        "Peugeot's 206 came out in 1998 as the replacement for the 205, which had been one of the best-selling small cars in Europe. The family included a "
        "3-door hatchback, a coupe-cabriolet and a wagon. The RC was added in 2003 as the top of the hatchback range, and it is the quick one. A small car with "
        "a loud voice.\n\n"
        "It takes the 2.0-liter four-cylinder from the S16 and tunes it up to about 175 horsepower, which it makes at a loud 7,000 rpm or close to it. The "
        "gearbox has six speeds. The chassis is stiffened and the car sits on 17-inch wheels with low-profile tires, 205/40 on every corner, and its small size "
        "makes it light on its feet.\n\n"
        "It is quick, sharp and a little rough, and it was well liked as a hot hatch. The 205 GTi had set the standard for small fast Peugeots, and this car "
        "carried that line forward." },
    { "_206_wrc_99 _206_wrc_exxon_99",
        "After twelve years away, Peugeot returned to the World Rally Championship in 1999 with its small 206, and made the rulebook work for it. Peugeot had "
        "last run a works team in 1986, when Group B ended.",
        "The rules required a car that was four meters long, but the 206 was shorter than that. Peugeot solved it by building a road version with longer "
        "bumpers. The rally car itself is a very different thing, with a turbocharged 2.0-liter four-cylinder of about 300 horsepower and four-wheel drive. "
        "Because it is so short, it twists quickly in tight sections and feels well balanced.\n\n"
        "It was not an easy car to develop and took time to settle down, but the 206 WRC came good fast. Marcus Gronholm won the drivers' title in 2000 and "
        "again in 2002, and Peugeot took the makers' title for three years in a row, from 2000 to 2002.\n\n"
        "Two paint schemes of the car exist in the game. Underneath they are the same, and both serve as a reminder that a small hatchback made for a school "
        "run can be used to win championships." },
    { "_206_s16_99",
        "The 206 appeared in 1998 as the replacement for the 205. The S16 is the sporty one, with a 2.0-liter engine and the stiffer suspension that goes with "
        "it.",
        "It looks like a normal 206 with a few small changes. The fenders are a little wider, to make room for bigger tires, and that is all the show there is. "
        "Underneath is a 2.0-liter four-cylinder with four valves per cylinder, about 135 horsepower.\n\n"
        "Like other 206s it has struts in front and trailing arms with torsion bars behind. Peugeot tuned the chassis for sporting driving and gave the S16 "
        "firm springs, and it behaves in a way that does not suit its soft looks. At about 1,100 kg, there is little for the engine to haul around. It turns in "
        "eagerly, tucks into corners and goes where you point it. The ride is firm but not harsh, and it is a very good road car.\n\n"
        "The 206 became one of Peugeot's best sellers, and the S16 was the version that took the car out of the supermarket car park and onto a mountain road." },
    { "_206cc_20_01",
        "Peugeot's 206 CC is a convertible and a coupe at the same time. The roof is a metal hardtop that folds into the trunk at the touch of a button.",
        "Peugeot introduced it in 2000, two years after the 206 hatchback, and it is the small car for people who want sun and some security. The roof has two "
        "panels and a mechanism that lets them fold and slide under the rear deck. In a few seconds the car changes from a closed coupe to an open roadster. A "
        "fabric roof cannot match this, because there is nothing to vandalize.\n\n"
        "Folding the roof costs trunk space. With the roof in place there is room for some luggage, but once it is down, there is hardly any left. The seats "
        "are for four, though the back ones suit only small people.\n\n"
        "The 2.0-liter four-cylinder, about 135 horsepower, is the engine from the S16, and it gives the open car some energy to match the view. It is a car "
        "built for pleasure on a fine day, and it does the job well." },
    { "_307_xsi_04",
        "The 307 replaced the 306 in 2001 and was a big step up in size and quality. It was a larger car, aimed at the Golf and the Astra, and the XSi is the "
        "sporty version.",
        "Peugeot designed the 307 as a roomy five-door hatchback and made it taller and wider than the car before it. The upright body gives a lot of space "
        "inside, and the high seating position makes the view good. The 307 was voted European Car of the Year for 2002.\n\n"
        "The XSi uses a 2.0-liter four-cylinder with about 135 horsepower, a five-speed manual or a four-speed automatic, and a sport-minded chassis. Like its "
        "rivals, it drives the front wheels. It is not as sharp as the little 206, because the car is simply bigger and heavier. But it is easy and relaxed to "
        "drive, and its handling is predictable.\n\n"
        "It is a good example of a family car that is also pleasant to drive. The 307 spread across Europe in many shapes, including a wagon and the "
        "coupe-cabriolet, while the XSi remained the one for sporty owners." },
    { "_406_coupe_30_98",
        "Peugeot has trusted the Italian studio Pininfarina to design its cars since the 1950s. For the 406 Coupe, the V6 gives it the muscle that the shape "
        "suggests.",
        "The coupe appeared in the late 1990s, after the 406 sedan. It shares the sedan's floor and its front-drive layout, but the body is entirely new, long "
        "and low with a gentle curve to the roofline. Pininfarina also built it, at its own factory near Turin.\n\n"
        "Under the hood is a 3.0-liter V6, with about 190 horsepower. A manual or a four-speed automatic was offered, and the car is relaxed at high speed and "
        "quiet inside. The doors are long, so rear passengers climb in past a tilting front seat. The cabin has good leather and enough room for two adults "
        "behind the front seats, with a trunk that holds the luggage for a weekend trip.\n\n"
        "The 406 Coupe is a grand tourer in the French tradition. It is not meant for racing, but it is happy covering a thousand kilometers in a day, and it "
        "looks as good at the end as at the start." },
    { "_905b_evo1_exxon_92 _905b_evo1_92",
        "Peugeot's 905 was a Group C car built to win Le Mans and the sports car championship, and it won Le Mans in 1992 and again in 1993, with a carbon "
        "fiber body and a V10 behind the driver.",
        "Peugeot came to circuit racing after its wins in the Paris-Dakar rally, and Peugeot Talbot Sport, the team behind the 205 Turbo 16, ran the project. "
        "The 905 was designed by Andre de Cortanze and first raced in 1990. It has a carbon fiber monocoque, a 3.5-liter V10 and a weight of about 750 kg. "
        "Turbochargers were banned from 1991, so the engine is naturally aspirated, in the way of the engines then used in Formula 1.\n\n"
        "For 1992 the Evo 1 Bis arrived, and it won races and the world championship, including Le Mans, where Derek Warwick, Yannick Dalmas and Mark Blundell, "
        "all with Formula 1 experience, took first place.\n\n"
        "The world series ended after that season, but the team came back for Le Mans in 1993 and finished first, second and third. Few cars have left the "
        "stage in better form." },
    { "cuda_440_6_71",
        "The 'Cuda was Plymouth's quick version of the Barracuda, and in 1971 it was one of the last of the big-engine muscle cars. The Six Pack means three "
        "carburetors, and they sit on top of a 440.",
        "The Barracuda started in 1964 as a sporty version of the compact Valiant. For 1970 Plymouth redesigned it on a new body that it shared with the Dodge "
        "Challenger, wider and lower. The 1971 car got a new face with four headlights and gills on the front fenders. 'Cuda is short for Barracuda.\n\n"
        "The 440 V8 with three two-barrel carburetors was rated at nearly 400 horsepower, and a four-speed manual was on the list. Few cars could stay with it "
        "from a stoplight, and it tolerates corners only with respect.\n\n"
        "Within a few years this kind of car was gone. Rising insurance costs and new emission rules killed the big engines, and the Six Pack engine was gone "
        "after 1971. The Six Pack 'Cuda was built in small numbers, and it is now among the most valued muscle cars of all. It was Detroit at its loudest." },
    { "roadrunner_superbird_70",
        "Plymouth built the Super Bird because Dodge had built the Charger Daytona, and the two companies were chasing the same stock car titles. It is a Road "
        "Runner with a nose cone and a wing the size of a door.",
        "NASCAR required a road version of any race car, and the number of cars needed for approval was large, so Plymouth built them by the thousand. The long "
        "pointed nose cone cuts the air at speed, and the tall rear wing sits high on struts so it can work in clean air above the roof. It also sits higher "
        "than the trunk lid, so the lid can still open.\n\n"
        "The body underneath is the plain Road Runner, a mid-size coupe. The engine options began with a 440 V8 and went up to the 426 Hemi, which was not "
        "cheap and was ordered by few. The Hemi car is a large car with huge power, and it does not corner like a modern sports car.\n\n"
        "Richard Petty returned to Plymouth for 1970 and drove one on the big ovals. The car ran for one season, and then NASCAR changed its rules and the "
        "wings were gone. Many sat unsold in showrooms for a while. Now collectors fight over them." },
    { "pontiac_gto_57_coupe_04",
        "For years the GTO name was only a memory. In 2004 Pontiac revived it on a car made by Holden, the Australian arm of General Motors. It has a V8 up "
        "front and drives the rear wheels.",
        "The car is the Holden Monaro, a rear-drive coupe from Australia. American GM had few rear-drive coupes left after the Camaro and Firebird ended, and "
        "an executive, Bob Lutz, saw that the Monaro could become a Pontiac with a new nose and a few changes. It was shipped across the Pacific from Holden's "
        "plant near Adelaide.\n\n"
        "The engine is the 5.7-liter LS1 V8, with about 350 horsepower, an aluminum-block engine with pushrods, the same family that powered the Corvette of "
        "the day. A six-speed manual gearbox sends it to the rear wheels, and an independent rear suspension helps it find grip. The quarter mile is over in "
        "under 14 seconds.\n\n"
        "The look is plain, without the swagger of the old GTO, and many buyers felt that was the car's problem. But what it does is real: it is fast, calm, "
        "easy to drive and genuinely rewarding on an empty road. In the American market, where few cars like it were left, that mattered." },
    { "solstice_dmv_02",
        "The Solstice was shown by Pontiac in 2002 as a concept for a small, affordable rear-drive roadster, and it was enough to make people wish it would be "
        "built.",
        "General Motors developed a new platform for a family of rear-drive cars, and the Solstice was its first public showing. The idea was a small "
        "two-seater, light and lively, with a short tail and a long hood. This is the coupe version of the concept, with a fixed roof instead of a folding soft "
        "top.\n\n"
        "The concept had a supercharged 2.2-liter four-cylinder Ecotec engine, and the gearbox was a six-speed manual of the kind used in the Corvette. It had "
        "double wishbones at every corner, big ventilated disc brakes and wheels that were huge for a car of this size, 19 inches in front and 20 at the back.\n\n"
        "It is a concept, not a car you could buy, and the figures belong to the show car. The public response was strong enough that GM started to plan a "
        "production version, with a smaller engine and smaller wheels, and the look carried over almost unchanged." },
    { "sunfire_gxp_02",
        "The Sunfire was Pontiac's small, cheap coupe, and the GXP is a show car that asks what would happen if you made it fast. A concept, never a showroom "
        "car.",
        "The standard Sunfire was a compact two-door sold for a low price, based on GM's small J-car platform, and powered by a 2.2-liter four-cylinder engine. "
        "It was a basic commuter in a sportier body. The GXP concept takes the same shape and gives it a hard edge: a black finish, big wheels and a stiffer "
        "stance.\n\n"
        "The engine is a 2.0-liter Ecotec four-cylinder with a supercharger, and the output is about 180 horsepower, much more than a stock Sunfire. The "
        "suspension was lowered and tuned to be more controllable at the limit, with big discs behind 17-inch wheels, and sticky performance tires. Inside are "
        "suede cloth and pearl leather seats.\n\n"
        "It was a concept, so no one could order one. The supercharged Ecotec engine had a future, though, and GM used it later in other small performance "
        "cars." },
    { "pontiac_gto_389_348_64",
        "Pontiac's GTO started as a trick. General Motors had a rule that its mid-size cars could not have engines bigger than 330 cubic inches. A group of "
        "Pontiac engineers found a way around it.",
        "John DeLorean, Pete Estes and Bill Collins took the Tempest Le Mans, a modest mid-size coupe, and offered the GTO as an option package. For that, the "
        "buyer got the 389 cubic inch V8, a heavy-duty suspension and a floor shifter. The rule said nothing about options. The name came from Ferrari's 250 "
        "GTO, and stands for Gran Turismo Omologato.\n\n"
        "The 389 made 325 horsepower in standard form, and a version with three two-barrel carburetors, called Tri-Power, made more. A big engine in a light, "
        "mid-size body was a combination that other makers copied, and the result is often called the first true muscle car.\n\n"
        "Pontiac expected to sell about 5,000 in the first year and sold many times that, well over 30,000. By 1966 the GTO was a model in its own right, and "
        "the muscle car era had begun." },
    { "pontiac_vibe_gt_03",
        "The Vibe GT is a small wagon with a surprise in the engine bay. It is built in California on Toyota's mechanical basis and sold as a Pontiac.",
        "General Motors and Toyota ran a joint factory in Fremont, California, called NUMMI, and the Vibe and the Toyota Matrix were two cars built on the same "
        "line from the same parts. The Vibe wears a Pontiac badge and differently shaped bumpers. In Japan it was sold as the Toyota Voltz.\n\n"
        "The GT is the quick one. Instead of the plain 1.8-liter engine from the Corolla, it carries the high-revving 1.8 from the Celica GT-S, with variable "
        "valve lift and about 180 horsepower. A six-speed manual comes with it, along with firmer suspension. The engine revs close to 8,000 rpm, and it goes "
        "best when kept loud.\n\n"
        "The body is a small, tall five-door with a flat load floor and plenty of headroom. It is a family wagon that does its normal job and can make a "
        "late-night run to the mountains a lot more fun than expected." },
    { "spirra_46_v8_04",
        "The Spirra is a sports car from South Korea, a country better known then for sedans and small cars. A small company, Proto Motors, showed it at the "
        "Seoul show in 2002.",
        "Proto Motors was a research firm founded in 1997 that built electric vehicles and stretch limousines for major Korean makers. The Spirra was its "
        "showpiece: a mid-engine coupe on an aluminum space frame with carbon fiber in the structure, and gull-wing doors that open toward the front. The "
        "company later changed its name to Oullim Motors.\n\n"
        "The idea was an engine bay big enough for several choices, from a turbocharged four-cylinder to a V6 and, at the top, a V8 of 4.6 liters. The V8 "
        "version had around 320 horsepower and a six-speed manual gearbox, enough to hold its own against the sports cars of Japan and Europe at that time.\n\n"
        "The car is only about 46 inches tall. It is a prototype, rare by definition. Treat it as a proof that Korea had ambitions beyond the commuter car, and "
        "as a good looking one." },
    { "_3400s_00",
        "Ruf is not a tuner, at least not by German law: it is a registered car maker that happens to build its cars from Porsche parts. The 3400S takes the "
        "Boxster and gives it an engine from the 911.",
        "Alois Ruf runs the family business in Pfaffenhausen, a village in Bavaria. His father began in the 1930s as a garage owner, and Alois started tuning "
        "Porsches in the 1970s. Since 1981 Ruf has been recognized in Germany as a car maker, with its own identification numbers on its cars.\n\n"
        "The Boxster of 2000 had a flat-six of 2.7 liters, and Ruf replaced it with the 3.4-liter engine of the 911, tuned by its own experts. The result is "
        "306 horsepower at 6,800 rpm, from a high compression ratio and a free-flowing exhaust. The brakes have four-piston calipers at the front, and the "
        "wheels are 18 inches, with wide Pirelli tires at the back.\n\n"
        "Ruf's body parts were light touches: a new front spoiler, side skirts, and mirrors with better airflow. It is the kind of car that looks like a "
        "Boxster but goes much faster than one, with its engine behind the seats, just as in the car it came from." },
    { "btr_86",
        "The BTR is the car that put Ruf on the world's map in the 1980s. It looks almost like a Porsche 911 Turbo of the time. It goes a good deal faster.",
        "Alois Ruf took the 911 Turbo of the early 1980s and rebuilt the engine with larger displacement, new turbochargers and revised fuel and ignition. "
        "Early cars had a smaller engine. Later ones had a 3.4-liter flat-six, and made about 370 horsepower, well above the factory Turbo's figure. The "
        "gearbox came from Porsche and was strengthened, and the brakes, suspension and tires were improved to match.\n\n"
        "Outwardly it is a Porsche with Ruf badges and a different front bumper, a plain car for a driver who preferred not to be noticed. In a high-speed test "
        "run by an American magazine in the mid-1980s a BTR reached about 180 mph, which made it one of the fastest road cars in the world.\n\n"
        "The BTR was built through most of the 1980s. It made Ruf a name among people who knew Porsches, and the company's cars were a guide to what a Turbo "
        "might become." },
    { "ctr_87",
        "The CTR was nicknamed the Yellowbird, after the color of the first car. It is one of the most famous Porsche-based cars ever built, and it won a "
        "famous top-speed test.",
        "Ruf started with a 911 of the 1980s and changed nearly everything. The 3.4-liter flat-six has twin turbochargers and intercoolers and about 465 "
        "horsepower. The doors, fenders and lid were made of aluminum, so the car weighs only about 1,150 kg. Suspension, brakes and wheels were upgraded to "
        "match, with ventilated discs and wide tires.\n\n"
        "In 1987 a car magazine invited the world's fastest cars to a test on a high-speed track in Germany. The CTR won, at about 211 mph, ahead of Porsche's "
        "own 959. That ended a lot of discussion. It was the fastest car anyone had tested, and it came from a small shop in a Bavarian village.\n\n"
        "The Yellowbird has become a favorite of collectors and of video game players. Ruf made only about thirty of them. It is an old, simple car and it "
        "feels like it: no electronic aids, a turbo that arrives all at once and a driver who has to pay attention." },
    { "ctr2_96",
        "How do you follow a legend? Alois Ruf's answer was to take the newest 911, the 993, and push it much further than he had pushed the Yellowbird.",
        "The CTR2 starts as a 993 and ends up with a lot of lightweight parts. Many of the body panels are carbon fiber or Kevlar, a roll cage is built into "
        "the structure rather than bolted in, and the wide body of the Turbo was available if a customer wanted it. Inside, the car is all business.\n\n"
        "The 3.6-liter flat-six gets a pair of large KKK turbochargers and makes over 500 horsepower. That goes through Porsche's six-speed manual gearbox, and "
        "the standard drive is to the rear wheels alone, with four-wheel-drive systems on the option list. Ruf also offered an electronic clutch and carbon "
        "brakes.\n\n"
        "There was a Sport version for the street, and a racing car of the same name with an engine tuned past 530 horsepower. Ruf kept the numbers small. The "
        "CTR2 does what its ancestor did, but with the grip and the refinement of a more modern chassis." },
    { "r_gt_00",
        "Ruf's RGT is a 911 turned into something harder. It started life with the 996 generation, the first water-cooled 911, and a lot of work was done to "
        "it.",
        "Ruf wanted a car with the sharpness of a GT car and the ease of a road car. The engine is the 3.6-liter flat-six, with a new camshaft, a free-flowing "
        "exhaust and changes to the engine management, and it makes about 380 horsepower. The six-speed gearbox sends everything to the rear wheels, and the "
        "engine hangs behind the rear axle, as in every 911.\n\n"
        "The brakes are big, six-piston calipers biting 370 mm discs at the front. The wheels are of Ruf's own design, with wide tires, and the suspension was "
        "reworked for sporting use. There are new spoilers, side skirts and mirrors, and some owners ordered an integrated roll cage and sports seats.\n\n"
        "The company claimed 62 mph in about 4.6 seconds and a top speed of around 190 mph. It is a Ruf for people who prefer a naturally aspirated flat-six." },
    { "_5_maxi_turbo_rally_85",
        "Renault wanted to win rallies, and it used its tiny hatchback to try. This is the final development of that idea, built for Group B, with the engine "
        "behind the driver and a turbocharger on top.",
        "The Renault 5 Turbo was a mid-engine version of the economy hatchback. The Maxi went further. The 1.4-liter engine was enlarged to 1.5 liters and "
        "tuned to produce more than 300 horsepower, so much that the car needed wide fiberglass fenders and a huge rear wing. Doors, roof and hatch were made "
        "of lightweight material. Double wishbones hold each wheel.\n\n"
        "The car drove only the rear wheels, which suits a tarmac rally and is a handicap on gravel, so it ran mainly in events on paved roads, such as Monte "
        "Carlo and Corsica. Jean Ragnotti was the famous Renault driver of those days, a man who made the cars dance sideways on narrow French roads.\n\n"
        "Group B was banned after 1986, and the 5 Maxi Turbo was among the last of its kind. It looks like a shopping car that got angry, and it behaves like "
        "one too." },
    { "_5_turbo_80",
        "The Renault 5 was a small, friendly hatchback. Renault's rally team took the shell, threw out the front-drive layout and put the engine in the middle. "
        "The 5 Turbo, a road car made so that a rally car could race, was the result.",
        "The shape is from the standard 5, but Marcello Gandini of Bertone drew the wide fenders, the big air intakes behind the doors and the rear spoiler. "
        "The engine is a 1.4-liter four-cylinder with a turbocharger, mounted behind the seats and driving the rear wheels. It makes about 160 horsepower in a "
        "car of less than a ton.\n\n"
        "The car was assembled at the Alpine factory in Dieppe, partly by hand, and the doors and roof were made of aluminum to save weight. On the road it is "
        "quick, noisy and demanding. The engine behind your ears makes sure you always know it is there, and the steering is light and quick.\n\n"
        "Top speed is around 125 mph, and it gets there with real drama. Jean Ragnotti took the rally version to victory at Monte Carlo in 1981, and the road "
        "car became one of the great pocket rockets of its time." },
    { "avantime_30_v6_bvm6_02",
        "Renault's Avantime looks like a van and has two doors. Renault called it a coupe, and the car makes people think about what that word means.",
        "The shape came from Patrick Le Quement, Renault's design chief, who liked experiments. The car is based on the Espace and was built by Matra, the "
        "French firm that also built the Espace, at its plant in Romorantin. The two doors are very long and hinged in a way that lets them open wide, and the "
        "side windows can all be lowered with no pillar in the middle. A big glass roof lets the daylight in.\n\n"
        "Renault put in a 3.0-liter V6 with about 207 horsepower, and the six-speed manual gearbox is the one to choose, because the car is heavy and the "
        "engine has torque to spare. The ride is soft and the cabin is quiet, and the rear seats are the best view in the house.\n\n"
        "Buyers were not sure what to make of it, and sales were low. A car so unusual rarely finds a crowd. But it is entirely itself, and no other maker "
        "would have built it." },
    { "megane_20_16v_02",
        "The second Megane arrived in 2002, and everybody noticed the back. The rear window was cut off in a vertical line, a bold step, and the car became "
        "Renault's way of showing what it could do in the middle of the market.",
        "Patrick Le Quement's design team shaped it. It also won European Car of the Year for 2003 and scored five stars in a safety crash test, a first for a "
        "car of its size. It sat on a new platform developed with Nissan, and Renault had high hopes for it, since the first Megane was a hard act to follow.\n\n"
        "This is the 2.0-liter 16-valve version, with about 130 horsepower. That is enough for a car of this weight, about 1,200 kg, and it makes the Megane "
        "quick enough in traffic and relaxed on the highway. The ride is calm, and the car feels stable at speed. Like most of its class it drives the front "
        "wheels.\n\n"
        "Renault offered the Megane in many bodies, from a three-door hatchback to a wagon, a coupe-cabriolet and the Scenic people carrier. For drivers who "
        "wanted more, there was a hot version called the Renault Sport." },
    { "megane_20_ide_00",
        "The Megane Coupe was a rare thing in Renault's range: a two-door built for style, yet just as useful as the five-door hatchback it came from.",
        "The first Megane arrived in 1995 and replaced the Renault 19. Renault soon offered it in several shapes, including a coupe with a long, sloping roof "
        "and a big hatch at the back. With the rear seats folded it takes a surprising amount of luggage, and the tailgate is wide. It is a sports coupe with "
        "the habits of a hatchback.\n\n"
        "The 2.0-liter four-cylinder produces about 140 horsepower, and it moves the car up to highway speed without fuss. Renault's chassis engineers knew how "
        "to make a front-drive car turn in sharply, and the Megane has that, with its four-cylinder engine across the nose. It will understeer if you push, but "
        "never wildly, and it recovers gently.\n\n"
        "Renault updated the car in 2000 and added a more upmarket version. The coupe shares its floor and its mechanical parts with the five-door hatchback." },
    { "xa_15s_2wd_03",
        "Scion launched in 2003 with a small hatchback built for young buyers. The xA is a Japanese design with a tall roof and a very short nose, light and "
        "cheap to run.",
        "Toyota started Scion in California in 2003 to sell cheap, small cars to people in their twenties, a group that rarely walked into a Toyota showroom. "
        "It chose two cars that already existed in Japan. The xA was the Ist there, a tall five-door hatchback with a short nose and round, friendly lights.\n\n"
        "The recipe is simple. A 1.5-liter four-cylinder with variable valve timing sits up front and drives the front wheels through a five-speed manual or a "
        "four-speed automatic. It makes a little over 100 horsepower, which is plenty for a car of about 2,300 pounds. The roofline is high, so four adults sit "
        "upright and the trunk takes real luggage.\n\n"
        "Scion sold it with one price on the sticker and no haggling, and with a long list of dealer-fitted accessories for owners who wanted to make it their "
        "own. It is a commuter car, and a good one. In the game it is a cheap way into the garage, and it feels quicker than its numbers because it is so "
        "light." },
    { "xb_15z_x_2wd_03",
        "The first Scion xB is a tall, square box on wheels, imported from Japan in 2003. It is cheap, light and roomier inside than its size suggests.",
        "Japanese buyers had been enjoying this car since 2000 as the Toyota bB, a boxy little wagon. Toyota wondered whether young Americans would take to the "
        "same idea, and in 2003 it brought the car over as the first xB, one of the two launch models of the new Scion brand.\n\n"
        "Under the flat hood is a 1.5-liter four-cylinder with about 108 horsepower, driving the front wheels through a five-speed manual or a four-speed "
        "automatic. That is not much, but the box weighs only a bit over 2,300 pounds. The straight walls and upright seats give more room for people and cargo "
        "than many cars a size larger.\n\n"
        "Americans bought far more than Toyota expected. The xB found fans among students and customizers, who covered it in wheels, stickers and speakers. It "
        "looks plain in photographs and a good deal friendlier in traffic. The upright shape also makes it a car that feels tall in the game and takes corners "
        "with care." },
    { "sileighty_xx",
        "A Nissan 180SX wearing the front end of a Silvia. The Sileighty started as a parts swap among Japanese owners and became a car with its own name.",
        "Nissan built two coupes on the same S13 floorpan in the late 1980s. The Silvia had a flat, wedge-shaped nose with fixed headlights. The 180SX was a "
        "hatchback with pop-up lamps and a wide rear window. Owners then began bolting the Silvia's nose onto the 180SX body, and the mix got a name that "
        "joined the two names, Sileighty.\n\n"
        "It is a conversion, not a factory model, so the details depend on the car. The base is a rear-drive, front-engine coupe with a turbocharged "
        "four-cylinder, a light body and a tail that comes around quickly when asked. That recipe made the S13 family the favorite of Japanese drifters. A "
        "modest car at the start, it takes a lot of power without complaint.\n\n"
        "The Sileighty is also one of those cars that look right only to the people who know why. Fans of the 180SX like the hatchback's practicality and the "
        "tuning parts that still fit it. This one in the game is the finished, tidy kind of the idea, and it is a fine drift car out of the box." },
    { "trueno_gt_apex_shigeno_00",
        "The AE86 Trueno was a modest coupe until a comic made it a star. This edition is named for Shuichi Shigeno, the artist who drew that comic and its "
        "hero car.",
        "The Sprinter Trueno of 1983 was a small Toyota coupe with a tuned twin-cam engine, and its twin with fixed headlights was the Corolla Levin. Both sat "
        "at the sporty end of a plain family line. The engine was the 4A-GE, a 1.6-liter four with four valves per cylinder and about 130 horsepower, driving "
        "the rear wheels. The suspension was simple and the car weighed barely a ton.\n\n"
        "None of that was glamorous, and by the 1990s used examples were cheap and plentiful. Then Shuichi Shigeno wrote and drew Initial D, a comic about a "
        "tofu delivery boy who beats faster cars on mountain passes in a white and black Trueno. Readers wanted to find one, and the price of a tired AE86 "
        "started to climb.\n\n"
        "The car is light and nimble, and its engine likes revs. Sideways at a steady pace, it teaches you how a rear-drive car behaves, which is a large part "
        "of why drivers love it. This edition honors the man behind the comic and wears the paint that his readers know. It does not pretend to be a supercar. "
        "It is a very good small one." },
    { "saleen_s7_02",
        "Steve Saleen spent years improving Mustangs. The S7 was his first car built from scratch, a mid-engined American supercar with a seven-liter V8.",
        "Saleen showed it in 2000 as an American answer to the Ferraris and Lamborghinis of the day. The body is carbon fiber over a center section of aluminum "
        "honeycomb, with steel-tube frames at the front and rear, and double wishbones at each corner and Brembo brakes. It is low and wide, and the long tail "
        "has a sharp edge that works with an undertray to press the car down at speed.\n\n"
        "The engine is a seven-liter V8 built of aluminum, a Ford-based design with pushrods and two valves per cylinder. Saleen made it for this car and it "
        "gives about 550 horsepower. The whole car weighs under 3,000 pounds. Quoted times to 60 mph are in the low three seconds, and top speed is over 200 "
        "mph. Pushrods may look old fashioned, but the engine is compact and has torque everywhere.\n\n"
        "A racing version, the S7R, followed and ran in sports car endurance races in America and Europe. The road car is far from quiet. It is also hand built "
        "in small numbers in California, and a buyer got a seat fitted to his own measurements." },
    { "sauber_mercedes_c9_89",
        "Mercedes had stayed out of sports car racing since 1955. In 1989 its silver Sauber C9, with a twin-turbo V8, won Le Mans with a one-two finish and "
        "took the team title.",
        "Mercedes had left racing in 1955 after the Le Mans disaster. In the 1980s it began supplying engines to the Swiss firm of Peter Sauber, and by 1988 it "
        "backed the team openly. The C9 was a Group C prototype, a closed car with a low nose and flat floor that used airflow under the body to stay glued to "
        "the road. For 1989 the cars were painted silver again, to recall the Silver Arrows of the 1930s and 1950s.\n\n"
        "Behind the driver sits a 5.0-liter V8 with two turbochargers, built by Mercedes. For 1989 the heads were revised for four valves a cylinder, and in "
        "race trim it made more than 700 horsepower. Group C rules limited the fuel each car could use, so the drivers had to ride the throttle with care. The "
        "monocoque was light and rigid, and the car was fast and stable on long straights.\n\n"
        "At Le Mans in 1989, Sauber-Mercedes finished first and second, the marque's first win there since 1952. The team also took the season's team title. "
        "The silver cars with the three-pointed star on the nose were easy to spot from the grandstand." },
    { "ibiza_cupra_r_04",
        "Seat is the Spanish arm of the Volkswagen group. The Cupra is its small Ibiza hatchback with a turbo engine and a firm attitude, built to be quick and "
        "not much else.",
        "Seat is part of Volkswagen, but its cars have a character of their own, and its fast models carry the name Cupra, short for Cup Racing. The Ibiza of "
        "2002 was a new car with a sharp-edged body and a rear end that slopes up like a diffuser. The Cupra sits at the top of the range as a small, "
        "three-door hatchback for people who want performance without paying for a large car.\n\n"
        "The engine is a 1.8-liter four-cylinder with a turbocharger and five valves for each cylinder, producing 180 horsepower. That is about 100 horsepower "
        "for every liter, a figure that few small cars reached then. The car is front-drive, with stability and traction control, and its low-profile 17-inch "
        "tires fill the arches.\n\n"
        "On a twisty road it has plenty of grip and a gearbox that likes to be used. It is cramped, loud and firm, with a ride that you notice every time. For "
        "many, that firmness is the point. It reaches around 140 mph, which is brisk for a small car, and it reaches 60 mph in under eight seconds." },
    { "series1_sc_03",
        "For decades Carroll Shelby's company mostly looked after old Cobras. The Series 1 was a fresh start, an aluminum roadster with a supercharged V8.",
        "Shelby is known for the Cobra of the 1960s, but later his company mostly serviced old cars and sold parts for them. In the late 1990s he built a new "
        "roadster, shown in 1998 and designed from the ground up. It looks like a classic, with a long hood and short tail, but there is nothing retro "
        "underneath. The frame is aluminum, partly tubes and partly bonded honeycomb panels, the sort of structure used in prototype racers.\n\n"
        "The engine is a 4.0-liter V8 with four valves per cylinder, taken from the Oldsmobile Aurora, and it drives the rear wheels. The first cars made 320 "
        "horsepower. In the supercharged version the same engine makes well over 400, which is a lot for a roadster this light and brings 0 to 60 mph times of "
        "about four seconds.\n\n"
        "Shelby wanted a car made in America by hand, and the Series 1 was built in small numbers in Nevada. It is expensive, simple and loud. Few were sold, "
        "but those who bought one got a car from the man who made the Cobra." },
    { "spoon_civic_00",
        "A Civic Type R prepared for Japan's N1 endurance races by Spoon, the Honda tuner. The brief was a car that is quick and stays quick for many hours.",
        "Spoon Sports grew up in Tokyo around Honda's small cars. It had been tuning EK Civics since 1995, and when the Civic Type R arrived in 1997 it went "
        "straight to the racetrack. The N1 series ran lightly modified production cars, so the contest was won with careful work rather than by a big budget.\n\n"
        "The Type R starts with a 1.6-liter VTEC four that was already the sharpest of its kind, and Spoon refined it inside and out. Rules limited what could "
        "be changed, so the team lightened what it could, moved weight toward the middle of the car and chose exhaust parts for strength and low mass. Spoon "
        "claims that balance matters more than peak power, since extra power strains the transmission and wears out tires.\n\n"
        "The result is a front-drive hatchback under 900 kg that rewards a driver who brakes late and keeps the car straight. Many of the ideas tested on this "
        "car later went into the parts Spoon sold to street owners, which is why its name is on so many Hondas that never saw a race." },
    { "spoon_fit_03",
        "A Honda Fit turned into an endurance racer by Spoon. It is a small family hatchback that spent its weekends in a roll cage, wearing blue and yellow.",
        "Honda launched the Fit in Japan in 2001 as a small, tall five-door with a roomy cabin and a lively engine. It was sold mostly to people who wanted a "
        "sensible car. Spoon looked at the same car and saw a light, stiff shell that could be made to race for a long time without breaking. Spoon prepared it "
        "for N1 endurance rules, which allow only limited changes.\n\n"
        "The work is in the details. The engine was taken apart and balanced, and parts such as the pistons, fuel injectors and combustion chambers were "
        "matched to each other so that no cylinder worked harder than another. A roll cage was added and the body was stiffened by gluing seams. Seats, wiring "
        "and exhaust were replaced with lighter versions, and a quick-fill fuel port went into the tailgate.\n\n"
        "It was built to survive, and it did. This Fit ran in many long races, and its blue and yellow colors became familiar to endurance fans. Spoon says it "
        "was made tough enough for a 24-hour race." },
    { "spoon_integra_r_99",
        "The Integra Type R was already one of the sharpest front-drive cars in the world. Spoon made it sturdier and more usable without taking away its edge.",
        "Honda's DC2 Integra Type R came out in 1995 with a 1.8-liter VTEC engine that revved past 8,000 rpm, a limited-slip differential and a stiffened body. "
        "It was a road car with a track car's manners. Spoon spent years with the Integra and used that knowledge for a car that could do commuting, mountain "
        "roads and circuit days, all in the same week.\n\n"
        "The changes are careful. The engine gets better cooling and a baffle to keep oil from sloshing away from the pickup in hard corners, plus a new "
        "exhaust. The springs are stiffer but the dampers are set to move easily, so the tires stay on the road over bumps. Aluminum four-piston brake calipers "
        "go on the front, braces tie the front end together, and bushings are firmer.\n\n"
        "Spoon aimed to make the grip easy to read, even for an average driver. The idea was that a faster car should also be a kinder one. It is firm, it is "
        "loud, and it is still something you could drive to dinner." },
    { "spoon_s2000_race_00",
        "The S2000 was Honda's roadster with a 9,000 rpm engine. Spoon built a race version and ran it in the endurance events of Japan and in Germany.",
        "Spoon began work on the S2000 in 1999, the year it reached showrooms. The car was already stiff and light, with the engine well back behind the front "
        "axle for a balance close to half and half. A shop that makes parts and race cars for Honda saw a base that needed little fixing.\n\n"
        "The engine is the 2.0-liter four with VTEC, which made about 250 horsepower in stock form in Japan, and Spoon tuned it to make more. The body had to "
        "stay close to stock because of the series rules, so the work went into engine, drivetrain, brakes and a roll cage. The S2000 is not a touring car, so "
        "it needed special permission to race and carried a weight handicap.\n\n"
        "In 1999 it ran the nine-hour race at Tsukuba and won its class. In 2000 Tetsu Ikuzawa drove it at the 24 Hours of Nurburgring, in a livery with the "
        "Japanese flag that echoes the Honda S800 he raced in the 1960s. At home, it was a regular in the Super Taikyu series, where its handling made up for "
        "the penalties." },
    { "spoon_s2000_00",
        "The Honda S2000 is a very good roadster. Spoon's version is the same car with its edges sharpened and its parts built to last for years of use.",
        "Spoon is one of Japan's best-known independent Honda tuners, and when the S2000 appeared in 1999 it was an obvious car to work on. It has a rear-drive "
        "layout, a stiff body and a 2.0-liter VTEC four that revs to 9,000 rpm. Few tuners had a car that good to start with, so Spoon's job was to improve it "
        "without spoiling it.\n\n"
        "The engine gets a freer exhaust and a larger throttle body, which add power and strengthen the pull in the low and middle part of the rev range. The "
        "shop also takes the drivetrain apart and rebuilds it with precise parts. A strut tower brace and a roll bar stiffen the body, and an adjustable-height "
        "suspension cuts roll while still riding comfortably on a rough road.\n\n"
        "Spoon does not build the loud, harsh cars that some tuners prefer. The S2000 stays easy to drive in traffic, and it can go to a track day, too. "
        "Compared with the stock car it feels tighter, a little faster and more alive, and that is exactly the kind of upgrade a Honda buyer wants." },
    { "c8_laviolette_02",
        "Spyker was building cars in 1900. The company disappeared in 1925 and came back in the late 1990s with a hand-built, mid-engined coupe from the "
        "Netherlands.",
        "The first Spyker was Dutch, built by two brothers and known for engineering ideas as much as for cars. It made an early four-wheel-drive racer, and "
        "aircraft later. A new company took the name in the late 1990s and set out to make a small number of exotic sports cars by hand. The C8 Spyder came "
        "first, in 2000, then the closed Laviolette in 2001.\n\n"
        "The frame and the body panels are aluminum. The engine is the 4.2-liter V8 from the Audi S8, mounted behind the seats and sold in two states of tune, "
        "with 394 or 443 horsepower. A six-speed gearbox sends the power to the rear wheels. The cabin has aircraft touches, with switches and details from the "
        "world of aviation, which is also where Spyker's old badge comes from.\n\n"
        "The more powerful car was quoted at about 190 mph. A racing version, the C8 Double 12R, followed on the same layout and was at Le Mans for the 2002 "
        "race. It was a bold, small-company effort, which is what the Laviolette is, too." },
    { "impreza_coupe_wrx_sti6_99",
        "This is the two-door Impreza that few people remember. It is a coupe with the same turbo engine and all-wheel drive as the sedans, in STi form.",
        "Subaru sold the first-generation Impreza as a sedan, a wagon and a two-door coupe. The coupe was the stripped, sporty one, sold as the Type R. By 1999 "
        "Subaru Tecnica International, the company's motorsport arm, was tuning it in yearly versions, and Version VI was a very pure take on a car already "
        "known from rallying.\n\n"
        "The engine is the 2.0-liter flat-four with a single turbocharger, built to the Japanese limit of about 280 PS, and it sends its power through a "
        "five-speed manual to all four wheels. A center differential splits torque between front and rear. The flat engine sits low in the nose, which helps "
        "the car turn in, and the body is light and stiff for its time.\n\n"
        "It carries little extra weight and shares much with the sedan. In town it is just a small coupe, but on a twisty road the four-wheel grip comes "
        "through. In the game it shows what the sporty Impreza feels like without the extra doors." },
    { "impreza_wrc_prot_01",
        "This is the Impreza WRC in an early form. Subaru moved the rally car to a new four-door body, and this is the prototype of that car in 2001 trim.",
        "For years the Impreza WRC was a two-door coupe. In 2000 the road car was replaced by a new generation, with four doors, and rally rules still required "
        "the competition car to resemble a production model. Subaru and its partner Prodrive therefore built the next rally car on the new shell. A prototype "
        "is how such a car is tried out before it goes into a season.\n\n"
        "The recipe is the one that made Subaru famous. A 2.0-liter turbocharged flat-four sits low in the nose, with a restrictor on the intake that limits "
        "power to around 300 horsepower. Power goes to all four wheels through three differentials and a sequential gearbox. The body is wider than the road "
        "car and carries a large wing, and the suspension has long travel for rough roads.\n\n"
        "The new shape was meant to improve the aerodynamics over the old two-door, and the engineers worked on the stiffness of the shell. Prototypes are "
        "never final, so treat this as a snapshot of a car in the middle of development. The layout it shows stayed in rallying for several seasons." },
    { "impreza_wrc_01",
        "The 2001 Impreza WRC is the first with four doors. In this car Richard Burns won the drivers' world championship, and the body shape was new.",
        "Subaru's World Rally Car rules allowed a lot of modifications, which meant the fun was in how teams used the freedom. In 2001 Subaru switched from a "
        "coupe to a new four-door body, matching the new Impreza road car. The shape was cleaner in the wind, and the engineers worked to make the shell as "
        "stiff as the old one with no extra weight.\n\n"
        "Under the hood is the 2.0-liter turbo flat-four with a restrictor in the intake, giving around 300 horsepower and a huge pull at low revs. All-wheel "
        "drive runs through center, front and rear differentials, and the gearbox is sequential. The car has long, strong suspension, a wide track and a big "
        "rear wing, so it takes jumps and gravel with confidence.\n\n"
        "Burns took the drivers' title in 2001, in a season that was decided at the last round, in Britain. Subaru kept developing the car for the next "
        "seasons. Its face was unusual among rally cars of the period, and fans nicknamed it the bug eye." },
    { "impreza_wrc_03",
        "In 2003 Petter Solberg won the world rally championship in an Impreza. This is the car he did it in, after two seasons of steady development.",
        "Subaru had been a rally power since the 1990s and won three manufacturers' titles in a row, from 1995 to 1997. Its four-door WRC car had come out in "
        "2001 and was changed each year. For 2003 the front end and the rear wing were redesigned to improve the aerodynamics, and the engine gave more torque "
        "at low revs, so the car came off corners harder.\n\n"
        "The layout stayed the same: a 2.0-liter turbocharged flat-four, all-wheel drive with three differentials and a sequential gearbox, in a shell with a "
        "roll cage and long-travel suspension. Power was about 300 horsepower, which sounds modest, but the car was light and fast on gravel, and the torque "
        "was what counted.\n\n"
        "Solberg won four rallies that season and took the drivers' title at the last round, a narrow victory over the Citroen of Sebastien Loeb. His team mate "
        "was Tommi Makinen, a four-time champion, who ended his rally career that year. It was a good way for the team to say goodbye to him." },
    { "impreza_wrc_99",
        "The first World Rally Car era began in 1997, and the Impreza was among its best machines. By 1999 it had matured and Subaru was racing hard.",
        "In 1997 the FIA opened the rules and allowed bigger changes, such as wider bodies, extra aerodynamics and a limit on power set by an intake "
        "restrictor. Subaru's Impreza WRC was a two-door coupe with flared fenders and a big wing. It won right away, taking a string of rallies in its first "
        "season and the manufacturers' title for Subaru.\n\n"
        "Competitors improved, so Subaru kept working. By 1999 the drivers were Richard Burns and Juha Kankkunen. The car started slowly, then won in Argentina "
        "and several more times, but the manufacturers' title went elsewhere and Subaru finished second.\n\n"
        "Power was around 300 horsepower from the 2.0-liter turbo four, driving all four wheels through a sequential gearbox and three differentials. Its look "
        "matches the job, with bulging fenders and a large rear wing to keep the car down on fast gravel." },
    { "impreza_wrx_sti1_94 impreza_wrx_sti2_95",
        "Subaru's rally road car got an official performance badge in 1994. The first two STi versions are the Impreza at its roughest and most direct.",
        "The Impreza arrived in 1992 as a small, sturdy sedan for rally homologation. Two years later Subaru Tecnica International, its motorsport arm, built "
        "the first WRX STi on top of it. STi had been founded in 1988 to run Subaru's competition work, and it now sold its own tuned version through Subaru "
        "dealers, with engine and suspension changes you could feel on an ordinary road.\n\n"
        "The recipe stayed the same through these early updates. A 2.0-liter flat-four with a turbocharger sits ahead of the front axle, and power goes to all "
        "four wheels with a limited-slip rear differential and a five-speed manual. Output was about 250 PS, with stiffer springs and a firm ride. The flat "
        "engine keeps the weight low, and the car feels honest when pushed hard.\n\n"
        "Colin McRae won the world rally championship in an Impreza in 1995, a year after this model arrived, and the car became known worldwide. Those early "
        "STis are not refined. They are loud, a little rough and quick on bad roads, and the people who like them like them for exactly that." },
    { "impreza_wrx_sti3_96 impreza_wrx_sti4_97",
        "By the middle of the 1990s Subaru was winning rally titles, and the road car took on more of the rally car's edge. These are the third and fourth STi "
        "versions.",
        "Subaru took the manufacturers' title in 1995, 1996 and 1997, and the STi division fed what it learned back into the cars sold to the public. Japan's "
        "makers had agreed to hold their cars to about 280 PS, and by the fourth version the Impreza stood right at that ceiling. A showroom sedan with a "
        "rally-bred 2.0-liter turbo engine was still a rare thing to buy.\n\n"
        "The formula is unchanged. A flat-four with a single turbo sits in the nose, power goes to all four wheels, and the STi parts include a stiffer body, "
        "firmer suspension and a limited-slip differential at the back. Each yearly revision adjusted the engine, gear ratios and chassis settings, but the "
        "character stayed the same. It is a compact sedan that goes where you point it, in any weather.\n\n"
        "These are the models many people picture when they think of the blue and gold Impreza on a rally stage. They are small, simple and very quick, and a "
        "driver who knows the car can get the most out of it on a road of any quality." },
    { "impreza_wrx_sti5_98 impreza_wrx_sti6_99",
        "The fifth and sixth STi versions close out the first Impreza's run. Subaru kept refining a good car until there was very little left to improve.",
        "By 1998 the Impreza WRC rally car was racing in the new World Rally Car class that had opened the year before, and the road car carried its look and "
        "its reputation. The WRX STi of these years kept up the yearly cycle of small upgrades from Subaru Tecnica International, and the body picked up a more "
        "aggressive nose and wing to match its rally relatives.\n\n"
        "The base remains the same: a 2.0-liter flat-four with a turbo, tuned to about 280 PS, a five-speed gearbox, and permanent all-wheel drive with a "
        "center differential. The flat engine sits low and keeps the weight down in the nose, and the whole car is light and compact by modern standards, which "
        "is why it feels so alert.\n\n"
        "By 1999 the Impreza had been on sale for seven years and had won three manufacturers' titles. A new generation followed in 2000, with a new body and a "
        "new face. Many enthusiasts still call these earlier cars the pure ones, which is a bit unfair to the new car, but you can see what they mean." },
    { "impreza_wg_wrx_99",
        "A wagon with a rally engine. The STi version of the Impreza wagon is for people who want to carry their gear and still enjoy every mile of the drive.",
        "Subaru built the first Impreza as a sedan, a wagon and a coupe. The wagon was the practical one, with a long roof and a big rear door, so it ended up "
        "in many driveways loaded with golf clubs or camping gear. STi gave the wagon the same treatment as the sedan, and by the Ver. VI of 1999 it had the "
        "sporty engine and the tuned chassis.\n\n"
        "Under the hood is the 2.0-liter flat-four with a turbocharger, rated at about 280 PS, driving all four wheels. The wagon is a bit heavier than the "
        "sedan, but the layout is the same. It is tidy and unfussy, and with tires and brakes upgraded the way STi did it, it runs well on mountain roads and "
        "can do a lap at a circuit as well.\n\n"
        "The wagon looks plain from the outside, and the engine note gives it away. It does most things a sports sedan can, with more room for the weekend, "
        "which is a good deal for anyone who has a dog." },
    { "impreza_wrx_pro_01",
        "Prodrive is the English company that ran Subaru's rally cars. This Impreza wears the team's styling, with tuned parts to match the look it has.",
        "Subaru's World Rally Team has been run by Prodrive, a firm from Banbury, in England, since the early 1990s. It built the cars and designed their "
        "aerodynamic parts, so a road car with Prodrive's name on it was a natural idea. The Prodrive Style Impreza takes cues from the rally machines and puts "
        "them on a car that can be driven to the shops.\n\n"
        "The base is an STi sedan, with a 2.0-liter flat-four, a turbocharger and all-wheel drive. Prodrive's touch shows mostly outside, with an aero kit, a "
        "rear wing, a set of wheels and a firmer stance, matching what the team ran in the rally stages. The mechanical side stays STi, which is a good "
        "starting point, so little more is needed.\n\n"
        "It lets a rally fan drive something that looks like the cars on the stages. Whether the wing helps at 60 mph is another question. The point is that "
        "the engine, gearbox and drivetrain are real STi, and the look comes from the people who built the rally cars." },
    { "impreza_wrx_sti_00 impreza_wrx_sti_02",
        "In 2000 Subaru replaced the Impreza. The second-generation STi sedan has a larger body and more refinement, and it is still quick in any weather.",
        "The first Impreza dated from 1992, and by 2000 buyers expected more room and a stiffer body. The new sedan was longer and wider, with a firmer "
        "structure, and it appeared in the same period as the rally team's four-door car. The WRX STi version followed, with the flat-four turbo that had "
        "always powered the line.\n\n"
        "The engine is the 2.0-liter turbocharged flat-four, rated at about 280 PS, with symmetrical all-wheel drive. On some versions a driver-controlled "
        "center differential lets the person at the wheel change how much torque goes to the front or the back. The STi suspension is firm, and the car stays "
        "flat in corners, with grip that carries on as the surface gets worse.\n\n"
        "The STi sedan of these years is the one many people think of first. It is quick, practical and has a rally pedigree that came through. Subaru made "
        "small changes from year to year, which is why there are several models, but the character of the car stays as it was." },
    { "impreza_wrx_sti_c_04",
        "Spec C is the STi that has lost weight. It is a stripped Impreza for owners who want to race it, or at least to take it to track days on weekends.",
        "STi builds a version for people who will accept a rough ride. The C is said to stand for competition, and the cars were sold in Japan as a base for "
        "racing. Compared with the standard WRX STi, the Spec C trims the things that add weight, such as some of the comforts and extras, and gets a firmer "
        "setup for fast driving.\n\n"
        "The mechanical side is the one you know. A 2.0-liter turbocharged flat-four sits in the nose, power goes to all four wheels, and the output is in the "
        "region of 280 PS, the limit that Japan's makers agreed on. Less mass means the car feels livelier than the regular STi, and the changes to the "
        "suspension keep it responsive on a track.\n\n"
        "Spec C is not for everyone. It is noisier and plainer inside than a normal STi, and you pay for it in comfort. But for a driver who wants a car to "
        "compete with on a budget, it is a very good starting point." },
    { "impreza_wg_sti_00",
        "The Impreza Sport Wagon with STi tuning is built on the second-generation Impreza, with the sedan's engine and a good deal more room for luggage.",
        "The second-generation Impreza came as a sedan and as a wagon, which Subaru calls the Sport Wagon. The wagon has the same family face and chassis as "
        "the sedan, with a longer roof and a large hatch at the back. For buyers who wanted one car for the week and the weekend, the STi version offered tuned "
        "engine, suspension and brakes in a practical shape.\n\n"
        "Beneath it all is the turbocharged 2.0-liter flat-four with symmetrical all-wheel drive. STi stiffened the springs and dampers, and the wagon rides "
        "firm but not harsh. It is heavier than the sedan, so the turbo has more to do, but it keeps its grip and balance. The flat engine sits low and keeps "
        "the nose flat through bends.\n\n"
        "It is a car for people who have a family and a car hobby. You can load camera gear and a tent in the back, drive a mountain road quickly, and still "
        "arrive at the campsite with some dignity." },
    { "impreza_lm_race_00",
        "This Impreza exists in the game and not on the road. Gran Turismo imagined what a circuit racer would look like when built from the rally car.",
        "The Impreza is known for gravel and snow, and a touring-car version asks what happens when it goes onto asphalt. The game's makers built it for races "
        "in the style of touring-car series. It has a wide body with bulging fenders, a large rear wing, a front splitter and a raised hood for cooling. It is "
        "a made-up car, so nobody sold it or raced it as it appears here.\n\n"
        "Under the skin is the familiar 2.0-liter flat-four with a turbocharger, tuned for high output, and all-wheel drive with a center differential. The "
        "engine sits further back to balance the weight, and the body is light, so the car is quick and responsive in the corners.\n\n"
        "Many touring-car rules of the time kept to two-wheel drive, which makes this one a little like a rule-breaker. In the game it is very fast off the "
        "corners and needs gentle hands on the throttle." },
    { "legacy_b4_20gt_03 legacy_wgn_20gt_03",
        "The 2003 Legacy grew in size and lost weight. In 2.0GT form it is a quiet, fast sedan or wagon with a turbo flat-four under the hood and four-wheel "
        "drive.",
        "Subaru's Legacy had been a mid-size car by Japanese rules. For the fourth generation, in 2003, it moved up into the next size class. The extra room "
        "let the engineers redesign the suspension and drop some of the reinforcement of the older body, and the new car came out up to 100 kg lighter than the "
        "one before. It was offered as a sedan, called the B4, and as a wagon.\n\n"
        "Turbocharged cars wear the GT badge. The 2.0GT has a 2.0-liter flat-four, and instead of the earlier twin turbochargers it uses one, which gives "
        "strong pull at low revs and a quicker reaction when you lift or press the pedal. The exhaust manifold was redesigned too, so the engine runs smoother "
        "and quieter. All-wheel drive is standard.\n\n"
        "The 2.0GT is the sensible choice of the fast Legacys. It is comfortable and spacious, it is easy to live with, and it has plenty of speed on a "
        "mountain road. Anyone who needed room for four and wanted a good drive found it hard to ignore." },
    { "legacy_sdn_20gt_b_03 legacy_wgn_20gt_b_03",
        "Spec B is the Legacy for the person who likes to drive. It is the 2.0GT turbo with firmer suspension and larger wheels, as a sedan or as a wagon.",
        "The fourth-generation Legacy of 2003 was larger than its predecessor and a lot lighter. The 2.0GT sat at the top of the range with a turbocharged "
        "engine, and Subaru added a sportier version above it for owners who preferred a tighter ride. That is the Spec B, available in both body styles, with "
        "the same technical changes under either skin.\n\n"
        "The engine is the 2.0-liter flat-four with a single turbo and all-wheel drive. What sets the B apart is the chassis. It has stiff Bilstein dampers, "
        "18-inch wheels and tires that give more grip, and a set-up built to keep the body steady in corners. The B in the name refers to the dampers from that "
        "German firm, a trick Subaru used on its fastest Legacys earlier too.\n\n"
        "Spec B cars are firmer and louder than a normal 2.0GT, and they give a better feel of the road. A wagon with this chassis is a surprising car, since a "
        "load of luggage hardly changes its manners. For a family that likes to drive, it is a very good compromise." },
    { "legacy_b4_30r_03 legacy_wgn_30r_03",
        "Most fast Legacys have a turbo four. The 3.0R has a six-cylinder boxer engine and no turbo at all, and it is smooth and strong rather than sharp.",
        "The 2003 Legacy was larger and lighter than the one before, and Subaru offered it in two flavors. The GT models were turbocharged fours. The R models "
        "were naturally aspirated, and the top of the line was the 3.0R, added in the autumn of 2003. It came as a sedan, the B4, and as a wagon, with the same "
        "body underneath.\n\n"
        "The engine is a 3.0-liter flat-six making about 245 horsepower, with all-wheel drive. A flat-six is a very smooth engine, and it sits low and in a "
        "compact space, so the car stays balanced. Without a turbocharger the power comes in a more linear way, and it has less of the sudden surge of the GT. "
        "It is tuned for quiet, relaxed travel more than for sharp reactions.\n\n"
        "It arrived as a late addition to the line, and it showed what the Legacy could be as a long-distance car. Buyers who wanted a quiet, luxurious Subaru "
        "that could still go quickly through bends found a very good all-rounder." },
    { "legacy_b4_blitzen_00",
        "The Blitzen is a Legacy B4 with a design touch from Porsche Design. The name is German for lightning, and the car is built to be fast on the road.",
        "Subaru's third-generation Legacy sedan of 1998 went by the name B4, and it was aimed at drivers who did not want a wagon. In 2000 Subaru worked with "
        "Porsche Design, the studio of the sports car maker's founding family, to produce a special edition. It was so popular that a wagon version followed in "
        "2002.\n\n"
        "The base is the turbocharged B4, a sedan with a 2.0-liter flat-four and all-wheel drive. Subaru gave the Blitzen a unique treatment inside and out, "
        "with styling elements from Porsche Design and special wheels. The engine is the twin-turbo flat-four of the B4 RSK.\n\n"
        "It is a sedan for people who like understatement. From a distance it looks like a normal Legacy, and only close up do the badges and details show it. "
        "That quiet look, with a twin-turbo engine under the hood, was just what many buyers wanted." },
    { "legacy_b4_rsk_98",
        "The B4 was Subaru's answer to people who wanted a fast Legacy but did not want a wagon. The RSK is the version with twin turbochargers on its engine.",
        "The Legacy wagon had always been the star of the line. With the third generation in 1998 Subaru gave the sedan a new name, B4, and aimed it at drivers "
        "who liked a sporty four-door. All models used all-wheel drive, and the rear suspension changed from struts to a multilink design that helped in "
        "corners. The wheelbase was longer, so it was roomier inside.\n\n"
        "There were several versions. The RS had a plain 2.0-liter flat-four. The RSK had the turbocharged 2.0-liter, with two turbochargers working in "
        "sequence, so that the small one spools quickly at low rpm and the large one takes over at high speed. Larger engines, a 2.5-liter four and a 3.0-liter "
        "flat-six, joined the line later.\n\n"
        "The RSK is a good example of Subaru's habit of hiding a fast car in a plain package. It is quiet, compact and understated, with a good chassis and "
        "strong power in the middle of the rev range. It is not a rally car for the road, but it has the right ancestors, and it does the job well." },
    { "legacy_gtb_96",
        "The Legacy Touring Wagon GT-B was a fast station wagon with a turbo engine, and in the mid 1990s it was one of the quickest wagons in the world.",
        "Subaru's Legacy had been introduced in 1989 and made its name when a sedan averaged more than 220 km/h for 100,000 kilometers at a test track in "
        "Arizona. The second generation arrived in 1993, and the wagon became the main model. In Japan, station wagons were very popular, and Subaru put its "
        "best engineering into the sporty version, the GT.\n\n"
        "The GT-B of 1996 had a 2.0-liter flat-four with two turbochargers working in sequence, and for the first time a Legacy reached the Japanese limit of "
        "280 PS. The B stands for Bilstein, whose dampers were fitted to the car. Subaru stiffened the body to match the power. The car had permanent all-wheel "
        "drive, which made it ideal on wet and snowy roads.\n\n"
        "It carried five people and their luggage at the pace of a sports car. A sedan version, the RS, played a smaller part in the story, but the GT-B had "
        "the spotlight, and the RS later became the base for the B4." },
    { "_360_58",
        "In 1958 Japan was ready for a car that ordinary families could afford. The Subaru 360 was tiny, light, clever and cheap, and it put Subaru on the "
        "road.",
        "Fuji Heavy Industries, the old aircraft maker behind Subaru, had been building scooters. It entered the car business with this little four-seater, "
        "shaped to the rules of the new kei class, which allowed engines of no more than 360 cc. Designers started from the cabin and wrapped the smallest "
        "possible body around four adults, which gave the car its egg shape. The roof was fiberglass, to save weight.\n\n"
        "An air-cooled two-stroke twin of 356 cc sat in the tail and drove the rear wheels through a three-speed gearbox. Power was about 15 horsepower, and "
        "the car weighed about 400 kg, so it kept up with traffic. All four wheels were on independent suspension with torsion bars, which gave a soft ride, a "
        "rarity among small cars.\n\n"
        "The 360 sold for twelve years and nearly 400,000 cars, and was made in several body styles, including cargo and canvas-top versions. Sporty ones, the "
        "Young S and the SS, had tuned engines and a stripe on the hood. People called it the ladybug." },
    { "lapin_turbo_4wd_02",
        "Suzuki's Alto Lapin looks like a toy and drives like a very small car. It is a pretty kei hatchback with a turbo engine and an optional all-wheel "
        "drive.",
        "The Alto had been Suzuki's cheap small car since 1979. The Lapin of 2002 changed the idea by borrowing the cute, round look that was selling well in "
        "Japan at the time. Its name is French for rabbit, and there is a rabbit on the badge. It is a tall, boxy five-door for an Alto, and it was aimed "
        "mainly at women.\n\n"
        "The 658 cc three-cylinder engine is all aluminum, with twin cams, and in turbo form it makes about 60 horsepower. Drive goes to the front wheels, or "
        "to all four in this version, through a four-speed automatic that can be shifted by hand. The suspension is the standard Alto layout, which gives a "
        "calm ride.\n\n"
        "The interior is bright and simple. A large round speedometer sits in front of the driver, the rear seat reclines and the glass blocks UV light. It is "
        "a practical car that only wants to be liked. A sportier SS model, with more power and lower suspension, came in 2003." },
    { "altoworks_rsz_97 altoworks_sport_ltd_97",
        "The Alto Works is Suzuki's hot kei car. The RS-Z has a twin-cam turbo three-cylinder engine, and the Sport Limited is a special version of it.",
        "Suzuki first put a turbo engine in the Alto in the late 1980s, and the Works name came to mean the fast version. Kei cars were limited to 660 cc and a "
        "small body, so makers competed in small details. The new Works of the mid 1990s had a twin-cam, three-cylinder engine with aluminum head and block, a "
        "rarity among kei cars, and an intercooler for the turbo.\n\n"
        "The engine made about 63 horsepower, the limit makers set among themselves, and the car could be had with front-wheel or all-wheel drive and a "
        "five-speed manual. It also had power steering, which was unusual for a kei car then. The body was light, so the car felt quick, and it was easy to "
        "throw around corners. The Suzuki Sport Limited came later as a special edition, with its own body kit and larger wheels.\n\n"
        "A small, light car with good grip is at its best on a narrow mountain road, where a bigger car cannot use its size. The Works is cheap to run, and it "
        "is the sort of car that a young driver in Japan saved up for." },
    { "concept_s2_03",
        "Suzuki's Concept S2 appeared at the Frankfurt show in 2003. It was a small open car with a clever roof and a six-speed gearbox, and it was never sold.",
        "It was based on a show car called the Concept S, shown the year before in Paris. The S2 was the more finished version, and it had a roof in three "
        "sections. The front part, the rear part and the rear window all swing and retract into the trunk. That takes much less space than a normal folding "
        "top, so even a car about 145 inches long could keep room for four adults.\n\n"
        "The engine is an all-aluminum 1.6-liter four-cylinder with twin cams, though Suzuki did not release its output. A six-speed semi-automatic gearbox "
        "gave a sporty driving feel. The dashboard had a large screen in the center, 13 inches across, that could show navigation and also video, and a digital "
        "panel that replaced the usual gauges.\n\n"
        "The roof never reached the showroom, but the car did not vanish. Its shape reappeared as the second-generation Swift, which went on sale soon after, "
        "and the hatchback has the same boxy, upright proportions. In the game it is a showpiece, a concept car, and not something you could have bought." },
    { "escudo_pikespeak_98",
        "The Pikes Peak hill climb goes up a mountain in Colorado. This Escudo is nothing like the one in the showroom. It is a purpose-built monster for that "
        "one road.",
        "The race climbs about 12.4 miles from the base of the mountain to the summit at more than 14,000 feet, through 156 corners. The altitude takes power "
        "from an engine, the air is cold at the top, and the surface in those years was a mix of gravel and pavement. Suzuki entered its Escudo, which is the "
        "Japanese name of the Vitara, and rebuilt almost all of it for this single purpose.\n\n"
        "The body is a space frame built from scratch. The engine is a 2.5-liter V6 with two turbochargers, and Suzuki's figure for it is nearly 1,000 "
        "horsepower. The car weighs around 800 kg. A huge front splitter and a very tall rear wing, tested in a wind tunnel, press the car onto the loose "
        "surface and make its handling predictable.\n\n"
        "The driver was Nobuhiro Tajima, nicknamed Monster, who had won the All-Japan dirt trial championship year after year. He first went to Pikes Peak in "
        "1989 and went on to win the hill climb outright several times. It is a one-off machine that had no road version." },
    { "gsx_r_4_tmv_01",
        "Suzuki makes motorcycles as well as cars. The GSX-R/4 is what happens when its engineers ask what a Hayabusa would be if it had four wheels.",
        "Suzuki showed the car in Frankfurt in 2001 as a concept, and it never went on sale. Its frame is a space frame of aluminum, with body panels from "
        "recycled material. The roll bar behind the driver is left bare, the windscreen is tiny, and the red, black and silver paint comes straight from the "
        "superbike range. The car is about as big as a small formula racer and weighs about 640 kg.\n\n"
        "The engine is the 1.3-liter four-cylinder from the Hayabusa, which was among the fastest production motorcycles at the time. It sits behind the "
        "driver, makes about 173 horsepower and revs to 11,000 rpm. A six-speed sequential gearbox is shifted like a motorcycle's. The dashboard has a screen "
        "with navigation, engine settings and a track simulator with advice from rally driver Nobuhiro Tajima.\n\n"
        "It is a toy, in the best sense of the word: an idea aimed at people who grew up with video games. In the game you can drive a car that was never built "
        "for sale, so no one has to feel guilty about the price." },
    { "kei_works_4wd_02",
        "The Kei Works is a tall little wagon with a turbo engine and a sporty body kit. It is the fast version of Suzuki's small crossover, the Kei.",
        "Suzuki introduced the Kei in 1998, a small car with a raised body. The Works name had come to mean performance at Suzuki, starting with the Alto "
        "Works, and in late 2002 the Kei got the same treatment. It looks the part, with a scoop on the hood, a larger grille, a rear spoiler, big fog lights "
        "and 15-inch alloy wheels. Inside, the bucket seats were developed with Recaro.\n\n"
        "The engine is a 658 cc three-cylinder with twin cams and a turbocharger, making about 63 horsepower, in line with the other kei sports cars. It could "
        "be had with front or all-wheel drive, with a five-speed manual or a four-speed automatic. The suspension is a strut front and a trailing-link rear, "
        "and it is firmer than the standard Kei, so the car corners better than its height suggests.\n\n"
        "It handles like a small sports car and not a wagon, which is why it found fans among young drivers. It is short, quick and practical, and the "
        "all-wheel-drive version has good grip in snow." },
    { "mr_wagon_sport_04",
        "The MR Wagon is a roomy kei car with rounded styling, and the Sport model adds a turbo, lowered suspension and aluminum wheels to the recipe.",
        "Suzuki released the MR Wagon in November 2001. The name comes from a concept shown two years earlier, the Magical Relax. The shape was popular, so "
        "Suzuki put it on an existing small-car platform. It was a little lower than the Wagon R it was based on but just as spacious, with two rows of seats "
        "and room for four adults to be comfortable.\n\n"
        "All engines are 660 cc three-cylinders with twin cams. The Sport, which arrived in mid 2002, has the turbo at its strongest, making 63 horsepower. It "
        "also has a lowered suspension and 14-inch aluminum wheels. There is no manual gearbox, only a four-speed automatic with a column shifter. Front-wheel "
        "drive was standard and all-wheel drive was offered.\n\n"
        "It is an odd choice for a sports car, but kei buyers in Japan wanted something tall, quiet and a little quick. It carries a good amount of safety kit, "
        "including ABS and a seat belt that limits the force on the driver in a crash, a first for a kei car. Not many cars of this kind are so sensible." },
    { "wagon_r_rr_98",
        "The Wagon R is a tall box that fits a lot of people into a tiny space. The RR is the turbocharged, twin-cam version, and it was built for fun.",
        "Suzuki introduced the Wagon R in 1993 and it became one of Japan's best-selling kei cars. The tall roof made the cabin far more spacious than the "
        "length suggested. In 1998 the kei rules changed to allow slightly larger bodies and stronger crash protection, so Suzuki redesigned the car, rounding "
        "the shape and widening the fenders.\n\n"
        "The RR version has a large open grille, an air intake in the hood and two round fog lamps, which changed the look of the car from modest to cheeky. "
        "Its engine is the 658 cc three-cylinder turbo, now with twin cams, making 63 horsepower, and the aim was strong low-speed pull for everyday driving. "
        "There was a five-speed manual and a four-speed automatic, with front or all-wheel drive.\n\n"
        "The suspension is strut at the front and trailing links at the rear, with stiffer dampers and springs for the RR, which lower the body by 10 mm. For a "
        "tall car it is pleasantly stable, and the high seating position gives a good view in traffic. Many people bought it for the style as much as the "
        "speed." },
    { "trial_celica_ss2_03",
        "Trial is a Japanese tuner known for building fast cars. For this Celica it set out to win a magazine comparison against tuned Civics and Integras.",
        "Trial usually builds cars that are fast in a straight line, but for this project the aim was an all-round car that could also corner. A magazine had "
        "arranged a test of tuned sports coupes, with Honda's best rivals among them, and Trial decided that its Celica would not be beaten. It started from "
        "the ZZT231 Celica, a front-drive coupe with a VVT-i engine.\n\n"
        "The engine was enlarged to 2.0 liters and given a supercharger, and the tuning aimed at strong low-end torque so the car leaves corners hard. The fuel "
        "and ignition were remapped with an aftermarket computer. A suspension kit tuned to remove most understeer gave tight, balanced handling with little "
        "roll.\n\n"
        "The inside was almost stripped, and the windshield and front windows were made of acrylic, bringing the weight below a ton. The result is a Celica "
        "with a taste for corners and a strong exit out of them." },
    { "cerbera_speed12_00",
        "Most car makers build one fast car and then stop there. TVR put a V12 of almost eight liters into a Cerbera and claimed 800 horsepower for it.",
        "TVR is a small company in Blackpool, England, and in the late 1990s it was making its own engines, which was rare for a firm of its size. The Cerbera "
        "was its 2+2 coupe, and the Speed 12 was the extreme version, developed from a racing project of the second half of the decade. It was meant to be a "
        "statement more than a catalog item.\n\n"
        "Its frame was made of steel tubes, joined to a floor and a bulkhead of aluminum honeycomb. The engine was a 7.7-liter V12 of TVR's own design, and the "
        "company claimed 800 horsepower. TVR also spoke of a top speed near 240 mph and a 0 to 60 mph time of about 3.5 seconds. These are the maker's claims, "
        "not figures confirmed by independent testers.\n\n"
        "Nobody pretended that it was a practical car. It stands as the most extreme thing TVR ever put its name on, and a reminder that the firm liked a bold "
        "idea better than a safe one. In the game it is a car of that sort, with a big engine and almost nothing in the way." },
    { "cerbera_speed6_97",
        "TVR built its own engines for the Cerbera. The Speed Six is the version with a four-liter straight-six, about 350 horsepower and no safety nets.",
        "The Cerbera was a sleek, fiberglass-bodied 2+2 coupe with a long nose and a short tail, built in Blackpool. It was among the first cars to carry an "
        "engine that TVR had made in-house, after years of using Rover V8s and others, and it drew a crowd of orders when it was shown.\n\n"
        "The Speed Six is a 4.0-liter inline-six with about 350 horsepower and 330 pound-feet of torque, matched with a five-speed manual that sends the power "
        "to the rear wheels. The car is light, at about 1,130 kg, and it uses double wishbones at every corner. There is no ABS or traction control, so the "
        "driver has to manage the power with the throttle.\n\n"
        "That combination makes the Cerbera very fast in a straight line, and it can also keep up with serious cars in the bends. It is a loud, dramatic and "
        "slightly frightening coupe that rewards care, and TVR owners would not have it any other way." },
    { "griffith_500_94",
        "The Griffith put TVR back on the map in the early 1990s. The 500 is the one with the big V8, a roadster with a long nose and very little weight.",
        "Peter Wheeler took over TVR in the early 1980s and steered it toward limited-production, high-performance cars. The Griffith was the car that showed "
        "where the company was going. The body is fiberglass on a tube frame, with classic proportions, yet it looked modern for its time.\n\n"
        "The Griffith began with a Rover-based 4.0-liter V8. For the Griffith 500, TVR enlarged it to 5.0 liters for about 320 horsepower, in a roadster that "
        "weighed only about 1,060 kg. Double wishbones at all four wheels, ventilated disc brakes and wider tires at the rear kept it under control, at least "
        "most of the time.\n\n"
        "The 500 had a top speed of more than 160 mph and could reach 60 mph in about four seconds. It was made until 2001. Anyone who drove one knew that they "
        "were doing something that required skill and a bit of nerve." },
    { "v8s_91",
        "The V8S was a reminder that a sports car can be simple. It has a big V8 up front, a steel backbone frame and a body with the manners of the 1950s.",
        "In the early 1990s some TVR fans worried that the company had grown away from its roots. The V8S answered that worry. It was a simple open two-seater, "
        "fast, direct and short of the extras that make most modern cars heavy, with a shape that recalled the sports cars of the 1950s.\n\n"
        "The structure is a steel backbone frame with welded tubes, with double wishbones at the front and independent suspension at the back. The engine is a "
        "Rover-derived V8 of about four liters at the front, driving the rear wheels, with about 240 horsepower. The fiberglass body is light, and the steering "
        "is heavy, which suited the drivers who called it a car for strong arms.\n\n"
        "The S series had begun in the 1980s with Ford V6 engines, and the V8 was its last and strongest form. In the Griffith that followed, TVR put the same "
        "kind of engine into a far more modern shape." },
    { "tamora_02",
        "The Tamora is TVR's open two-seater with a six-cylinder engine of its own design. It follows the popular Chimaera and shares much with the Tuscan.",
        "TVR's entry-level model, the Chimaera, had been very popular, which made it hard to follow. The Tamora was the answer, a convertible with a long nose "
        "and classic looks. It borrowed its chassis and suspension from the Tuscan coupe, but the shape is calmer, and the car is not much bigger than a Mazda "
        "MX-5.\n\n"
        "The engine is a 3.6-liter straight-six that TVR designed itself, with dry-sump lubrication, an electronically controlled throttle and a variable "
        "intake system. It produces about 345 horsepower, which matches the four-liter engine of the Cerbera Speed Six. A five-speed manual and a limited-slip "
        "differential are standard, and the car weighs about 1,100 kg.\n\n"
        "In a straight line it reaches 60 mph in about four and a half seconds and goes on to 170 mph. It has no ABS and no traction control, so nothing comes "
        "between the driver and the road. That is a promise the Tamora keeps, and sometimes a threat." },
    { "t350c_03",
        "The T350C is the closed coupe of the Tamora family. It has a fixed roof, a compact body and a six-cylinder engine with 350 horsepower up front.",
        "TVR was one of the last independent British car makers, at a time when most others belonged to American or German groups. The T350C is a curvaceous "
        "coupe built on the Tamora. It has two large headlights, L-shaped tail lights and a body about the size of a Mazda MX-5.\n\n"
        "The engine is the TVR-designed 3.6-liter straight-six, in front, making 350 horsepower at 7,200 rpm and driving the rear wheels through a five-speed "
        "manual with a limited-slip differential. The car weighs about 1,190 kg. TVR quoted 4.4 seconds from 0 to 60 mph and a top speed of 174 mph.\n\n"
        "Inside, the buyer could order the cabin trimmed to his own taste, down to the finish of the dash. It is a driver's car and not a comfortable one, "
        "which is the reason that people bought it. The roof gives it a closed look and a firm feel." },
    { "tuscan_speed6_00",
        "The Tuscan Speed 6 brought back an old TVR name in 2000. It is a two-seat sports car with a removable roof and a four-liter straight-six engine.",
        "TVR began in 1947 as a firm in Blackpool, and the name comes from its founder, Trevor Wilkinson. Its first production car appeared in 1958, with "
        "fiberglass bodies on parts from other makers. The Tuscan name belonged to a model of the 1960s, a car that had a hard time in racing. TVR gave it back "
        "to a different car in 2000.\n\n"
        "The new Tuscan was short and wide, with a wild face, and its roof could come off. The Speed Six engine is a 4.0-liter straight-six with dry-sump "
        "lubrication, using racing technology, and it gives 360 horsepower. The body weighs about 1,100 kg. There are 3.6-liter versions too, and the name "
        "Speed Six refers to the six cylinders.\n\n"
        "It can reach 60 mph in under four seconds, which made it one of the quickest road cars of its day. The car has no electronic safety aids. It was loud, "
        "hard and had a spirit all its own, as TVRs do." },
    { "toms_chaser_00",
        "TOM'S is a Toyota tuner that raced the Chaser in Japanese touring-car racing. The X540 passes on a little of that experience to ordinary drivers.",
        "The Chaser was a Toyota sedan with the strong turbo six of the Mark II family. TOM'S ran it in the Japan Touring Car Championship in the late 1990s "
        "and did well, and the X540 is a street version using the parts developed along the way. It is meant for people who want a fast sedan for daily use "
        "that can also handle a track day.\n\n"
        "Power rises by turning up the boost, with the engine computer retuned to deliver torque at low and medium revs. The result is over 295 horsepower. "
        "TOM'S fitted its own Advox suspension, the same layout as the racing kit but with softer settings for the street, and braced the floor with six-point "
        "bars. Steel-mesh hoses and better pads improved braking.\n\n"
        "The Chaser X540 is a rear-drive sedan that is comfortable in daily use, and also surprisingly good on a winding road. It looks little different from "
        "an ordinary Chaser, which is half the fun." },
    { "zzs_00",
        "The Tommykaira ZZ is a small, handmade, mid-engined sports car from Japan. The ZZ-S is the sharper version, with a bit more power and a very low "
        "weight.",
        "Tommykaira was a small company founded by Yoshikazu Tomita and Kikuo Kaira, and it was known for tuning Nissans. In 1995 it built the ZZ, a sports car "
        "of its own design, with a fiberglass body drawn by Takuya Yura. The chassis was a race car's: an aluminum tub with steel-tube frames at each end, and "
        "double wishbones at every wheel.\n\n"
        "Behind the seats sits a Nissan SR20DE two-liter four-cylinder, which Tommykaira improved. The ZZ-S gives 192 horsepower at 7,300 rpm, up from 178 in "
        "the first car, and the whole car weighs only about 700 kg. The shift linkage is a rod that runs back from the gearbox, as in a race car. The first ZZ "
        "did not even have side windows, although later cars received a hardtop.\n\n"
        "On a winding road, the ZZ-S can keep up with sports cars that have far larger engines. It was simple and direct, and the people who bought one wanted "
        "exactly that. It is no longer in production." },
    { "zz2_00",
        "The ZZII was Tommykaira's plan for a pure racing sports car for the road. It never reached production, and it was only shown as a prototype.",
        "The first ZZ, from 1995, was a small and simple mid-engined sports car. Its makers, Yoshikazu Tomita and Kikuo Kaira, wanted to go further, and began "
        "work on a second-generation car in parallel with the first. The idea was a car that could race straight from the showroom, in a GT class, with no "
        "changes needed.\n\n"
        "The design shows it. The chassis is an aluminum tub with steel space-frame sections, and the suspension uses pushrods and double wishbones, as on a "
        "race car. The body would be plastic on the road version, and a carbon composite on the racing one. The goal was a weight below one ton. A sequential "
        "gearbox was considered along with a six-speed manual.\n\n"
        "The prototype used the Nissan RB26DETT, the twin-turbo six from the Skyline GT-R, but this was a temporary engine, and Tommykaira said it would offer "
        "a choice of engines. It is a car of promises, and the game lets you drive what might have been." },
    { "toyota7_70",
        "The Toyota 7 was Japan's big sports-racing car of the late 1960s. It faced Nissan year after year, and its last version was among the fastest racers "
        "in the world.",
        "In the late 1960s Japan's makers raced against one another in the Japanese Grand Prix, with Toyota against Nissan. Toyota's 7 started in 1968 as an "
        "open two-seater with a 3.0-liter V8. Nissan beat it. In 1969 Toyota fitted a 5.0-liter V8, and Nissan won again.\n\n"
        "The answer for 1970 was a turbocharger. The 5.0-liter V8 with a turbo made around 800 horsepower, as Toyota counted it, and the body was made lighter. "
        "This made the car one of the fastest sports racers in the world, and Toyota planned to race it in the 1970 Grand Prix and in North America's Can-Am "
        "series.\n\n"
        "Then a driver was killed in a testing accident at Suzuka. Toyota withdrew from the Grand Prix and from Can-Am, and the project ended. The 7 remains a "
        "car of what-ifs, a very quick machine whose best days were never seen." },
    { "altezza_as200_98",
        "Toyota's rear-drive sport sedan of 1998, sold abroad as the Lexus IS. The AS200 is the calmer one, with a smooth 2.0-liter straight-six of about 160 "
        "horsepower.",
        "By the late 1990s Toyota had a problem. It built good, calm sedans, and the drivers who wanted something sharper bought them from Munich. The Altezza "
        "arrived in October 1998 to change that. Outside Japan it wore the Lexus badge as the IS, and it was aimed squarely at the BMW 3 Series.\n\n"
        "The AS200 has the 1G-FE, a 2.0-liter straight-six that makes about 160 horsepower. It sits up front and drives the rear wheels through a manual or an "
        "automatic gearbox. The chassis is shared with the RS200, with double wishbones at every corner and a short wheelbase, so even the mild car turns in "
        "quickly and stays tidy. It is about smoothness more than speed.\n\n"
        "The look mattered as much as the driving. The taillights were built from a cluster of clear lenses, a style so popular that a whole industry sprang up "
        "to sell copies for other cars. People called them Altezza lights, and the habit outlived the car. Underneath the fashion sat a solid, tidy machine, "
        "and it made Toyota a serious name among sports sedans." },
    { "altezza_rs200_98",
        "The sporty Altezza of 1998: a high-revving 2.0-liter four-cylinder with variable valve timing on both camshafts, up to 210 PS, a six-speed manual and "
        "rear-wheel drive.",
        "Toyota spent years building calm sedans while drivers who wanted a sharper car looked at BMW. The Altezza of October 1998 was its answer: a compact "
        "sport sedan with the engine in front and the drive going to the rear wheels. Abroad it was sold as the Lexus IS.\n\n"
        "The RS200 has the 3S-GE, a 2.0-liter four-cylinder with twin cams and Dual VVT-i, which varies the valve timing on both camshafts. It makes up to "
        "about 210 PS and revs eagerly, and it comes with a six-speed manual gearbox, which was not common in compact sedans then. Double wishbones at all four "
        "wheels and a short wheelbase make the chassis quick to react.\n\n"
        "The clear-lens taillights are what most people remember. The style was copied by so many aftermarket makers that people called them Altezza lights. "
        "The RS200 is the one to choose if you want to work the gearbox and hear the engine near its limit, and it gave Toyota a sedan that could stand next to "
        "the Europeans." },
    { "altezza_gita_as300_01",
        "A sports wagon built on the Altezza sedan, with a 3.0-liter six and a calm automatic gearbox. Abroad it was sold as the Lexus IS 300 SportCross.",
        "Station wagons in Japan were usually sold on practicality and little else. In 2001 Toyota added a wagon to the Altezza line, and it chose to make it "
        "look as sporty as the sedan it was based on. The Gita name was used at home. Other countries called it the Lexus IS 300 SportCross.\n\n"
        "The car shares its front half with the Altezza sedan, so the stance and the rear-drive layout carry over. This version uses the 3.0-liter straight-six "
        "of the 2JZ family, which Toyota also fitted to the Supra and the Aristo, in a milder tune with an automatic gearbox. The roof line drops toward the "
        "back and the tailgate is short and steep, so the Gita looks less like a box and more like a hatchback that grew a little.\n\n"
        "It was a quiet sort of performance car. You could load a bicycle, a dog or the weekend's shopping, and still have a car that rode flat and steered "
        "with some feel. Few wagons of its day put rear-wheel drive and a smooth six into so compact a body." },
    { "altezza_lm_race_00",
        "A touring car of the game's own making, built from the Altezza sedan with a roll cage, a lot of revs and rear-wheel drive. It is not a Toyota factory "
        "race car.",
        "This is one of the cars Gran Turismo built for itself. It is not a factory entry, so the game's designers took the road car and prepared it the way a "
        "touring car team might. They chose the Altezza because its compact, rear-drive layout recalls the AE86 Corolla, a favorite of drivers who like to "
        "steer with the throttle. The engine sits in front and the drive goes to the rear.\n\n"
        "The recipe is the usual one for a competition sedan. Inside is a full roll cage and a stripped cabin. Springs and shock absorbers are stiffer, the "
        "brakes are larger, the tires are wider and there is a limited-slip differential to put the power down out of slow corners. The engine is a 2.0-liter "
        "four-cylinder, reworked to rev far beyond its showroom limit, and the exhaust has been opened up.\n\n"
        "Because it never existed in a series, there is no season record to quote. What you get instead is a sensible, well-balanced touring car that rewards a "
        "smooth driver. It turns in willingly, it can be steered on the throttle, and it forgives a little more than a front-drive rival would." },
    { "arist_30v_91",
        "The first Aristo, from 1991, was a rear-drive Toyota sedan styled by Giorgetto Giugiaro's Italdesign. The 3.0V is the twin-turbo version, which the "
        "Lexus GS 300 in America never had.",
        "Toyota wanted a fast, upmarket sedan to sit alongside the Crown, and for the styling it called on the Italian firm Italdesign. Giorgetto Giugiaro drew "
        "a body with a handsome, distinctive face, large headlights and a stately grille. The Aristo was quickly a hit at home.\n\n"
        "The platform came from the Crown, with the engine up front and the drive going to the rear wheels. The 3.0V carries the 2JZ-GTE, a 3.0-liter "
        "straight-six with twin cams and two turbochargers, rated at about 280 PS, with a pull that could outrun many sports cars. It is a close relative of "
        "the engine the Supra received in 1993. Naturally aspirated Aristos used the 2JZ-GE.\n\n"
        "The sport-tuned suspension made the Aristo a fine road car. It could cover a twisty road at a good pace and still keep the passengers comfortable. In "
        "1993 the car crossed the Pacific as the Lexus GS 300, with the naturally aspirated six. It gave American buyers a taste of a driver's Toyota." },
    { "arist_v300_vertex_00 arist_v300_00",
        "The second-generation Aristo, from 1997, was a rear-drive sport sedan with a twin-turbo 3.0-liter six of 280 PS, a stronger body and stability "
        "control. Abroad it was the Lexus GS.",
        "The first Aristo had been drawn by Italdesign. For the second one, in 1997, Toyota did the styling itself and kept the same idea: a large, quick sedan "
        "with the engine in front and the drive to the rear. In the United States and Europe it was the Lexus GS, and the V8 version there carried the GS 400 "
        "name and later GS 430.\n\n"
        "Both the V300 and the V300 Vertex Edition carry the 2JZ-GTE, a 3.0-liter straight-six with twin cams and two turbochargers, rated at about 280 PS and "
        "fitted with VVT-i valve timing for better torque at low revs. Vertex Edition is a trim level, not a different car. The wheelbase was lengthened, which "
        "calmed the ride without spoiling the handling, and the chassis added Toyota's VSC stability control, a new thing at the time.\n\n"
        "An automatic gearbox with four speeds came first, then one with five from the middle of 2000. The Aristo was the car Japanese buyers chose when they "
        "wanted speed and comfort in one package. The turbo engine was a Japanese choice; abroad the GS came with a naturally aspirated six or a V8." },
    { "caldina_gt_four_02",
        "A turbocharged all-wheel-drive wagon from 2002, tuned hard at the Nurburgring and meant for drivers who wanted a sports car with a big trunk.",
        "The Caldina began as a plain wagon built on a Corona sedan. For the third generation in 2002 Toyota threw out that idea. The brief was a touring "
        "machine, a wagon with sport in its name, and the result was a low, sharply cut body on a platform shared with the Premio sedan.\n\n"
        "The GT-Four takes its name from the Celica rally cars. A turbocharged 2.0-liter four-cylinder sends about 256 horsepower to all four wheels. The top "
        "version, the N Edition, is named for the Nurburgring, where the chassis was tuned, and it adds a Torsen limited-slip differential, a sequential "
        "automatic gearbox and Recaro seats. That was unusual attention for a Toyota wagon in those days.\n\n"
        "It is quick and very sure-footed in the wet, and nothing about it feels like a family hauler until you open the tailgate. The Caldina was cut short in "
        "2007, but fans of fast wagons, in Japan above all, still remember it fondly." },
    { "carina_ed_20x_4ws_89",
        "A pillarless four-door hardtop from 1989, only 51.7 inches high, with four-wheel steering on this one. Toyota built it for people who wanted a coupe "
        "and needed doors.",
        "Toyota noticed that some buyers wanted a coupe and had to settle for a sedan once they had a family. The Carina ED was the answer. It has four doors "
        "but looks like a coupe, with no pillar between the front and rear windows and a roof so low that few four-doors anywhere sat flatter. It was a "
        "compromise made for Japan's boom years, when a good-looking car was an easy sale. ED was short for Exciting and Dressy.\n\n"
        "The chassis comes from the Celica, with struts at all four corners and a 2.0-liter twin-cam engine under the hood. This version is the one with "
        "four-wheel steering, a system that turns the rear wheels as well, working in two modes. At low speed they move against the fronts to tighten the "
        "turning circle, and at higher speeds they move with them to keep the car steady.\n\n"
        "The back seat was cramped for anyone large, which did not seem to matter. The ED sold well to young drivers and to their parents who wanted a car with "
        "doors. It kept alive the fashion for low four-door hardtops that the first Carina ED had started in 1985." },
    { "celica_1600gt_70",
        "Toyota's first Celica of 1970, a small coupe with a twin-cam engine, nicknamed Daruma by Japanese owners after a round, roly-poly toy that always "
        "stands back up.",
        "Mustang-style marketing came to Japan in December 1970, when Toyota launched the Celica and called it a specialty car. Buyers could mix three body "
        "styles with eight interiors, like ordering from a menu. The idea came from America, where Ford had shown that a sporty body on ordinary parts would "
        "sell by the thousand. The Celica shared its underpinnings with the Carina sedan.\n\n"
        "The 1600GT sits at the top of that menu. Its 1.6-liter four-cylinder has two overhead camshafts and a pair of Solex carburetors, and it makes about "
        "115 horsepower, a good number for the early 1970s. The suspension uses struts at the front and a four-link layout at the rear, and the chassis is "
        "stiff enough that the car works well on the highway and on a winding road.\n\n"
        "The long nose, short tail and round shape made the Celica instantly popular, and the 1600GT was the one that sports-minded drivers wanted. It was soon "
        "joined by a stiffer GTV, and by a hatchback body in 1973 with bigger engines. The name has lasted for more than three decades." },
    { "celica_2000gt_four_86",
        "The first all-wheel-drive Celica, built so that Toyota could go rallying in the World Rally Championship. Its turbocharged 2.0-liter engine drove all "
        "four wheels.",
        "The Celica of the mid-1980s turned from rear-drive to front-drive, and a few years later Toyota wanted a version that could win rallies on gravel and "
        "snow. The answer was the GT-Four. It was built in numbers sufficient to satisfy the rules of Group A, which meant that any customer could walk into a "
        "dealer and buy the car that was about to run on the stages.\n\n"
        "Its engine is the 3S-GTE, a turbocharged 2.0-liter four-cylinder with an intercooler. A center differential shares the power between the front and "
        "rear axles, so the car pulls away with confidence on a slippery surface. The suspension is struts at all four wheels, which is simple but works. It is "
        "a heavier car than the front-drive Celica, and it feels it, but the grip is a revelation.\n\n"
        "Toyota Team Europe developed the rally version, and in 1990 Carlos Sainz won the drivers' championship in a Celica of this generation. It was Toyota's "
        "first drivers' title." },
    { "celica_2000gt_r_86",
        "In 1985 the Celica switched to front-wheel drive. The GT-R was the sporty one of the line, with a twin-cam 2.0-liter engine and a liftback body.",
        "Early Celicas drove their rear wheels, with a body that was long in the nose and short at the tail. The model of 1985 took the other route. The engine "
        "went crosswise, the drive went to the front wheels, and the body became a smooth wedge with a low nose. Toyota had decided that front-drive would be "
        "the way forward for sports coupes, since it packaged better and left more room inside.\n\n"
        "The 2000GT-R sits at the top of the normal range. The 3S-GE engine is a 2.0-liter four with twin cams and 16 valves, and it is lively and smooth. "
        "Struts hold up all four corners. For its day this was a sharp-handling, well-built coupe, and it was a hit with young drivers in Japan.\n\n"
        "The turbocharged all-wheel-drive GT-Four of the same generation got the rally glory, but the GT-R was the car most people could afford when they "
        "wanted the quick one, and it was easier to live with on an ordinary road." },
    { "celica_gt_four_rc_91",
        "The GT-Four RC was a road car built to qualify the Celica for the rally stages. It had a bigger intercooler, extra vents and a lot of boost.",
        "Under the rules of Group A rallying a maker had to sell a minimum number of cars to the public before it could race them. The Celica GT-Four RC, for "
        "Rally Competition, was Toyota's solution for its fifth-generation car. It was made in a limited series so that the rally team could use the parts.\n\n"
        "The engine is the 3S-GTE, a turbocharged 2.0-liter four-cylinder, tuned harder than in the ordinary GT-Four. The drive is shared between front and "
        "rear axles by a center differential. Outside, the aluminum hood has a large opening to let the hot air escape from the intercooler, and the whole car "
        "is set up to be a basis for the competition machine.\n\n"
        "The ST185 was the car behind three straight title years. Carlos Sainz took the drivers' crown in 1992, Juha Kankkunen in 1993 and Didier Auriol in "
        "1994. In 1993 Toyota also became the first Japanese maker to win the manufacturers' title. The RC is the car you could buy that belonged to that "
        "story." },
    { "celica_gtr_4ws_91",
        "The fifth-generation Celica, from 1989, was round and smooth. This GT-R has a twin-cam engine, front-wheel drive and a four-wheel steering system.",
        "For the Celica of 1989, Toyota rounded off every edge. The nose was low and wide, the headlights were hidden behind a dark panel that looked like a "
        "visor, and the cabin grew bigger. The chassis was stiffened and engineered to carry a larger range of engines, from the family four-cylinder to a "
        "turbocharged all-wheel-drive GT-Four.\n\n"
        "The GT-R sits in the middle of the range. It uses the 3S-GE, a 2.0-liter four-cylinder with twin cams and 16 valves, which makes roughly 160 "
        "horsepower and revs happily. Only the front wheels are driven. On this car the four-wheel steering helps in two ways. At low speed the rear wheels "
        "turn a little against the fronts to tighten corners, and at high speed they turn the same way to give extra stability.\n\n"
        "Four-wheel steering was a fashion in Japan around 1990. It makes a car feel unusually eager to change direction. The ST183 is not as famous as the "
        "rally cars of the same body shape, but it was a handsome, quick road coupe that has aged well." },
    { "celica_st185_wrc_95",
        "Toyota Team Europe's rally Celica of 1992 to 1994. A turbocharged four, all-wheel drive, three drivers' titles in three years and two manufacturers' "
        "crowns.",
        "Toyota had spent several seasons learning how to rally before the ST185 appeared. Its predecessor, the ST165, had already won a drivers' title. The "
        "new car grew out of the road-going GT-Four RC, and you can see the work in the enlarged grille and the large outlets cut in the hood for hot air.\n\n"
        "The engine is the 2.0-liter 3S-GTE four-cylinder, with a larger turbocharger and an intercooler. Power reaches all four wheels through a center "
        "differential. The engineers also attacked turbo lag, adding an anti-lag system that kept boost up when the driver lifted, so the car was easier to "
        "place on loose surfaces.\n\n"
        "Carlos Sainz took the drivers' title in 1992. Juha Kankkunen followed in 1993, the year Toyota took its first manufacturers' crown, the first for a "
        "Japanese maker. Didier Auriol won the drivers' title in 1994 and the manufacturers' title went to Toyota again." },
    { "celica_wrc_95",
        "Toyota's rally Celica of 1995, a new design that won a round in its first season, then lost all its points and took Toyota out of the championship.",
        "The ST185 had brought Toyota five world titles in three years. The ST205 that followed had better weight distribution, with a longer wheelbase and a "
        "wider track, and improved aerodynamics. On paper it was a clear step forward. It was planned for the 1994 season, but did not make its debut until "
        "1995.\n\n"
        "It started well. Didier Auriol won the Tour de Corse in the fourth round, and for much of the early part of the year the Celica fought with the Subaru "
        "Impreza for the lead. But the car was not reliable. It suffered with recurring suspension problems that meant Toyota Team Europe struggled to collect "
        "points in a steady way.\n\n"
        "Then came the Catalunya Rally. Officials found that the turbocharger's intake restrictor on the cars did not meet the rules, and Toyota lost all its "
        "points for the season. The FIA banned the team from the championship for a year. The ST205 never completed another season in the championship. It left "
        "a memory of a fast car and a real scandal." },
    { "celica_ss2_97",
        "The sixth-generation Celica, from 1993, with wide, round headlights and a sharp 2.0-liter twin-cam engine. The SS-II is the sporty front-drive model.",
        "After the smooth shape of the fifth-generation car, the sixth Celica of 1993 was a surprise. The retractable headlights were gone, replaced by four "
        "large round ones, and the body was wider than before at 68.8 inches. The rest of the car followed the same strong, aggressive theme, and the interior "
        "was well made and sporty.\n\n"
        "The SS-II uses the 3S-GE, a 2.0-liter four-cylinder with twin cams and 16 valves. By 1997 it made close to 200 horsepower and revved eagerly to a high "
        "limit. An option for the SS-II was Toyota's Super Strut front suspension, a front design meant to keep the tire flatter on the road in a corner. The "
        "turbocharged, all-wheel-drive GT-Four stood above it in the range, and a convertible joined in.\n\n"
        "Rally fans remember the ST205 of the same body, but the SS-II is the Celica most people could use every day. It handles well, it is quick on a winding "
        "road and it has the kind of engine that sounds better the harder you drive it. The shape has aged better than many from the early 1990s." },
    { "celica_ss2_99",
        "The seventh-generation Celica of 1999, drawn in California, with a wedge profile and a 1.8-liter engine that wakes up at high revs. Many call it the "
        "best-handling Celica.",
        "By the end of the 1990s the Celica had grown heavy and expensive. For the seventh generation Toyota's phrase was return to the sports specialty, which "
        "meant a smaller, lighter car that looked back to earlier Celicas but used modern parts. The shape came from CALTY, Toyota's design studio in Southern "
        "California. The headlights are tall triangles, the profile is a deep wedge and the cabin has a layout built around the driver and passenger equally. "
        "The rear seats are a courtesy for anyone under six feet.\n\n"
        "The SS-II is the sporty one. Its 1.8-liter four-cylinder engine has VVTL-i, a system that changes both the timing and the lift of the valves, and it "
        "makes about 190 horsepower. Below the switchover it is quiet and gentle, and above it the engine sings. A six-speed manual and Toyota's Super Strut "
        "front suspension are part of the package.\n\n"
        "It drives its front wheels only, and yet reviewers praised its balance. The car is light, the steering is quick and the chassis is willing to turn in "
        "hard. It stayed in production until 2006 and was the last Celica Toyota built." },
    { "trd_celica_sportm_00",
        "A Celica tuned by Toyota's own motorsport arm, with a body kit and a tight chassis but almost no more power. It aims to make an everyday car sharper.",
        "Modellista is one of Toyota's own tuning brands, and for this Celica it worked with TRD, the company's racing division. The engineers did not chase "
        "horsepower. They worked on the way the car moves, which is what most drivers actually notice, and added a body kit with a new front bumper and a rear "
        "wing designed to improve stability at speed.\n\n"
        "The engine stays as the standard 1.8-liter, with a freer-flowing exhaust that gives about nine more horsepower. The body shell was strengthened so "
        "that it twists less, and the engineers tuned the springs and dampers of the standard suspension to their limit. They did not add height adjustment, "
        "because the Celica's front suspension is hard to adjust. A short-throw shift lever finishes the car.\n\n"
        "The result is a front-drive coupe that feels a little like a rear-drive one. It turns in cleanly and is predictable at the limit, with no tricks. It "
        "is the kind of car that makes sense to someone who drives on winding roads on weekends and wants Toyota's own parts instead of the parts of a small "
        "tuning shop." },
    { "celica_xx_2800gt_81",
        "The Celica XX of 1981 was a long-nosed coupe with a straight-six and pop-up headlights. Abroad it became the Supra, and so it is the Supra's ancestor.",
        "In 1978 Toyota gave its Celica a bigger sibling. It stretched the nose to fit an inline-six and called the result the Celica XX. Abroad it was the "
        "Supra. The 1981 car was the second one, and it is said that the XX in the name was chosen to take on the popularity of Nissan's Fairlady Z.\n\n"
        "The design is angular, with pop-up headlights set in a long, low nose and a short rear deck. Toyota had a working relationship with Lotus at that time "
        "and the car does look a bit like a Lotus of the period. The 2.8-liter DOHC straight-six makes about 170 horsepower, and the suspension is struts in "
        "front with semi-trailing arms at the back, the same layout as the Soarer but retuned for better control.\n\n"
        "Over the next years the XX got more power. A turbocharged 2.0-liter followed in 1982 and an intercooler was added later. The car carried on after the "
        "regular Celica changed to front-wheel drive in 1985, and kept going as the high-class sporting choice. It was the first step along the road that ended "
        "with the Supra of the 1990s." },
    { "levin_bzr_98 trueno_bzr_98",
        "A front-drive coupe with the last great 1.6-liter 20-valve Toyota engine, which revs to nearly 8,000 rpm. Levin and Trueno are one car sold under two "
        "names.",
        "For decades the Levin and the Trueno were the sporting coupes in the Corolla family, and the AE86 of the 1980s made their name. In 1987 the line went "
        "front-drive, but Toyota kept the little 4A-GE engine alive. This is the last big version, from the 1995 generation, in its BZ-R trim.\n\n"
        "The engine is a 1.6-liter four-cylinder with five valves per cylinder and twin cams, making about 165 horsepower and spinning past 7,500 rpm. In a "
        "light car, that is a lot of fun. The BZ-R was the sportiest version of the pair, a light two-door coupe that suited anyone who liked revving an "
        "engine.\n\n"
        "Toyota sold the same car through different dealer channels. The Levin went to the Corolla stores and the Trueno to the Sprinter stores, which is why "
        "Japan had two names for it. The 4A-GE was dropped when this generation ended in 2000, and with it went one of Toyota's best-loved small engines." },
    { "runx_z_aero_tourer_02",
        "A Corolla hatchback from 2001 that Toyota meant for younger buyers. The Z version has the 2ZZ engine, which gets rowdy above 6,000 rpm, and a "
        "six-speed gearbox.",
        "The Corolla had a problem around 2000. Its buyers were getting older, and young drivers saw it as a car for their parents. Toyota redesigned it from "
        "top to bottom, and for the hatchback it made two names, Runx and Allex, one for each of its dealer chains in Japan. In Europe the same car was just "
        "called Corolla.\n\n"
        "Most Runx models are sensible hatchbacks with small engines. The Z is a different animal. Its 1.8-liter 2ZZ-GE engine has VVTL-i, a mechanism that "
        "changes valve lift as well as timing, and it makes 187 horsepower. A six-speed manual was available. The Aero Tourer name means a body kit, which "
        "makes it look lower and wider.\n\n"
        "Under 6,000 rpm the 2ZZ is docile. Over it the cams switch and the engine changes character, with a different noise and a hard push to the redline. "
        "With a stiff body and good steering, the car drives like a European hot hatch, which was the aim." },
    { "corolla_wrc_98",
        "Toyota's rally car of 1998 and 1999: a compact Corolla body with the old Celica's turbo engine, an X-Trac sequential gearbox and a manufacturers' "
        "title.",
        "After its Celica was banned in 1995, Toyota stayed out of the World Rally Championship for some time. The Corolla WRC was its way back. It took the "
        "3S-GTE, the 2.0-liter turbocharged four from the Celica rally car, and put it in the small body of the European Corolla. It sent the power to all four "
        "wheels through an X-Trac six-speed sequential gearbox.\n\n"
        "The car did some testing in 1997 and ran its first event in Finland. In 1998 it was a full season, and it began with a win at Monte Carlo for Carlos "
        "Sainz. He finished second in the drivers' championship and Toyota was second among the makes. For 1999 the weight distribution was reworked and the "
        "car was made more reliable.\n\n"
        "That year it won few rallies, but it scored points almost every time out and took the manufacturers' title. Toyota then left the World Rally "
        "Championship to prepare for Formula 1, so the Corolla WRC finished as a champion after only two full seasons." },
    { "castrol_supra_00",
        "Tom's ran this Supra in the GT500 class in 2000. The rules had just been tightened, and it was the last car Masanori Sekiya drove before retiring.",
        "Tom's is Toyota's semi-works tuner. The team began in the Japanese GT series in 1994, moved up to the top GT500 class with a Supra the next year and "
        "took the championship in 1997. By 2000 it was on Michelin tires, as it was in touring car racing, and the combination had been quick from the start.\n\n"
        "The car is a Supra with the road car's silhouette over a purpose-built racing chassis. Toyota took ideas from its rally program, including a fresh-air "
        "intake system, and it developed a cooling and water-injection system for the turbocharged four-cylinder engine, so that it made more power and used "
        "less fuel. That was a real advantage in a series where pit stops decide races.\n\n"
        "Then the rules changed. In 2000 the JGTC curbed some of the advantages and the Supra struggled with its aerodynamic settings and ran into problems "
        "nobody had expected. It was Sekiya's last season. Sekiya was a Le Mans winner from 1995, and when he stopped driving at the end of 2000 this was the "
        "car he finished with." },
    { "castrol_supra_01",
        "The 2001 Tom's Supra: lighter, stiffer, with a fresh engine and aero set up for each track. It scored points in every round but never quite won.",
        "For 2001 the Tom's team changed a lot. Masanori Sekiya, who had retired from driving, became team director, and Takeshi Tsuchiya and Takuya Kurosawa "
        "took the seats. It was the third year on Michelin tires, and the team had learned much about how to make them work in all the weather a season could "
        "provide.\n\n"
        "The race car was developed hard. The turbocharged four-cylinder gained fuel economy and torque low in the rev range, and the body was made lighter and "
        "stiffer, so that the car would suffer less when it had to carry the extra weight that the series gives to its leaders. The team also tried a different "
        "aerodynamic setup for each circuit, a lot of work for a car with strict rules.\n\n"
        "The result was a Supra that was consistent and that scored in every round. Its best finish was fifth, at Twin Ring Motegi in the fifth round. That was "
        "enough to be a contender but not enough to win, and the title went to another Supra, the Cerumo car. Racing often rewards the car that finishes just "
        "ahead, and in 2001 that car was somebody else's." },
    { "denso_supra_00",
        "Sard's Supra, a private team's entry in the GT500 class with Yokohama tires. It qualified well and could not turn that into points, so it finished the "
        "year twelfth.",
        "Sard has a long history in Japanese racing. Its name is well known in Japan, since it was the first private Japanese outfit to start at Le Mans, and "
        "it has run the JZA80 Supra in the JGTC since the first car appeared. The Denso car was the team's entry for 2000.\n\n"
        "For years Sard fitted its cars with Dunlop tires. After an earthquake in western Japan in 1995 Dunlop reduced its racing program, and Sard moved to "
        "Yokohama in 1997, which left it as the only Supra team on that brand. With a single car the team had little data to improve the tires. In 2000 "
        "Tsuchiya Engineering also ran a Supra on Yokohamas, and development finally sped up.\n\n"
        "For a while it looked like the problem was solved. The team qualified second and took second in the final practice session at Fuji. But the results "
        "never came together over a full season, and it could not score points consistently. It finished twelfth in the standings." },
    { "esso_supra_01",
        "A JGTC GT500 Supra from 2001, one of several Toyotas that carried the road car's name into Japan's biggest GT series. Its rivals were Nissan and "
        "Honda.",
        "The Japan Grand Touring Championship was the top GT series in Japan, with cars raced on the country's best-known circuits. Its GT500 class brought "
        "together Nissan's Skyline GT-R, Honda's NSX and Toyota's Supra, which were all built from road car shapes but changed underneath until little remained "
        "of the originals. Toyota's entry was the Supra.\n\n"
        "The rules were built to even out the field. The cars had limits on engine air flow, a minimum weight, and a system that added extra weight to the cars "
        "that won races. That meant the best teams were those that could be fast without being the quickest in every round, because they had to carry ballast "
        "the next time. Teams also chose their tires with care, since the tire makers competed.\n\n"
        "Driving this Supra is a lesson in what these cars are like. It is big, loud and heavy compared to a road car, with a stiff chassis and a large wing. "
        "It does not forgive clumsy braking, but if the driver is smooth, a Supra of this kind sticks to the road in fast corners as well as any rival." },
    { "gt_one_race_99 gt_one_race_exxon_99",
        "Toyota's Le Mans car of 1998 and 1999, built in Germany by the rally team. Its best result was second overall at Le Mans in 1999, with an all-Japanese "
        "crew.",
        "Toyota had not been to Le Mans for years when it returned in 1998. It gave the job to Toyota Team Europe in Cologne, the group that ran its rally "
        "cars, and not to its engineers in Japan. The designer was Andre de Cortanze, who had drawn the Peugeot 905 that won Le Mans in 1993.\n\n"
        "The car, the TS020, is low and slippery. Behind the cockpit sits a 3.6-liter V8 with two turbochargers, a descendant of Toyota's earlier endurance "
        "engines. At Le Mans in 1998 it was quicker than its rivals, yet mechanical trouble and an accident wrecked its chance of winning.\n\n"
        "In 1999 three cars started. Two of them did not finish, and the third, shared by Katayama, Suzuki and Tsuchiya, ran on to second place behind a BMW. "
        "The car was then retired, and Toyota left Le Mans to start work on Formula 1." },
    { "mrs_sedition_99 mrs_vedition_02",
        "A small mid-engine roadster that Toyota launched in 1999. It is light, has no power to spare, and asks for a driver who enjoys cornering more than "
        "straight lines.",
        "The previous MR2 had grown into a fast and fairly heavy coupe. By the end of the 1990s that kind of car had gone out of fashion, and Toyota went the "
        "other way. The MR-S was designed as a plain open two-seater, with a modest engine, a rear-drive layout and weight as close to nothing as the company "
        "could manage. The MR in the name is the old Midship Runabout of the MR2.\n\n"
        "The 1.8-liter four-cylinder engine sits behind the seats and sends about 138 horsepower to the rear wheels. That is little by sports car standards, "
        "but the car weighs under a ton, so it moves quickly enough, and the engine sounds good when it is worked hard. The soft top folds away in a moment. "
        "There is hardly any trunk, but there is a lot of fun for the money.\n\n"
        "Reviews at the time said that the MR-S was missing the punch of the cars that came before it, and that was probably fair. Still, it steers with great "
        "precision and responds to small movements of the wheel and the throttle. Many enthusiasts consider it an underrated car." },
    { "mr2_spyder_us_99 mr2_spyder_v_us_02",
        "Toyota's small mid-engine roadster as sold in America, where it kept the MR2 name and went up against the Mazda Miata on price and on fun at the "
        "wheel.",
        "America had liked the earlier MR2 coupes, and when Toyota replaced them it kept the name. In the United States the roadster went on sale for the 2000 "
        "model year as the MR2 Spyder. At home it was the MR-S. American buyers got the same car under the old name, in a market where small roadsters had "
        "mostly come from Mazda.\n\n"
        "The car carries its 1.8-liter engine behind the seats and its drive goes to the rear wheels. The engine makes about 138 horsepower, which sounds "
        "modest until you remember that the whole car weighs about 2,200 pounds. Handling is the point: it turns in eagerly, grips well and stays balanced. The "
        "top folds by hand. There is room for two people and a small bag, and no more.\n\n"
        "It was sold in the United States through the middle of the 2000s. It was never the fastest roadster on the market. Its fans say that a light car with "
        "an engine behind the driver is a better teacher than any amount of power, and they have a point." },
    { "mr2_1600_g_86",
        "Toyota's first mid-engine sports car, from 1984, and Japan's first mass-produced one. A cheap, light two-seater with the engine of the AE86 Corolla "
        "sitting behind the seats.",
        "Toyota showed a mid-engine concept at the Tokyo Motor Show in 1983. Nobody could tell how serious it was. But crowds liked it so much that production "
        "followed within a year. The name stood for Midship Runabout 2-seater, and the AW11 became the first mid-engine car that a Japanese maker had "
        "mass-produced.\n\n"
        "The recipe was short. The 1.6-liter twin-cam four-cylinder engine from the AE86, called the 4A-GE, sits sideways behind the seats and drives the rear "
        "wheels. The body is small and sharp-edged, and the whole car weighs about 2,200 pounds. Lotus helped tune the handling, and the car rewards drivers "
        "who keep their speed through the corners.\n\n"
        "Young drivers loved it. It looked like something drawn for a comic book, with its wedge nose and stubby tail, and it was cheaper than a European "
        "alternative. The AW11 was a small success in America too. The 1600 G is the version that most people came for: no supercharger, no frills, and an "
        "engine that sounds fine at 7,000 rpm." },
    { "mr2_1600_glim_sc_86",
        "The AW11 MR2 with a supercharger, added in 1986. It gave the little mid-engine coupe a lot more punch, and the G-Limited trim added comforts.",
        "The first MR2 had a fine chassis and not quite enough power. In 1986 Toyota gave it a fix, a supercharged 1.6-liter engine, and the car suddenly felt "
        "like a proper small sports car. The AW11 was by then well known as a cheap, light, rear-drive and mid-engine coupe, and the supercharger did not "
        "change that story, it just made it quicker.\n\n"
        "The engine is the 4A-GZE, a twin-cam four-cylinder with a Roots-type supercharger blowing into it. It makes roughly 145 horsepower and builds speed "
        "smoothly from low revs. The motor sits behind the seats and drives the rear wheels through a five-speed manual gearbox. G-Limited is the "
        "better-equipped end of the range, with extras inside.\n\n"
        "Drivers soon found that the car needed careful treatment when the grip ran out. The engine is behind the seats, so it can swing out suddenly if you "
        "lift off the throttle in a corner. Learn that, and the supercharged MR2 is a tool of immense pleasure on a country road." },
    { "mr2_glimited_97",
        "The second MR2, the SW20, in its last years, with the naturally aspirated 2.0-liter engine. A mid-engine coupe with a small-Ferrari look and the "
        "gentler way into the car.",
        "When the second MR2 appeared in 1989 it was bigger than the first and aimed at a wider public. Toyota raised the power to match, and the AW11's "
        "1.6-liter engine gave way to a 2.0-liter four-cylinder, the 3S-GE. People often compared the styling to a small Ferrari, and the comparison suited it.\n\n"
        "The G-Limited has the naturally aspirated 3S-GE behind the seats, and in the last versions it gained variable valve timing and about 200 horsepower. "
        "The early cars had a problem: the extra weight and power made them tricky near the limit, and many drivers found the back end loose. Toyota revised "
        "the chassis in 1991 and kept improving it, and by 1996 anti-lock brakes and a limited-slip differential were standard.\n\n"
        "The last cars are the most refined of the line. With the engine behind the driver and a light, stiff body they are a joy on a twisty road, and the "
        "naturally aspirated car is the easier one to live with. The SW20 sold well in Japan and in America into the mid-1990s. Production stopped in 1999 and "
        "the MR-S took over." },
    { "mr2_gts_97",
        "The turbocharged SW20 MR2: a 2.0-liter 3S-GTE with about 245 PS behind the seats. It is quick, narrow-margin fun for a driver who respects the "
        "throttle.",
        "Toyota wanted the second MR2 of 1989 to reach a wider public, so it made the car bigger and raised the power. The turbocharged version came with it, "
        "and it was this car that made the SW20 a serious performance machine. The styling was often compared to a small Ferrari.\n\n"
        "The GT-S has the 3S-GTE, a turbocharged 2.0-liter four-cylinder, in its late form at about 245 PS. The early cars had a reputation for loose, tricky "
        "handling near the limit, so Toyota revised the chassis in 1991 and kept improving it. By 1996 a limited-slip differential and anti-lock brakes were "
        "standard.\n\n"
        "A mid-engine turbo car wants a smooth driver. Brake in a straight line, turn in cleanly and add throttle gently, and it rewards you. The SW20 also "
        "raced: it dominated the GT300 class of Japan's GT series for years before the MR-S took over in 1999, when the road car ended too." },
    { "mtr_gmv_04",
        "A concept Toyota showed at Geneva in 2004 for use in Gran Turismo 4. A fuel cell feeds electric drive to all four wheels, and it was meant for the "
        "circuit, off-road and other courses.",
        "MTRC stands for Motor Triathlon Race Car. Toyota showed it at the Geneva Motor Show in 2004 and made it for Gran Turismo 4, so it is a concept with a "
        "game for a home, not a model you could order. The idea behind it is a triathlon of surfaces: one car that can race on a circuit, then take on off-road "
        "courses and other kinds of ground.\n\n"
        "The power source is a fuel cell, which makes electricity from hydrogen and sends it to electric drive at the four wheels. Electric motors deliver "
        "their pull the moment the pedal moves, and four driven wheels help on loose ground. Toyota did not publish the sort of full specification a road car "
        "gets, so none is claimed here.\n\n"
        "Because it exists as a concept and a game car, there is no racing record to quote. In the game it is a car to try on very different courses, and it "
        "rewards a driver who is smooth with the controls. It also shows how Toyota imagined clean power in racing in 2004." },
    { "prius_g_02",
        "The first Prius, on sale in Japan from late 1997, was the world's first mass-produced hybrid car. A gasoline engine and an electric motor share the "
        "driving.",
        "Toyota started to work on a more fuel-efficient car in the early 1990s and decided that a new kind of power train was the answer. The Prius went on "
        "sale in Japan in December 1997. It was the first hybrid built in large numbers.\n\n"
        "The engine is a 1.5-liter four-cylinder, helped by an electric motor. At low speeds the motor pulls the car alone, in normal driving the engine does "
        "the work, and under hard acceleration the two work together. When the driver brakes or lifts off, the motor becomes a generator and puts energy back "
        "into a battery. There is no ordinary gearbox. A set of planetary gears blends the power from both sources.\n\n"
        "The result feels odd at first, because the engine speed and the road speed do not seem to match, and the car coasts in silence at a traffic light. But "
        "it saved a great deal of fuel. The first Prius was slow and rather plain, yet it started a movement that made hybrids common on the world's roads." },
    { "prius_g_touring_03",
        "The second-generation Prius of 2003, a five-door hatchback with a stronger hybrid system. The Touring Selection has tuned suspension for a sportier "
        "feel.",
        "By 2003 the first Prius had proven the idea, and Toyota set out to improve it in every way. It redesigned the car from the ground up, making it larger "
        "and more rigid, with a five-door hatchback body in place of the older four-door sedan. The system was named Hybrid Synergy Drive.\n\n"
        "The engine is a 1.5-liter four-cylinder, modified to reduce friction, making about 75 horsepower. The electric motor runs at 500 volts and produces "
        "roughly one and a half times what the first generation's did, 50 kilowatts, and Toyota said the two together matched a 2.0-liter engine. With a "
        "charged battery the car can run on electricity alone for a short distance at low speed.\n\n"
        "Inside it looks like something from a different decade. The instruments sit in the middle of the dash and the shift lever is a small electronic "
        "switch, not a stick. The Touring Selection adds suspension tuning that makes the Prius a little more fun to steer. It is happiest in city traffic, "
        "where the motor does much of the work." },
    { "rsc_tmv_01",
        "A concept car from Toyota's Californian studio in 2001. RSC stands for Rugged Sports Coupe, which means a rally-car look on a raised coupe body.",
        "Toyota wanted to know what people might want from the sports cars of the future, and in 2001 it showed this as an experiment at the Tokyo Motor Show. "
        "Its designers at CALTY, the company's studio in California, took ideas from the World Rally Championship and tried to build a coupe that could go "
        "anywhere.\n\n"
        "The body is a muscular two-plus-two coupe with a high ride height, wide blister fenders at the front and the rear, and large 19-inch wheels. It sits "
        "on the same wheelbase as the five-door RAV4 of the day, but it looks much more aggressive. The interior is almost bare, in the manner of a rally car, "
        "with bucket seats, four-point belts and a sequential shifter next to the steering wheel.\n\n"
        "It was a show car, not a product, and Toyota did not say much about the engineering. Nothing like it went into production, and it stayed an idea about "
        "what a sports car could be if it left the pavement behind." },
    { "rsc_tmv_lm_01",
        "The RSC concept turned into a desert rally raid car, with the engine of the Celica rally car, all-wheel drive and long-travel suspension. A machine "
        "the game imagined.",
        "The RSC began as a styling exercise by Toyota's design studio in California, but it looks so much like a rally car that it was only a short step to "
        "make it into one. This version appears in the game as a rally raid car, the sort of machine that crosses the desert in the Paris-Dakar Rally.\n\n"
        "It borrows its mechanical parts from the Celica rally car. The engine is a turbocharged 2.0-liter four-cylinder, and the power goes to all four wheels "
        "through a conventional center differential. The suspension has a high ride height, with reinforced arms, springs and dampers to take the shocks of "
        "rough ground, and the car sits on large 19-inch wheels.\n\n"
        "It is not a car that raced in real life, so there is no record to list. What it gives you is a wide, tall-riding coupe that can cross rough ground at "
        "speed. A good tester for anyone who likes to slide a car on gravel." },
    { "sera_92",
        "The Sera was a small Toyota coupe with a glass canopy and doors that swing up. Toyota built it from 1990 almost exactly as it had been shown as a "
        "concept.",
        "Toyota showed a concept car in the late 1980s with doors that opened upward and a roof made nearly all of glass. It got such a good reception that the "
        "company decided to build it. The Sera went on sale in March 1990, with the design almost untouched, which is rare.\n\n"
        "The doors are the first thing you notice. They swing upward like a pair of wings. The cabin is wrapped in curved glass, and the shape came from a new "
        "hydraulic forming process. Underneath it is simple. The floor comes from the Starlet, and the engine is a 1.5-liter four-cylinder of about 108 "
        "horsepower, with struts in front and a lighter beam axle behind.\n\n"
        "The car is small, just over 150 inches long, but it seats four. It was never a fast car, and the glass makes it very warm in summer. But owners love "
        "it, and since production ended in 1995 it has become a cult favorite. Few Japanese cars have ever had doors like a supercar on so small a body." },
    { "soarer_25gtt_97",
        "The third-generation Soarer, a rear-drive grand tourer with a twin-turbo 2.5-liter six. It was drawn in California and sold abroad as the Lexus SC.",
        "Toyota had long sold the Soarer in Japan as a plush coupe for people with money. In 1991 it decided the time had come to sell a luxury sports coupe in "
        "America too, and it designed the third generation with that market in mind. The body grew in length and width, and the styling was done at CALTY, "
        "Toyota's studio in California. The nose has no grille, and the headlights are large and fixed. In the United States it was the Lexus SC.\n\n"
        "The 2.5GT-T uses the 1JZ-GTE engine, a 2.5-liter twin-turbo straight-six that makes 276 horsepower, which was the top figure Japanese makers agreed to "
        "at that time. A five-speed manual gearbox was offered. Double wishbones at all four corners support the body, and on the turbo car an electronic "
        "system called TEMS could vary the stiffness of the dampers with the road.\n\n"
        "This is a calm, silky car that gets up to speed without fuss. It was less sharp than the Supra but much more comfortable, and in Japan it stayed "
        "popular until it was replaced in 2001. By the time this 1997 car was on sale, its smooth shape was already a few years old and had aged well." },
    { "soarer_430scv_01",
        "The fourth Soarer, from 2001, a luxury coupe with a metal roof that folds away. It carried a 4.3-liter V8 and was sold in America as the Lexus SC 430.",
        "By 2001 the Soarer's main customers were in North America, so Toyota made a car for them. The Lexus SC 430 got a retractable hard top, which meant it "
        "could be a closed coupe on cold mornings and an open car on warm evenings. The styling was the work of the designer Sotiris Kovos, and opinion on it "
        "was divided.\n\n"
        "The engine is a 4.3-liter DOHC V8 with variable valve timing, giving about 280 horsepower in Japan and a little more in the American version. A "
        "five-speed automatic gearbox with a system that learns the driver's habits sends power to the rear wheels. The suspension uses double wishbones at "
        "both ends, and the body was strengthened to cope without a fixed roof.\n\n"
        "Wood and leather are everywhere inside, and there is a long list of safety gear. Purists complained that the suspension was tuned too soft for a "
        "sports car. It is a car to cruise in, with the roof open and the stereo on. The Soarer moved away from the sports coupe it began as and became a "
        "boulevard cruiser." },
    { "sports_800_65",
        "Toyota's first sports car, the Sports 800 of 1965, was a tiny, light two-seater with a flat-twin engine and a removable roof. Japanese fans called it "
        "Yota-Hachi.",
        "Toyota already made family cars when it decided to build a sports car, and it did it as cheaply and simply as it could. It took a lot of parts from "
        "the Publica, its smallest sedan, and built a low, short body on that base. The result was a car of just 141 inches in length, and it appeared in 1965. "
        "Japanese enthusiasts nicknamed it Yota-Hachi, which means Toyota Eight.\n\n"
        "The engine is a 790 cc air-cooled flat-twin, with two carburetors and about 44 horsepower. That does not sound like much, but the car weighs only "
        "about 580 kilograms, and so it can reach almost 100 miles per hour, which is what some cars with 1,500 cc engines manage. The Publica's wide track and "
        "the low center of gravity give it sharp turn-in and balanced, friendly handling. The roof panel lifts out, making it the first Japanese car with that "
        "kind of targa top.\n\n"
        "It was a rival to Honda's small sports cars, the S600 and S800, and the two fought on both the road and the track. The Honda had the bigger and more "
        "highly strung engine. The Toyota answered with its lightness, which made up for much of what its engine lacked." },
    { "starlet_granza_v_97",
        "A small turbocharged hatchback of the mid-1990s with a 1.3-liter engine and a switch to tame its power. It was the quickest Starlet and the last one "
        "Toyota built.",
        "The Starlet had been Toyota's cheap entry-level car since 1973, and the fifth one arrived in 1995. Most of the range was sensible, but the Glanza was "
        "the sporty three-door, and the Glanza V was the quickest. It replaced the older Starlet GT as the hot one, and it was the last of its name.\n\n"
        "Its engine is the 4E-FTE, a 1.3-liter four-cylinder with a turbocharger, making about 133 horsepower. For a car that small, that is a lot. It was fast "
        "enough that Toyota fitted a low mode switch, to turn the power down when conditions called for it. The suspension uses struts at the front and a twist "
        "beam at the rear. A viscous limited-slip differential at the front helps it hold its line out of corners, and an extra rod at the back stiffens the "
        "rear axle for better traction.\n\n"
        "The Glanza V carved a name as a hot hatch, and drivers in Japan loved it for its speed and its small size. In 1998 the Vitz came out as a new kind of "
        "compact, and the Starlet name was retired. This was a good way to end." },
    { "mrs_autobacs_00",
        "The MR-S that Apex Racing and TRD built for the GT300 class of Japan's GT series. It replaced a car that had won many races, and had to prove itself.",
        "For years the second-generation MR2, the SW20, was the car to beat in the JGTC's smaller GT300 class. It won dozens of races before its reign ended in "
        "1999, the same year that road car production ended. Toyota then picked the new MR2 Spyder, the MR-S, as its successor.\n\n"
        "TRD designed the car and Apex Racing developed it. It has a longer wheelbase than the old car and a shorter overall length, which makes it more agile "
        "and quicker in a straight line. The engine is the 3S-GTE four-cylinder turbo from the SW20, and the chassis uses a modified version of the strut "
        "suspension, set up so that the ride height is easier to adjust.\n\n"
        "The start of 2000 was hard. Handling problems and a lack of speed on the straights made the title hopes slim. Toyota brought in a revised car "
        "mid-season, and it solved a lot of that. Soon the car won its first race. Morio Nitta and Shinichi Takagi drove it, and in 2002 the pair won the "
        "drivers' championship in the MR-S." },
    { "supra_25gt_ttr_90",
        "The Supra of 1990 with a new 2.5-liter twin-turbo engine. It makes the top power that Japanese makers allowed themselves, 276 horsepower, and carries "
        "it well.",
        "The A70 Supra of 1986 was Toyota's first Supra that was no longer just a Celica with a bigger engine. It was a separate model, built on the platform "
        "of the Soarer, with a rigid body and double-wishbone suspension on all four wheels. Toyota tuned the ride on the soft side, but the Supra was good fun "
        "when the road bent and twisted.\n\n"
        "In 1990 Toyota added a new top model with a different engine, the 1JZ-GTE, a 2.5-liter straight-six with two turbochargers, smaller than the 3.0-liter "
        "six of the earlier cars. It makes 276 horsepower, the highest figure Japanese makers would announce for a road car, under an agreement that held for "
        "years. Twin Turbo R was the top of the new range.\n\n"
        "It is a long, heavy car, which you notice in tight corners. But the twin-turbo engine pulls hard and the Supra has the long-legged character that "
        "suits fast highways. The next Supra would be a lot more famous, but this one was good." },
    { "supra_30gt_turbo_a_88",
        "The 3.0GT Turbo A of 1988 was the sporting top of the A70 Supra line, with a turbocharged 3.0-liter six. It became the base for Toyota's touring car "
        "racer.",
        "Toyota took the Celica XX as the starting point for the Supra and then moved it onto the Soarer's rear-drive platform, with its own name. The A70 "
        "arrived in 1986. It was long for a coupe, at 181.8 inches, and the body was rigid. The suspension was double wishbones at all four corners, and Toyota "
        "set it to give a smooth ride on the road.\n\n"
        "In 1988 the 3.0GT Turbo A joined the range. The engine is the turbocharged 7M-GTE, a 3.0-liter straight-six with twin cams, making roughly 265 "
        "horsepower. This was the road car that Toyota turned into its racer in the Japanese touring car series.\n\n"
        "On the road it is quick in a straight line and happiest on a wide, fast road. It is large and not exactly nimble, but it has a deep reserve of torque "
        "and a pleasing balance. The turbo version showed that Toyota could build a car for people who liked a serious grand tourer." },
    { "supra_rz_97",
        "The fourth-generation Supra RZ of 1993: a twin-turbo 3.0-liter straight-six of about 280 PS, a six-speed Getrag manual and rear-wheel drive, under a "
        "long nose and a round tail.",
        "When Toyota introduced the new Supra in May 1993, it had changed completely. Compared with the one before, the car was wider and shorter, with a long "
        "hood, big fixed headlights and a rounded rear. It looked like nothing else on the road. Inside is a snug two-plus-two cockpit with a dashboard that "
        "wraps around the driver.\n\n"
        "The RZ carries the 2JZ-GTE, a 3.0-liter straight-six with twin cams and two turbochargers, rated at about 280 PS. Its structure is much stronger than "
        "that figure suggests, and tuning shops found they could raise the power to extraordinary levels without touching the bottom end. The gearbox is a "
        "six-speed Getrag manual, and the suspension has double wishbones at every corner.\n\n"
        "The ride is firm and the grip is outstanding. The Supra's rivals in Japan were the Skyline GT-R and the RX-7, and in its time it held its own against "
        "both. Production ended in 2002. The last of the line left with a reputation that few Japanese cars have matched." },
    { "supra_szr_97",
        "The naturally aspirated Supra of 1993: a 3.0-liter 2JZ-GE straight-six of about 225 PS, rear-wheel drive and the same long-nosed body as the turbo RZ, "
        "with less cost and less weight.",
        "When Toyota introduced the new Supra in May 1993, it had changed completely. Compared with the one before, the car was wider and shorter, with a long "
        "hood, big fixed headlights and a rounded rear. The SZ-R shares all of that with the turbo car. Inside is a snug two-plus-two cockpit with a dashboard "
        "that wraps around the driver.\n\n"
        "The SZ-R uses the 2JZ-GE, the naturally aspirated version of Toyota's 3.0-liter straight-six, rated at about 225 PS. It has the same twin cams and the "
        "same strong iron block as the turbo, but without turbochargers it delivers its power smoothly and in a straight line. The suspension has double "
        "wishbones at every corner, as on the RZ.\n\n"
        "The ride is firm and the grip is very good, and with less weight over the nose the car feels light on its feet. For many buyers it was the sensible "
        "way to own a Supra. Its rivals in Japan were the Skyline GT-R and the RX-7. Production ended in 2002." },
    { "tacoma_x_runner_04",
        "A Tacoma pickup that Toyota lowered, put on 18-inch wheels and fitted with a V6 and a six-speed manual. A truck for people who like to corner.",
        "At the start of the 2000s the American market for fast pickups was growing, with Ford and Dodge selling quick trucks to buyers. Toyota Motor North "
        "America wanted a share. Its answer was the Tacoma X-Runner, a mid-size pickup tuned to behave like a sports car, and it went on sale for the 2004 "
        "model year.\n\n"
        "The basic shape is a short bed with an extended cab and a small rear-access door. Toyota lowered the ride height by a good margin, fitted 18-inch "
        "wheels with low-profile tires and added a lot of aerodynamic pieces. Under the hood is the 4.0-liter V6 with about 245 horsepower. The suspension has "
        "Bilstein dampers, the rear differential is limited-slip and the transmission is a six-speed manual.\n\n"
        "Few people expected a Toyota truck to take corners this way. The X-Runner turned in with real eagerness, and the engine made enough noise to please "
        "anybody. It will not beat a sports car, but its mix of usefulness and fun is unusual. It showed that a sport pickup could be built for those who "
        "wanted a car and a truck in one." },
    { "vitz_f_99",
        "Toyota's small hatchback of 1999, sold in Europe as the Yaris. This is the base F model with a 1.0-liter engine, and it is much cleverer than it "
        "looks.",
        "The Starlet had been Toyota's entry-level car for more than twenty years when the company decided to start again. The Vitz, introduced in Japan in "
        "1999, was meant to set the pattern for small cars in the new century. In Europe and other markets it went on sale as the Yaris, and it won both the "
        "Japanese and the European Car of the Year awards.\n\n"
        "The car is short, only about 141 inches long, but tall enough to give a roomy cabin. The engine is a new 1.0-liter four-cylinder with twin cams and "
        "about 69 horsepower, which makes it light on fuel and cheap to run. The styling is plain and round, and the dash puts all the instruments in one "
        "simple cluster in the middle. Headroom is generous, and the seating position is high.\n\n"
        "It is not a quick car and does not pretend to be. But it is easy to park, easy to see out of and fun to throw into a corner. Sensible small cars "
        "rarely get this kind of success." },
    { "vitz_rs15_00",
        "The Vitz RS added a 1.5-liter engine and a sportier setup to the small Toyota hatchback in 2000. It makes about 108 horsepower in a car that weighs "
        "very little.",
        "When Toyota launched the Vitz in 1999, the range had a 1.0-liter and a 1.3-liter engine. Enthusiasts wanted something more, and in 2000 the company "
        "added a version with a 1.5-liter four-cylinder of about 108 horsepower in the same short body. Outside Japan this car is a Yaris.\n\n"
        "The RS is the sporty one. Besides the larger engine it has a stiffer suspension setup, and it was offered with a five-speed manual gearbox. The car "
        "weighs about a ton, so those 108 horsepower feel like quite a few more. It accelerates with some eagerness, stays flat through bends and is happy on a "
        "narrow road.\n\n"
        "The Vitz RS is far from a racing car, but this is how many Japanese drivers first discovered how much fun a small, light car with a decent engine "
        "could be. It carries on the tradition of the small sporting Toyotas that began with the Starlet GT." },
    { "vitz_rs_turbo_02",
        "A Vitz with a turbocharged 1.5-liter engine and about 148 horsepower, a small hatchback with a real punch. It was the quickest Vitz of the early "
        "years.",
        "By 2002 the Vitz had been on sale for three years, and Toyota decided to make a faster version. It added a turbocharger to the 1.5-liter engine from "
        "the RS, and the result was about 148 horsepower, which is a lot for a car that weighs little more than a ton.\n\n"
        "The basic car stays the same. It is a short, tall, front-drive hatchback with struts in front and a simple rear axle. The turbo gives it a push in the "
        "middle of the rev range that the plain RS lacks, and this makes the car easier to drive quickly, since you do not have to keep the revs high all the "
        "time. Sporty touches inside and out make it clear that it is not an ordinary Vitz.\n\n"
        "Small turbocharged hatchbacks have a long tradition in Japan, and this one fits it well. It is a car that can surprise a bigger rival on a twisty "
        "road, and one that makes ordinary drives a bit more entertaining." },
    { "vitz_euro_00",
        "A Vitz with European-spec suspension, a firmer setup for the small Toyota hatchback. Sold in Europe as the Yaris, this version brings that flavor to "
        "Japan.",
        "The Vitz was planned as a world car, and in Europe it went on sale as the Yaris. European roads and tastes are different from those in Japan, with "
        "more fast highways and twisty back roads, and the people who buy small cars there expect them to be firm and stable at speed.\n\n"
        "The Euro Sport Edition takes that idea and puts it in the Vitz. It is a short, tall hatchback with a small four-cylinder engine up front and drive to "
        "the front wheels. What sets it apart is the suspension in European specification, stiffer than that of the standard car. Because the car is small and "
        "light, even a modest engine moves it along nicely.\n\n"
        "It rides firmly and turns in with enthusiasm. The ordinary Vitz was built for comfort in city traffic, and this version gives some of that up in "
        "exchange for a sharper feel. For those who wanted a small Toyota that looked and drove a bit like a European car, it was an agreeable choice." },
    { "voltz_s_2wd_02",
        "The S is the 1.8-liter front-drive Voltz of 2002, with the milder engine. A boxy crossover on Corolla parts, built in California with GM and sold in "
        "America as the Pontiac Vibe.",
        "Toyota and General Motors already shared a factory in California, called NUMMI, when they decided to design a car together. The Voltz came out in "
        "August 2002, and GM sold the same car in North America as the Pontiac Vibe. The two companies planned it together, Toyota did the mechanical work and "
        "testing, and NUMMI built it.\n\n"
        "The body is a tall, wide hatchback on a Corolla's platform. It has plastic cladding along the fenders and bottom, as an SUV does, and round gauges in "
        "the dash. The wheelbase is long at 102 inches, so there is a lot of space inside and the seats can be arranged in many ways. The S has the milder of "
        "the two 1.8-liter engines, with VVT-i and about 130 horsepower, and it drives the front wheels.\n\n"
        "A sportier Voltz carried a VVTL-i engine of 187 horsepower, but the S is the one for everyday use: easy, roomy and quiet. It was an interesting idea, "
        "a car mixing the toughness of an SUV with the lively feel of a hatchback. Imports to Japan ended in the spring of 2004." },
    { "wedssport_celica_03",
        "A Celica converted to rear-wheel drive, with a Supra engine and gearbox, for the GT300 class in 2003. A clever idea that worked well enough to take "
        "poles.",
        "In 2003 the rules of Japan's GT series gave teams more freedom to choose engines, gearboxes and layouts. Masaaki Bandoh, who ran Racing Project "
        "Bandoh, saw the opportunity. Toyota had thrown out the engine and transmission of its GT500 Supra, so he took them and wondered whether they would fit "
        "a Celica.\n\n"
        "They would, but not easily. The Celica was designed with a sideways engine and front-wheel drive, so the engine bay had to be rebuilt from scratch. "
        "The turbocharged 3S-GTE four-cylinder was set as low as possible and sent its power to the rear wheels. Parts from the Supra's suspension were adapted "
        "too, and the front and rear ends now use wishbones at each wheel.\n\n"
        "The first race, at Sportsland Sugo, was not good. At the next one the car took the pole position for its class, and it was soon challenging for wins. "
        "People praised the handling, and some said it was better than that of the big GT500 cars. A front-drive coupe reborn as a rear-drive racer is a nice "
        "story." },
    { "woodone_supra_03",
        "In 2003 Tom's dropped the turbo four for a V8, built a new pipe frame and moved the gearbox to the rear. The Supra was changed more than at any time "
        "before.",
        "Until 2002 the race Supras from Tom's, Toyota's semi-works team, had turbocharged four-cylinder engines. For 2003 the team decided that this engine "
        "had no more to give in fuel use, power, durability or running costs, and replaced it. The new engine is a V8 from the family that powers the Lexus LS "
        "430.\n\n"
        "The rules for large naturally aspirated engines were somewhat loose, so Tom's enlarged it well beyond its road-car size. New regulations also allowed "
        "the front and rear of the frame to be replaced by tube frames made for racing, and the gearbox was moved back to form a transaxle joined to the "
        "differential. That gave a better balance between the front and rear axles and made the car more agile.\n\n"
        "There was a cost. The new car gave up some aerodynamic efficiency compared with the one before it. But Toyota now had a race Supra that looked "
        "familiar and was very different underneath, a car with more in common with a prototype than with the road car it was named after." },
    { "will_vs_01",
        "A five-door hatchback from 2001, with styling said to be inspired by stealth aircraft. It came out of a project in which Toyota worked with companies "
        "like Panasonic and Asahi Beer.",
        "WiLL was not a Toyota model but a joint project among several well-known Japanese companies, including Toyota, Matsushita (Panasonic) and Asahi Beer. "
        "The idea was to make things for the new century that did not follow the old rules, and to lead with style and feeling. Toyota's job was to make the "
        "car. The first model, the Vi, came in January 2000, and the VS followed in April 2001.\n\n"
        "It is based on the Corolla, and it is slightly larger than the sedan. On top of the Corolla the designers put a body that looks as if it was cut from "
        "sheets of metal, with surfaces nobody had seen on a car before. The rear rises and the windows grow smaller toward the back, and the dashboard looks "
        "like the instruments of a spaceship. It has a lift-up rear door, which suits two people with luggage.\n\n"
        "There are two 1.8-liter engines, one with 187 horsepower and another with 134, both with variable valve timing, and front-wheel drive was standard. It "
        "was strange, even by the standards of Japanese car design, and it looks like it came out of an animated film." },
    { "au_supra_01",
        "The 2001 JGTC champion Supra. It never won a race, but it finished high all year on soft tires with light weight penalties, and had luck in the final "
        "round.",
        "The au Cerumo Supra took the drivers' title of the Japan GT series in 2001 for Hironori Takeuchi and Yuji Tachikawa. The rules had been changed the "
        "year before to ban ABS and restrict ground effects, which cost the race cars some performance. Cerumo responded by working on handling and chose tires "
        "of a softer compound than its rivals.\n\n"
        "The series carries a weight penalty. The better a car finishes, the more ballast it must carry in later races. Cerumo understood that a title is won "
        "over a season, so it did not look for wins. It finished second twice, third once and fourth once, scoring points while keeping the extra weight low.\n\n"
        "At the final race, a bad start sent the Supra to the back of the field, and any hope of victory was gone. But the Mugen NSX, the main rival for the "
        "title, retired, and the Cerumo car moved up into the lead to win the championship. It had not won a single race all year. It remains a lesson in "
        "patience and arithmetic." },
    { "bb_15z_x_2wd_00",
        "A small, tall, square Toyota launched in 2000 for young Japanese buyers, with a 1.5-liter engine and a simple, boxy shape. In America it became the "
        "Scion xB.",
        "In 2000 Toyota's management asked its engineers for a car aimed at young men in their twenties. They did not make a sports car or a family hatchback. "
        "They made the bB, a lifestyle car, an accessory to a young person's life. It was built on the same platform as the Vitz, but its body is completely "
        "different.\n\n"
        "The shape is a box on top of a box, with a long, grooved grille and heavy bumpers that remind some people of old American cars. It is about 151 inches "
        "long but nearly 65 inches tall, so the interior is large for the size. Inside, the colors are black, the layout is simple and there is one large round "
        "meter. There is a front bench seat and many small trays and compartments.\n\n"
        "The 1.5-liter four-cylinder makes about 107 horsepower and drives the front wheels through a four-speed automatic with a column shifter. Struts "
        "support the front and trailing arms the rear. It is not a fast car and does not try to be. In 2003 Toyota began to sell it in the United States under "
        "the name Scion." },
    { "ist_15s_2wd_02",
        "A compact Toyota of 2002 aimed at first-time buyers, with a 1.5-liter engine and a small crossover look. Overseas it was sold as the Scion xA.",
        "Toyota developed the ist for people buying their first car, and the working theme was For Your First. It appeared in May 2002, and young buyers across "
        "the country noticed it at once.\n\n"
        "It uses the Vitz platform but is bigger than the Vitz, at about 152 inches long, and it looks a little like a miniature SUV, with a big grille set "
        "between angled headlights and strong fenders. Its 15-inch wheels give it presence. Inside, the gauges are black with white numbers, the sound system "
        "is modern in style, and the door panels use odd geometric shapes.\n\n"
        "The 1.5-liter four-cylinder engine drives the front wheels through a four-speed automatic, which suits the commuter use that most owners had in mind. "
        "It is quick enough and easy to drive. In the United States it went on sale a year later as the Scion xA." },
    { "spitfire_1500_74",
        "A little British roadster that Triumph kept alive for years with new engines and few other changes. It is light, open and happy on a narrow road.",
        "The Spitfire was introduced in 1962 as a small open two-seater, built from the parts of the Triumph Herald, a compact sedan. It began with an 1,147 cc "
        "four-cylinder engine. As American emissions rules grew stricter, Triumph made the engine bigger more than once, and the final big change gave the car "
        "the 1,493 cc four-cylinder in the model called the 1500.\n\n"
        "That engine makes about 70 horsepower in British trim, which is not a lot but is enough for a car weighing so little. It raised the top speed by a "
        "good margin over earlier Spitfires. The rest of the car stayed old: a separate chassis, double wishbones at the front and a swing axle at the rear on "
        "a leaf spring. In a corner the back could step out suddenly.\n\n"
        "By the 1970s, closed sports coupes with better interiors made the Spitfire look dated, and many thought it would end soon. It did not. The 1500 was "
        "built until 1980, in numbers close to 96,000, and it showed that there is always room for a cheap, simple sports car with the top down." },
    { "bora_v6_4m_01",
        "The Bora was Volkswagen's family sedan, called Jetta in America. This one has a 2.8-liter VR6, 4MOTION all-wheel drive and a six-speed gearbox.",
        "The Jetta began as a Golf with a trunk. Over the years it grew and changed. In Europe the 1998 model got a new name, Bora, and by then it was no "
        "longer just a Golf in disguise. It is about 172 inches long, with the quiet, precise look that Volkswagen is known for, and a high quality of finish "
        "that drivers noticed.\n\n"
        "Most Boras are sensible cars, with engines from 1.4 to 2.8 liters. The V6 4MOTION is the odd one. Its 2.8-liter VR6 is a narrow-angle six-cylinder "
        "that fits into a space that other V6 engines cannot, and it makes about 200 horsepower with strong torque from low revs. Power goes to all four "
        "wheels, and a six-speed manual gearbox is standard.\n\n"
        "The result is a quick, quiet sedan that gets its power down well in the wet or on a winding road. It weighs around 1,540 kilograms, but the engine's "
        "torque hides much of that. Nobody would take it for a sports sedan from the outside, and that suited its owners." },
    { "golf_gti_76",
        "The car that started the hot hatch. Volkswagen put a fuel-injected 1.6-liter engine, firm suspension and a red stripe on its small, practical Golf.",
        "Volkswagen needed a replacement for the Beetle, and in 1974 it showed the Golf, a front-engine, front-drive hatchback with a box-shaped body. It sold "
        "well, and people began to ask for a sportier version. The GTI was shown at the Frankfurt Motor Show in 1975, and it went on sale the following year.\n\n"
        "It was based on the two-door body. The 1.6-liter four-cylinder engine had its compression raised and Bosch fuel injection added, which gave about 110 "
        "horsepower. The suspension was lowered and stiffened, with its own springs and dampers, and the tires were wider. Plastic arches covered the wheels, "
        "and a red line around the grille marked it out from the rest.\n\n"
        "The Golf GTI changed the idea that a fast car had to be loud and uncomfortable. It was practical and cheap to run and yet quick, and it was soon "
        "winning in rallies and races. In 1979 a five-speed gearbox was added, and near the end of the run came a 1.8-liter engine. That was the start of a "
        "long family of GTIs." },
    { "golf_gti_01",
        "The fourth-generation Golf GTI, a larger and more refined car than the old ones. A 1.8-liter turbo engine pulls hard from low revs and the ride is "
        "that of a bigger car.",
        "When the fourth Golf appeared in 1998, Volkswagen had changed the idea of the car. It was much larger, and the quality was so good that some reporters "
        "said it matched a premium car. The GTI that followed took the badge in a new direction. Where the early ones were small and loud, this one was calm.\n\n"
        "The engine is a 1.8-liter four-cylinder with a turbocharger, which gives about 150 horsepower. Its broad torque curve is its best feature, with the "
        "peak of about 155 pound-feet arriving at 1,750 rpm and holding until 4,650. That means you rarely need to downshift, and it pulls strongly at any "
        "speed.\n\n"
        "On the highway the car is stable and quiet, and in traffic it is agile. Some fans of the old cars missed the roughness, and said the GTI had grown up "
        "too much. But few denied that it was a very good car, and the R32 that followed gave the Golf a wilder side again." },
    { "golf_r32_3d_03",
        "A Golf with a 3.2-liter VR6 of 238 horsepower, all-wheel drive and a six-speed gearbox. The R32 is the Golf in its most powerful form, and still "
        "civilized.",
        "R stands for racing, and Volkswagen meant its R cars as a counterpart to BMW's M cars. By the standards of the Golf GTI, which had calmed down, the "
        "R32 was a wilder thing.\n\n"
        "The engine is a 3.2-liter VR6, a six-cylinder with a very narrow angle between its banks, and it makes 238 horsepower, about 90 more than the GTI. "
        "That was too much for the front wheels alone, so Volkswagen fitted 4MOTION, an all-wheel-drive system with a Haldex coupling that sends power to the "
        "rear when the fronts slip. It does 0 to 62 in about 6.6 seconds.\n\n"
        "For all that power it is not a rough car. The extra weight and the all-wheel drive make it stable, the suspension sits a little lower than normal and "
        "still rides well, and the steering is quick. The big wheels and sports seats fit the car's character. It is a quick, secure car, much faster than it "
        "looks." },
    { "golf_gti_05",
        "The fifth-generation Golf GTI of 2004, with a turbocharged 2.0-liter engine of 197 horsepower, a dual exhaust and 18-inch wheels. A hot hatch in its "
        "mature form.",
        "The Golf had been the benchmark of small hatchbacks since 1974, and the fifth one, from 2004, was probably the most advanced yet. Its body is joined "
        "by laser welds along a great length of seams, which makes it very stiff. It had a multilink rear suspension, direct-injection engines and a new "
        "six-speed automatic option.\n\n"
        "The GTI was shown as a prototype at Frankfurt in 2003, and the production car appeared at the Paris show the following year. It had a new bumper under "
        "a honeycomb grille, 18-inch wheels and a roof spoiler at the rear. Two exhaust pipes hinted at what was under the hood.\n\n"
        "That was a 2.0-liter turbocharged four-cylinder producing about 197 horsepower. It was coupled to a six-speed manual gearbox or to the DSG, a "
        "dual-clutch automatic that shifts almost without any interruption. The car is quick, well-balanced and comfortable, and many people called it the best "
        "Golf GTI in a long time. It showed that the idea of 1976 could still be fresh." },
    { "karmann_ghia_type1_1500_68",
        "A Beetle in an Italian suit. The Karmann Ghia coupe put a hand-finished body, drawn at Ghia and built at Karmann, onto Volkswagen's ordinary "
        "air-cooled chassis.",
        "By 1955 the Beetle was almost twenty years old and looked it. Volkswagen wanted something fresh from the same parts, so a body drawn by the Italian "
        "house of Ghia was laid over the Beetle's chassis, and the coachbuilder Karmann in Osnabruck built the cars. It was a complicated way to build a "
        "Volkswagen, with a lot of hand work on the panels, and the car cost more than a Beetle.\n\n"
        "Underneath, nothing is special. The rear-mounted air-cooled flat-four engine and the rest are from the Beetle, so the Karmann Ghia is a car for "
        "looking at and not for racing. The low, smooth lines, however, gave it a style that no other Volkswagen had, and it was a hit.\n\n"
        "Volkswagen had planned to make only a small number of them, and it sold far more than that. A convertible joined the coupe in 1957, and the engine "
        "grew with time. The success proved that there was a market for a more stylish Volkswagen, which led to other models. Many people still count it among "
        "the prettiest cars the company ever made." },
    { "lupo_cup_00",
        "Volkswagen's little Lupo, prepared for one-make racing. All the cars are nearly the same, so it is the drivers who decide the result, lap after lap.",
        "The Lupo was the smallest Volkswagen, a city car with a short wheelbase and a lot of fuel economy. For a car that small, it may seem odd to race it. "
        "But that is the point of a one-make cup. Volkswagen supplies a standard car, with every driver on the same parts, and the rest is up to the person in "
        "the seat.\n\n"
        "The race version has the interior stripped, a roll cage added and safety equipment fitted. The suspension is lowered and the brakes are stronger, and "
        "the tires are made for the track. The engine is kept close to the standard one, because the rules aim to keep costs low. There is not much power, but "
        "the car weighs very little.\n\n"
        "Racing a car of this kind is about carrying speed. You cannot afford to slow down in a corner, because there is no engine to claw it back on the "
        "straight. Drivers brake late, stay close to each other and use slipstreams. These cups were a good training ground for young drivers, and they "
        "produced close races." },
    { "lupo_gti_cup_03",
        "The Lupo GTI turned into a one-make race car. A light front-drive hatchback with a stiff chassis and a roll cage, and plenty of close racing.",
        "Volkswagen sold the Lupo GTI as a small, quick hatchback with a 1.6-liter engine, and it was a natural choice for racing. The Lupo GTI Cup was a "
        "series for near-identical cars. Everyone had the same parts, so the contest was between the drivers.\n\n"
        "The race version comes from the road car. It has a full roll cage, a stripped interior and competition seats and belts. The suspension and brakes are "
        "uprated, the tires are for racing and the engine has a freer exhaust. The Lupo GTI is already known for its sharp handling and light weight, and the "
        "race car keeps these.\n\n"
        "In a series like this, the car does not decide the race, and so you learn to read the others. You follow closely, use the draft and go around the "
        "outside, because a car with so little power will not pull away. The Lupo GTI Cup was a place where drivers learned the craft, and the cars were cheap "
        "enough for many teams to run them." },
    { "lupo_gti_01",
        "A small hatchback with a 1.6-liter engine of 123 horsepower and a six-speed gearbox. The Lupo GTI took the GTI badge to the smallest Volkswagen of its "
        "day.",
        "Volkswagen's Lupo arrived in 1998 as a tiny city car. In 2000 the company added a GTI version of it, to keep the line of hot hatchbacks that began "
        "with the first Golf alive. The Lupo GTI was the result, and it was a car for those who wanted the old GTI idea in a smaller package.\n\n"
        "The engine is a 1.6-liter four-cylinder with twin cams and about 123 horsepower, matched to a six-speed manual gearbox. That is enough to reach 62 mph "
        "in about 8 seconds, quicker than many much more expensive cars. The front has MacPherson struts and the rear trailing arms, with springs and dampers "
        "made for the GTI, which give less body roll than a standard Lupo. New bumpers and a twin exhaust finished off the car.\n\n"
        "Its handling is the best part. It turns in quickly, grips well and rewards a smooth driver. It was so popular that it inspired a GTI Cup race series." },
    { "lupo_14_02",
        "The basic Lupo, Volkswagen's smallest car, with a 1.4-liter engine. It is built for city streets, but it turns out to be better to drive than it has "
        "any right to be.",
        "By the end of the 1990s Volkswagen had decided that it needed a car smaller than the Polo, and the Lupo was the answer. It is a compact three-door "
        "hatchback, short enough to park in tiny spaces, and tall enough to seat four adults. It shares many parts with the SEAT Arosa, which was built on the "
        "same platform.\n\n"
        "The 1.4-liter four-cylinder engine is modest. It is meant to be economical and quiet rather than quick, and it has power enough to keep up with "
        "traffic. A five-speed manual gearbox is the usual choice. The body is stiff for its size, and the chassis has the polish of a larger Volkswagen.\n\n"
        "A Lupo like this is not a sports car, and nobody should expect it to be. But it is light, and the steering is accurate, and it handles quite well on a "
        "back road when it is driven with some commitment. A small car that is nice to drive makes city life better." },
    { "beetle_20_00",
        "Volkswagen's modern Beetle with the shape of the old one. It has a water-cooled engine up front, Golf parts underneath, and a vase on the dash.",
        "In 1994 Volkswagen showed a concept car called Concept 1 at the Detroit auto show. It looked like a Beetle for the new century, and the public loved "
        "it. The company put it into production, and the New Beetle reached showrooms in 1998.\n\n"
        "The mechanical parts are completely different from the old car. Where the old Beetle had an air-cooled engine behind the rear axle, the new one has a "
        "water-cooled engine in front, driving the front wheels, and it uses the Golf IV platform. The base engine is a 2.0-liter four-cylinder with about 115 "
        "horsepower. A turbocharged version added power for those who wanted more.\n\n"
        "It is not a sports car, and it has the weight of a modern car. What it does well is to be cheerful. The round roof, the big fenders and the cheerful "
        "curves bring a smile to people. And you do not have to be a Beetle owner to see the charm of a car that reminds so many people of their youth." },
    { "beetle_cup_00",
        "A New Beetle prepared for one-make racing. It keeps the round shape but trades the little flower vase for a roll cage and a racing seat, and it makes "
        "racing very friendly.",
        "Volkswagen is fond of one-make series, and it used the New Beetle as the basis of one. The idea is that every car is nearly identical, and drivers "
        "compete on skill. For a car so friendly looking, it makes an unusual race car.\n\n"
        "The race car begins with the front-drive New Beetle, with the engine and gearbox of the road car. The interior has been emptied and there is a roll "
        "cage and a race seat. As with most cup cars, the suspension is stiffer and lower, the brakes are improved and the tires are made for the track.\n\n"
        "The tall body and soft shape do not suggest a quick racer. In a corner, the car leans, and it is not as agile as a Golf. But drivers can use the "
        "weight and learn to slide it, and the cars make good racing because they are all so similar. With the same parts under every hood, a pass has to be "
        "earned in the braking zone." },
    { "beetle_rsi_00",
        "A Beetle with a 3.2-liter V6, all-wheel drive and a big rear wing. Volkswagen made only 250 of the RSi, a 225-horsepower oddity that can reach 153 "
        "mph.",
        "Volkswagen's R models are the fastest versions of its everyday cars. One of the first, in 2000, was the New Beetle RSi, and it shows how far the "
        "company was prepared to go. The ordinary New Beetle is a friendly car with a modest engine. The RSi is something else.\n\n"
        "Under the hood is a 3.2-liter V6 of the VR family, producing about 225 horsepower. It sits in a body with a front splitter, large wheels and tires, "
        "and a rear wing, and this was enough to take the car to a top speed of 153 mph. The engine and the platform are the Golf's, and a six-speed manual "
        "gearbox was fitted.\n\n"
        "The RSi was limited to 250 cars and was never meant to be sold in large numbers. It is hard to say what it is for. It is a toy, a statement and a "
        "demonstration of what Volkswagen's engineers could do. It was a surprising thing to see in the Beetle's showroom." },
    { "polo_gti_5d_01",
        "A small VW hatchback with a 1.6-liter 123 horsepower engine and a firm suspension. A cheap and cheerful GTI for people who could not afford a Golf.",
        "The Golf GTI of 1976 was a sensation, but over time it grew bigger and more expensive. Volkswagen noticed that young people could no longer afford it, "
        "so it created a GTI version of the next car down, the Polo, and sold it on the third-generation Polo.\n\n"
        "The Polo GTI is about the size of the first Golf. It has a 1.6-liter twin-cam four-cylinder of 123 horsepower and a five-speed gearbox. The body is a "
        "simple hatchback, the trim is of good quality for a car of this size, and the suspension is tight with quick steering. It is a taut and willing "
        "front-drive car.\n\n"
        "It was a good all-round small sports car, easy to live with in town and fun on the road. But the Polo GTI did not last long. The three-door Lupo took "
        "on the GTI role, and fans looked back on the Polo as a good small car that never got the credit it deserved." },
    { "w12_tmv_01",
        "A mid-engine concept coupe with a 6.0-liter W12, drawn by Giugiaro and shown in Tokyo in 2001. Volkswagen never put it into production, but it did set "
        "records at Nardo.",
        "Volkswagen surprised the world at the Tokyo Motor Show in 2001 with a concept called the W12. The body was not what got engineers excited. The engine "
        "did. It is a W12, with twelve cylinders arranged in three banks of four in a W shape, a kind of engine the company also planned for its Phaeton luxury "
        "sedan.\n\n"
        "In the coupe, however, it was moved to the middle of the car, behind the seats. It is a 6.0-liter unit and makes 591 horsepower at 7,000 rpm. The "
        "coupe could reach 217 mph. At the Nardo test track in Italy it held an average of 200 mph for 24 hours, setting a number of world and class records.\n\n"
        "The shape is by Giorgetto Giugiaro of Italdesign. It has the sleek lines of an Italian exotic with a German sense of order, and it has gullwing doors "
        "and a distinctive nose. Volkswagen never put it into production, though many enthusiasts hoped it would. Few cars that never reached production are "
        "remembered so well." },
    { "_240_glt_estate_88",
        "A Volvo wagon of the 1980s, rear-wheel drive and built like a bank vault. It is not fast, but it helped make Volvo's name in America for safety.",
        "Volvo made its name in the United States with wagons that were sturdy, sensible and safe. The 240 estate arrived in 1974 and stayed in production for "
        "many years, and it was never a car to turn heads. Instead, it was admired for its tough construction and its roomy cargo area, and for an interior "
        "with a calm Scandinavian feel.\n\n"
        "The mechanical layout is simple and old-fashioned: a four-cylinder engine in front, a drive shaft to the rear wheels and a solid axle. The GLT has a "
        "fuel-injected four-cylinder engine, a little more lively than the standard model's. It will not win drag races, but it is smooth and long-lived.\n\n"
        "Safety was Volvo's trademark, and the 240 shows it. Airbags were not yet available, but crush zones, strong 5 mph bumpers and three-point seat belts "
        "were standard. These cars were known for lasting a long time, and many are still on the road. They have also become cult cars of a kind." },
    { "s60_t5_sport_03",
        "A Volvo sedan with a 2.3-liter turbocharged five-cylinder engine of 247 horsepower. The T5 Sport is the fastest S60, a Swedish touring car for the "
        "highway.",
        "The S60 appeared in 2000 as Volvo's mid-size sedan, and it showed a new face for the brand. Its look was clean and Scandinavian, and the company "
        "itself called it a four-door coupe. The cabin was pushed forward and the hood made shorter, and yet there was no loss of room inside.\n\n"
        "All S60 engines come from the same five-cylinder family, mounted sideways across the engine bay. The T5 Sport has a specially developed 2.3-liter "
        "turbocharged version with a high-pressure turbo, making 247 horsepower. What matters more is the torque, 243 pound-feet, which is available over a "
        "wide range of rpm. The car uses a five-speed automatic gearbox and wide 225/45 R17 tires.\n\n"
        "It is a car that makes fast highway driving easy, and it feels safe, as if Volvo's concern for safety had grown in step with its speed." },
    { "celica_gt_four_98",
        "The road-going Celica GT-Four of the sixth generation, a turbocharged all-wheel-drive coupe from 1994 that Toyota meant as the base for its next rally "
        "car.",
        "The sixth Celica arrived in late 1993 with a wide, aggressive face. The turbo came a few months later. In February 1994 the GT-Four joined the range, "
        "and it was the car Toyota would use as the starting point for the rally Celica, in the same way that the previous GT-Four had been the base of the one "
        "before it.\n\n"
        "The engine is the 3S-GTE, a 2.0-liter four-cylinder with a turbocharger, making about 250 horsepower, and all of it goes to the four wheels. The hood "
        "is made of aluminum and has been reshaped, and there is a large spoiler on the tail. The body is wide, and a wide track helps the car stay planted at "
        "speed.\n\n"
        "On the road the car pulls hard from low revs and grips like a car on rails. It was a heavy machine, which you could feel when changing direction "
        "quickly, but its stability at speed was excellent. This car is the road version of what Toyota Team Europe raced in 1995, and its fortunes in the "
        "rally world were shorter than its quality deserved." },
    // Spec II's cars, from the user's own Spec II image (vspec.cpp, kSpecIICars)
    { "click_r_04",
        "The Click is Hyundai's small five-door hatchback, sold as the Getz in Europe. The Type-R is the sporty one, with a body kit, a firmer ride and a "
        "1.5-liter twin-cam four.",
        "Hyundai launched the Click in 2002 as an affordable, practical small car, and it sold around the world as the Getz. It was designed in Europe as well "
        "as in Korea, and its tall body and short nose give it more room inside than its length would suggest.\n\n"
        "The Type-R is the version for younger drivers who want some style with their economy. It gets bumpers and side skirts of its own, a rear spoiler and "
        "alloy wheels, and the suspension is set up a little tighter. The engine is a 1.5-liter twin-cam four driving the front wheels, light and willing "
        "rather than powerful.\n\n"
        "It will not frighten anyone on a straight road, but a light front-drive hatchback with a good chassis is a fine way to learn about cornering, and "
        "it costs very little to run." },
    { "tiburon_turbulence_99",
        "The facelifted first Tiburon, a front-drive coupe from Korea with a 2.0-liter twin-cam four. Turbulence was its name at home.",
        "The Tiburon arrived in 1996 as Hyundai's first real sports coupe, and its curvy, low body surprised people who knew the company for plain sedans. "
        "Its name is Spanish for shark. In 1999 Hyundai gave it a new face with four round headlights and a reworked tail, and in Korea this version was "
        "sold as the Tiburon Turbulence.\n\n"
        "The layout is that of a hot hatchback. A 2.0-liter twin-cam four sits across the front and drives the front wheels, with about 140 horsepower. The "
        "car is small and not heavy, and it was sold at a price well under its European and Japanese rivals.\n\n"
        "It was not the fastest coupe of its time, but it showed that Hyundai could build a car that people bought for its looks, and it led to the Tuscani "
        "that followed." },
    { "tascani_ccs_03",
        "A show car built on the Tuscani, the second Tiburon, with a 2.7-liter V6. It previewed the sportier side of Hyundai's coupe.",
        "The second Tiburon came out in 2001, and in Korea it carries the name Tuscani, after the Italian region. It was drawn to look like an expensive "
        "European coupe, with a long hood, a short tail and large headlights.\n\n"
        "The CCS is a show car based on it. It uses the most powerful engine of the range, a 2.7-liter V6 with twin camshafts on each bank, about 175 "
        "horsepower, still driving the front wheels. The body has been reworked with more aggressive bumpers and sills, larger wheels and a sportier stance, "
        "the sort of changes a maker shows at a motor show to see how people react.\n\n"
        "Concept cars like this rarely reach the showroom as they are, but they point the way. The tuned and dressed-up Tuscanis that followed in Korea and "
        "abroad owe something to it." },
    { "lexus_is200_gt1_race_04",
        "A racing IS200 built for a GT1 class, with a 2.0-liter four that revs to 8,600 rpm, a wide body and a large rear wing.",
        "The IS200 is the car sold as the Altezza in Japan: a compact sedan with rear-wheel drive, made to take on the BMW 3 Series. Its balance and its "
        "high-revving engines made it popular with tuners and amateur racers from the start.\n\n"
        "This one has been built as a racing car for a GT1 class. The 2.0-liter four is tuned to give some 275 horsepower and to rev as high as 8,600 rpm, "
        "and the power goes to the rear wheels. The body is widened with bolt-on arches over racing wheels and tires, and a large wing sits on the trunk. "
        "Inside there is little more than a seat, a roll cage and the instruments the driver needs.\n\n"
        "It carries the number 10 and the colors of its sponsors. Without much weight to carry, it is quick through corners and eager to change direction, "
        "and it sounds like a car that wants to be driven hard." },
    { "mx5_gms_05",
        "The third MX-5, launched in 2005, with a 2.0-liter four and rear-wheel drive. Larger than the car before it, but still small, light and simple.",
        "When Mazda began the third generation of its roadster, the car had to grow to meet new safety rules and buyers' wishes. The engineers measured "
        "every part by its weight, and the finished car weighs barely more than the one it replaced, even though it is wider and stiffer.\n\n"
        "The platform has much in common with the RX-8, including double wishbones at the front and a multi-link rear. The engine is a 2.0-liter twin-cam "
        "four with about 160 horsepower, mounted behind the front axle to keep the weight near the middle. The soft top still folds back by hand in a "
        "moment.\n\n"
        "The idea has not changed since 1989: a car for the pleasure of driving rather than for its numbers. The third MX-5 was named Japan's Car of the Year "
        "for 2005-2006." },
    { "vauxhall_astra_race_00",
        "The V8 Astra coupe that Opel raced in the DTM, here in the colors of Vauxhall, Opel's sister brand in Britain.",
        "Vauxhall and Opel have shared their cars for decades, and the Astra coupe that Bertone built for the road was sold under both badges. The racing "
        "car below the Vauxhall colors is the one Opel built for the revived German touring car series in 2000.\n\n"
        "Only the outline is the road car's. Underneath is a purpose-built racing car with a 4.0-liter V8 in the front, about 450 horsepower and rear-wheel "
        "drive through a sequential gearbox. It weighs about a metric ton, with a large rear wing and a flat underbody to hold it down.\n\n"
        "Opel's team took a one-two finish at the first races of 2000 and fought for the title all year. With a Griffin badge on the nose, the same car "
        "makes a fine British touring car that never was." },
};
