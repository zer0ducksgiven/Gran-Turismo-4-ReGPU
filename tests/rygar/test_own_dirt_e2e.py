"""The dirt that a car's headlights go by is the car's own, as GT4 counts it: in a race of GT Mode in the rain all of them get dirty."""
import struct
import unittest

from career import Career

DIRT = 0x6DC + 0xC  # of an entrant: its 0 to .8


class TestOwnDirt(unittest.TestCase):
    def test_a_race_in_the_rain(self):
        failed = True
        s = Career.start("own_dirt", "original", ini=("rygar = true", "rygar_off = qualifying,penalties,disqualification"), card=None,
                         env={"GT4_RYGAR_TIME": "3", "GT4_RYGAR_SKY": "4", "GT4_RYGAR_SEED": "5"})
        try:
            s.boot_to_map()
            s.buy_used_car()
            s.back_to_map()
            s.enter_sunday_cup()
            s.press("cross", settle=1.0)
            s.c.wait_for_race(timeout=90.0, min_cars=2)
            s.c.set_speed(8.0)
            first = self.dirt(s)
            s.wait(60.0)
            last = self.dirt(s)
            self.assertGreater(len(last), 1)
            for before, after in zip(first, last):
                self.assertGreater(after, before + .01, (first, last))
                self.assertLessEqual(after, .8, (first, last))
            # that car, and Rygar Edition gone: GT4 keeps its dirt, and nothing asks for it
            s.leave_session()
            s.leave_event_to_map()
            s.look(3.0)
            card, kept = s.save_card(s.artifacts / "card"), self.garage(s)
            self.assertTrue(s.logged("rygar: Rygar Edition is on"))
            s.close(False)
            s = Career.start("own_dirt_gone", "original", ini=("rygar = false",), card=card)
            s.boot_to_map()
            self.assertFalse(s.logged("rygar: Rygar Edition is on"))
            self.assertGreater(kept, .01)
            self.assertAlmostEqual(self.garage(s), kept, places=4)
            failed = False
        finally:
            s.close(failed)

    @staticmethod
    def garage(s):
        """The dirt of the car one is in, in the garage: the garage's (func_004351A8) current car, and its wear."""
        game = struct.unpack("<I", s.c.read_mem(0x00622F4C, 4))[0]
        return struct.unpack("<f", s.c.read_mem(game + 0x348 + 0xB8E8 + 0x7D08 + 0x4A0 + 0xC, 4))[0]

    @staticmethod
    def dirt(s):
        return [struct.unpack("<f", s.c.read_mem(c["addr"] + DIRT, 4))[0] for c in s.c.get_race_state()["cars"]]


if __name__ == "__main__":
    unittest.main(verbosity=2)
