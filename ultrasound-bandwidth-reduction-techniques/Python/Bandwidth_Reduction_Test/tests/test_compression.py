import unittest
from ..algorithms.compression import compress_rf_data

class TestCompression(unittest.TestCase):
    def test_compress_rf_data(self):
        result = compress_rf_data('data/ultrasound_signals.csv')
        self.assertEqual(len(result), 4)

if __name__ == '__main__':
    unittest.main()
