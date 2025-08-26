from ..algorithms.log_bw_reduction import log_bandwidth_reduction
import matplotlib.pyplot as plt
import pandas as pd

def main():

    # Read RF data
    file_path = 'data/ultrasound_signals.csv'
    data = pd.read_csv(file_path)

    log_red_signal = log_bandwidth_reduction(data, fs=1000)

    plt.figure(figsize=(15, 10))

    plt.subplot(4, 1, 1)
    plt.plot(data['Time'], data['Signal'], label='Original Signal')
    plt.title('Original Signal')
    plt.xlabel('Time (s)')
    plt.ylabel('Amplitude')
    plt.legend()

    plt.subplot(4, 1, 2)
    plt.plot(data['Time'], log_red_signal, label='Original Signal')
    plt.title('Original Signal')
    plt.xlabel('Time (s)')
    plt.ylabel('Amplitude')
    plt.legend()

    plt.tight_layout()
    plt.show()

if __name__ == '__main__':
    main()