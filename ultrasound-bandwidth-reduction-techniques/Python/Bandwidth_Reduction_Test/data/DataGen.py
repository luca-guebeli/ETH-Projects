import numpy as np
import pandas as pd
import matplotlib.pyplot as plt

def generate_signal():
    # Define Signal Parameters
    frequencies = [5, 20, 40]  # Frequencies in Hz
    sample_rate = 1000  # Sample rate in Hz
    duration = 1.0  # Duration in seconds

    t = np.linspace(0, duration, int(sample_rate * duration), endpoint=False)
    signal = sum(np.sin(2 * np.pi * f * t) for f in frequencies)

    # Define spike parameters
    num_spikes = 5  # Number of spikes
    spike_amplitude = 5  # Amplitude of spikes
    spike_indices = np.random.choice(len(t), num_spikes, replace=False)  # Random indices for spikes

    # Add spikes to the signal
    for index in spike_indices:
        signal[index] += spike_amplitude * np.random.randn()  # Add random spike

    return t, signal

t,signal = generate_signal()

# Create DataFrame for CSV export
df = pd.DataFrame({
    'Time': t,
    'Signal': signal,
    })

# Save to CSV
df.to_csv('ultrasound_signals.csv', index=False)

# Plotting
plt.figure(figsize=(15, 10))

plt.subplot(3, 1, 1)
plt.plot(t, signal, label='Original Signal')
plt.title('Signal')
plt.xlabel('Time (s)')
plt.ylabel('Amplitude')
plt.legend()

plt.tight_layout()
plt.show()