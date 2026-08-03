import tensorflow as tf
from .config import (
    SAMPLE_RATE, FRAME_LENGTH, FRAME_STEP, FFT_LENGTH,
    NUM_MEL_BINS, NUM_MFCC
)

def compute_mfccs(waveforms):
    stfts = tf.signal.stft(
        waveforms,
        frame_length=FRAME_LENGTH,
        frame_step=FRAME_STEP,
        fft_length=FFT_LENGTH
    )
    spectrograms = tf.abs(stfts)

    num_spectrogram_bins = spectrograms.shape[-1]
    mel_weight_matrix = tf.signal.linear_to_mel_weight_matrix(
        num_mel_bins=NUM_MEL_BINS,
        num_spectrogram_bins=num_spectrogram_bins,
        sample_rate=SAMPLE_RATE,
        lower_edge_hertz=20.0,
        upper_edge_hertz=4000.0,
    )

    mel_spectrograms = tf.tensordot(spectrograms, mel_weight_matrix, axes=1)
    log_mel = tf.math.log(mel_spectrograms + 1e-6)
    mfccs = tf.signal.mfccs_from_log_mel_spectrograms(log_mel)[..., :NUM_MFCC]

    return tf.expand_dims(mfccs, axis=-1)  # [N, 49, 10, 1]
