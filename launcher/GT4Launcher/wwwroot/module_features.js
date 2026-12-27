// The port's own mods (made by tools/module_features.py from src/hal/*/features.h: change them there)
const MODULES = [
  {"id": "rygar", "name": "Rygar Edition", "author": "Rygar Nelson", "version": "1.3.3", "about": "Time of day and weather that change as you race, qualifying, penalties, higher payouts, a used car dealer and the Circuit Experience.",
    "features": [
      {"key": "weather", "group": "Time and weather", "name": "Dynamic time and weather", "about": "Day turns to night and the weather changes as you race: rain, storms, snow, fog and grip. Needs the native renderer.", "when": "start"},
      {"key": "lamps_3d", "group": "Time and weather", "name": "3D track lamps", "about": "Suzuka's and Capri's street lamps and Autumn Ring's floodlights, flat pictures on the disc, get a real shape.", "when": "race"},
      {"key": "qualifying", "group": "Race weekend", "name": "Qualifying", "about": "A session alone on the track sets the grid. Without a time you start last.", "when": "race"},
      {"key": "start_types", "group": "Race weekend", "name": "Cup start types", "about": "Beginner cups stand on the grid; open cars and wagons roll off at 30 km/h.", "when": "race"},
      {"key": "penalties", "group": "Rules", "name": "Penalties", "about": "Time lost for contact, walls, cones and leaving the track with all four wheels.", "when": "race"},
      {"key": "disqualification", "group": "Rules", "name": "Disqualification", "about": "A very hard impact ends your race.", "when": "race"},
      {"key": "payouts", "group": "Economy", "name": "Higher payouts", "about": "The top three are paid more, the others nothing.", "when": "race"},
      {"key": "beginner_wear", "group": "Economy", "name": "No wear in Beginner events", "about": "Beginner races use no fuel and no tyres.", "when": "start"},
      {"key": "dealer", "group": "Economy", "name": "Used car dealer", "about": "All used cars on one page, with filters, and Buy Used on the event page. The Auction's list in the same cards.", "when": "start"},
      {"key": "circuit", "group": "Circuit Experience", "name": "Circuit Experience", "about": "49 circuits to learn sector by sector, each with its own car, cups and prizes.", "when": "start"},
    ],
    "options": [
      {"key": "penalty_s", "feature": "penalties", "name": "Length", "about": "How long a penalty lasts.", "unit": "s", "least": 1, "most": 10, "step": 1, "normal": 5},
      {"key": "dq_g", "feature": "disqualification", "name": "Impact", "about": "The force that ends your race.", "unit": "g", "least": 4, "most": 12, "step": 0.5, "normal": 6},
      {"key": "payout", "feature": "payouts", "name": "Multiplier", "about": "What the top three are paid, against GT4's prizes.", "unit": "x", "least": 1, "most": 3, "step": 0.1, "normal": 1.5},
      {"key": "weather_odds", "feature": "weather", "name": "How often", "about": "The odds of rain, snow and fog, from never to twice as often.", "unit": "x", "least": 0, "most": 2, "step": 0.1, "normal": 1},
      {"key": "weather_quality", "feature": "weather", "name": "Quality", "about": "Beams, reflections and drops drawn. Changes only the picture.", "unit": "", "least": 0, "most": 2, "step": 1, "normal": 1, "choices": ["low", "medium", "high"]},
      {"key": "night_light", "feature": "weather", "name": "Night brightness", "about": "How bright the night is. Changes only the picture.", "unit": "x", "least": 1, "most": 3, "step": 0.1, "normal": 1},
      {"key": "restart_button", "feature": "circuit", "name": "Restart button", "about": "Hold it for half a second in a trial to start again. L3 is the left stick's click; a wheel's is set on the Wheel tab.", "unit": "", "least": 0, "most": 3, "step": 1, "normal": 0, "choices": ["l3", "r3", "d-pad down", "select"]},
      {"key": "restart_key", "feature": "circuit", "name": "Restart key", "about": "The same on the keyboard.", "unit": "", "least": 0, "most": 5, "step": 1, "normal": 0, "choices": ["backspace", "t", "g", "x", "f", "z"]},
      {"key": "arcade_time", "feature": "weather", "name": "Arcade: time of day", "about": "The hour of Arcade mode's single races.", "unit": "", "least": 0, "most": 5, "step": 1, "normal": 0, "choices": ["random", "dawn", "morning", "noon", "dusk", "night"]},
      {"key": "arcade_sky", "feature": "weather", "name": "Arcade: weather", "about": "The weather of Arcade mode's single races.", "unit": "", "least": 0, "most": 6, "step": 1, "normal": 0, "choices": ["random", "clear", "clouds", "rain", "storm", "snow", "fog"]},
    ],
  },
]
