from algorithms.compression import compress_rf_data
from algorithms.filtering import lowpass_filter
from algorithms.quantization import quantize_rf_data
from algorithms.log_bw_reduction import log_bandwidth_reduction
from algorithms.log_amp import log_amplifier
import matplotlib.pyplot as plt
import pandas as pd
import numpy as np

def main():

    # Read RF data
    file_path = 'data/ultrasound_signals.csv'
    data = pd.read_csv(file_path)
    t = data['Time']
    signal = data['Signal']

    # Available Algorithms
    '''
    log_red_signal = log_bandwidth_reduction(signal, fs=1000)
    log_amp_signal = log_amplifier(signal)
    compressed_signal = compress_rf_data(signal)
    filtered_signal = lowpass_filter(compressed_signal, cutoff=50, fs=1000)
    quantized_signal = quantize_rf_data(filtered_signal, num_levels=256)
    '''

    # Active Algorithms
    compressed_signal =  compress_rf_data(data)
    log_amp_signal = log_amplifier(signal)
    log_amp_compressed_signal = log_amplifier(compressed_signal)

    plt.figure(figsize=(15, 10))

    plt.subplot(4, 1, 1)
    plt.plot(t, signal, label='Original Signal')
    plt.title('Original Signal')
    plt.xlabel('Time (s)')
    plt.ylabel('Amplitude')
    plt.legend()

    plt.subplot(4, 1, 2)
    plt.plot(t, compressed_signal, label='Compressed Signal')
    plt.title('Compressed Signal')
    plt.xlabel('Time (s)')
    plt.ylabel('Amplitude')
    plt.legend()

    plt.subplot(4, 1, 3)
    plt.plot(t, log_amp_signal, label='Log amp original signal')
    plt.title('Log amp original signal')
    plt.xlabel('Time (s)')
    plt.ylabel('Amplitude')
    plt.legend()

    plt.subplot(4, 1, 3)
    plt.plot(t, log_amp_compressed_signal, label='Log amp compressed signal', color='orange')
    plt.legend()
    '''
    plt.subplot(4, 1, 3)
    plt.plot(filtered_data['Time'], filtered_data['Signal'], label='Filtered Signal', color='orange')
    plt.title('Filtered Signal (Low-Pass)')
    plt.xlabel('Time (s)')
    plt.ylabel('Amplitude')
    plt.legend()

    plt.subplot(4, 1, 4)
    plt.plot(quantized_data['Time'], quantized_data['Signal'], label='quantized Signal', color='green')
    plt.title('Quantized Signal')
    plt.xlabel('Time (s)')
    plt.ylabel('Amplitude')
    plt.legend()
    '''
    plt.tight_layout()
    plt.show()

if __name__ == '__main__':
    main()
