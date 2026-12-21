// The port's own mods (made by tools/module_features.py from src/hal/*/features.h: change them there)
const MODULES = [
  {"id": "rygar", "name": "Rygar Edition", "author": "Rygar Nelson", "version": "1.3.3", "about": "Qualifying, penalties, higher payouts and the cups' own starts.",
    "features": [
      {"key": "qualifying", "group": "Race weekend", "name": "Qualifying", "about": "A session alone on the track sets the grid. Without a time you start last.", "when": "race"},
      {"key": "start_types", "group": "Race weekend", "name": "Cup start types", "about": "Beginner cups stand on the grid; open cars and wagons roll off at 30 km/h.", "when": "race"},
      {"key": "penalties", "group": "Rules", "name": "Penalties", "about": "Time lost for contact, walls, cones and leaving the track with all four wheels.", "when": "race"},
      {"key": "disqualification", "group": "Rules", "name": "Disqualification", "about": "A very hard impact ends your race.", "when": "race"},
      {"key": "payouts", "group": "Economy", "name": "Higher payouts", "about": "The top three are paid more, the others nothing.", "when": "race"},
      {"key": "beginner_wear", "group": "Economy", "name": "No wear in Beginner events", "about": "Beginner races use no fuel and no tyres.", "when": "start"},
    ],
    "options": [
      {"key": "penalty_s", "feature": "penalties", "name": "Length", "about": "How long a penalty lasts.", "unit": "s", "least": 1, "most": 10, "step": 1, "normal": 5},
      {"key": "dq_g", "feature": "disqualification", "name": "Impact", "about": "The force that ends your race.", "unit": "g", "least": 4, "most": 12, "step": 0.5, "normal": 6},
      {"key": "payout", "feature": "payouts", "name": "Multiplier", "about": "What the top three are paid, against GT4's prizes.", "unit": "x", "least": 1, "most": 3, "step": 0.1, "normal": 1.5},
    ],
  },
]
