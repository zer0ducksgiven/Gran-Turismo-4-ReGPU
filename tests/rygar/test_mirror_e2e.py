#!/usr/bin/env python3
"""The bumper view's mirror shows the whole course (src/game/runtime/car_detail.c; report 115: New York without its buildings), and with
car_detail = original what GT4 has for it: the road and its barriers before a blurred picture of a street.

  python3 tests/rygar/test_mirror_e2e.py -v
"""
import time
import unittest

from PIL import Image

from common import Track, race, still
from test_weather_e2e import SHOTS


class TestMirror(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.inst = race(course="newyork", ini=("rygar = false", "car_detail = high"))
        cls.addClassCleanup(cls.inst.close)
        cls.g = cls.inst.client
        still(cls.g)
        cls.track = Track(cls.g)
        SHOTS.mkdir(parents=True, exist_ok=True)

    def shot(self, name):
        self.g.screenshot(str(SHOTS / f"mirror_{name}.png"))
        return Image.open(SHOTS / f"mirror_{name}.png").convert("L")

    def there(self):
        """The mirror's right edge, a black line."""
        im = self.shot("view")
        w, h = im.size
        return min(max(im.getpixel((x, y)) for y in range(int(h * .06), int(h * .16))) for x in range(int(w * .69), int(w * .715))) < 30

    def busy(self, name, d):
        """How much there is to see above the road in it: the mean step from one point to the next."""
        self.track.put(d, 0, 10)
        self.g.step(12)
        im = self.shot(name)
        w, h = im.size
        p = im.crop((int(w * .29), int(h * .04), int(w * .71), int(h * .18))).resize((220, 55)).load()
        return sum(abs(p[x + 1, y] - p[x, y]) for y in range(5, 24) for x in range(6, 212)) / (19 * 206)

    def test_what_it_shows(self):
        for _ in range(8):  # change view until there is one (a race that starts takes no button yet)
            if self.there():
                break
            self.g.set_speed(1)
            self.g.resume()
            self.g.tap("select", duration=.12, wait=True)
            time.sleep(.6)
            self.g.pause()
            self.g.step(6)
        else:
            self.fail("no mirror in any view")
        for d in (900, 2000):
            self.g.set_setting("car_detail", 1)
            whole = self.busy(f"{d}_whole", d)
            self.g.set_setting("car_detail", 0)
            own = self.busy(f"{d}_own", d)
            self.assertGreater(whole, 2 * own, f"{d} m")


if __name__ == "__main__":
    unittest.main(verbosity=2)
