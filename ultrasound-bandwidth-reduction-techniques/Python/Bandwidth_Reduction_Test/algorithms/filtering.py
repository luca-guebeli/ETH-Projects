from scipy.signal import butter, sosfiltfilt, cheby1, lfilter

def butter_lowpass_sos(cutoff, fs, order=5):
    nyquist = 0.5 * fs
    normal_cutoff = cutoff / nyquist
    return butter(order, normal_cutoff, btype='low', analog=False, output='sos')

def lowpass_filter(signal, cutoff, fs):
    sos = butter_lowpass_sos(cutoff, fs)
    return sosfiltfilt(sos, signal)

def chebyshev_filter(data, cutoff, fs, order=5):
    nyquist = 0.5 * fs
    normalized_cutoff = cutoff / nyquist

    b, a = cheby1(order, 1, normalized_cutoff, btype='low', analog=False)
    return lfilter(b, a, data)



