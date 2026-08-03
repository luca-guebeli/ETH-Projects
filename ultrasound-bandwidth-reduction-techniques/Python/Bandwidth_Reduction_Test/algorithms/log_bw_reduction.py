import numpy as np
from scipy.fft import fft, ifft, fftfreq


def log_bandwidth_reduction(signal, fs):
    # Apply FFT to the signal
    freqs = fftfreq(len(signal), 1 / fs)
    signal_fft = fft(signal)

    # Logarithmic frequency mapping function
    def log_frequency_mapping(freqs):
        return 1000 * np.log1p(freqs / 100)  # Adjust constants as needed

    # Apply logarithmic bandwidth reduction
    reduced_freqs = log_frequency_mapping(np.abs(freqs))
    reduced_signal_fft = np.zeros_like(signal_fft)

    for i, freq in enumerate(freqs):
        if freq >= 0:
            new_index = int(reduced_freqs[i] * len(signal_fft) / max(reduced_freqs))
            if new_index < len(reduced_signal_fft):
                reduced_signal_fft[new_index] = signal_fft[i]

    # Inverse FFT to reconstruct the signal
    reconstructed_signal = ifft(reduced_signal_fft)

    return reconstructed_signal.real

