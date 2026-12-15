import runpy
import unittest
from dataclasses import replace
from pathlib import Path


power = runpy.run_path(str(Path(__file__).with_name("read-power.py")))
gain, parse = power["gain"], power["parse"]
SAMPLE = ("[  123.450000][  T130] oriole ui: battery soc256=24000 mV=4211 "
          "dC=312 mA=148 avg=121 qh=2000 wired=1 phase=2 charging=1")


class PowerLog(unittest.TestCase):
    def setUp(self):
        self.row = parse("128.50 678.42\n" + SAMPLE)[0]
        self.rows = [replace(self.row, time=i*61, qh=2000+i) for i in range(3)]

    def test_gain_requires_three_readings_and_two_increases(self):
        self.assertTrue(gain(self.rows))
        self.assertFalse(gain(self.rows[:2]))
        for change in (dict(wired=0), dict(phase=4), dict(charging=0), dict(avg=-1),
                       dict(ma=19), dict(qh=2000), dict(qh=2003), dict(time=43),
                       dict(decic=400)):
            rows = self.rows.copy()
            rows[1] = replace(rows[1], **change)
            with self.subTest(change):
                self.assertFalse(gain(rows))

    def test_signed_wrap(self):
        self.assertTrue(gain([replace(r, qh=q) for r, q in
                              zip(self.rows, [32767, -32768, -32767])]))
        self.assertFalse(gain([replace(r, qh=q) for r, q in
                               zip(self.rows, [-32768, 32767, 32766])]))
        self.assertFalse(gain([replace(r, qh=q) for r, q in
                               zip(self.rows, [50, 291, 292])]))

    def test_stale_or_missing_data(self):
        for data in ("", "200.00 412.00\n" + SAMPLE, "124.00 412.00\n",
                     "124.00 412.00\n" + SAMPLE + "\n" + SAMPLE,
                     "124.00 412.00\n" + SAMPLE[:-1]):
            self.assertRaises(ValueError, parse, data)
