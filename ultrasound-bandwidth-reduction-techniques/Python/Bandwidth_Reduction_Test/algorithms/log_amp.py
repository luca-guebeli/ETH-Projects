import numpy as np

def log_amplifier(signal):
    return 1.8 * np.log10(abs(signal)+1)
