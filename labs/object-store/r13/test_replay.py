import unittest
from replay import replay, traces


class ReplayTest(unittest.TestCase):
    def test_exact(self):
        # One byte per microsecond. Wait 2048 us before issuing a refill.
        self.assertEqual(replay([1024], 1, 1000000, 4),
                         (3072, 1024, 2560, 0, 0, ''))
        self.assertEqual(replay([3000], 1, 1000000, 4)[3:], (1, 952, 4096))
        # Two simultaneous empty streams, one stays empty through the next page.
        self.assertEqual(replay([3000, 100], 2, 1000000, 4)[3:], (2, 2004, 4096))

    def test_matrix(self):
        for (_, n), times in traces().items():
            if not n:
                continue
            for rate in (96000, 144000, 192000, 288000, 384000, 576000):
                self.assertEqual(replay(times, n, rate, 8)[3] == 0,
                                 n * rate <= 1536000)

    def test_margin(self):
        for source, expected in [('sf2', [0, 0, 45]), ('wav', [0, 0, 236])]:
            times = traces()[source, 8]
            self.assertEqual([replay([t + delay for t in times], 8, 192000, 8)[3]
                              for delay in (100, 200, 250)], expected)


if __name__ == '__main__':
    unittest.main()
