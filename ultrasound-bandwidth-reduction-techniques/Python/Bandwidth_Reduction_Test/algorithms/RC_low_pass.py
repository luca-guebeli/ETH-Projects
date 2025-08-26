import numpy as np

def rc_low_pass_filter(signal, R, C, dt):

    alpha = dt / (R * C)  # Time constant factor
    output_signal = np.zeros_like(signal)

    # Apply the RC low-pass filter
    for i in range(1, len(signal)):
        output_signal[i] = output_signal[i - 1] + alpha * (signal[i] - output_signal[i - 1])

    return output_signal