import tensorflow as tf
from .config import (
    SAMPLE_RATE, FRAME_LENGTH, FRAME_STEP, FFT_LENGTH,
    NUM_MEL_BINS, NUM_MFCC
)


def preprocess_waveforms(waveforms, mode="none", rms_target=0.08, rms_floor=0.02):
    """Optional speech preprocessing before feature extraction."""
    if mode in {None, "none"}:
        return waveforms

    waveforms = waveforms - tf.reduce_mean(waveforms, axis=1, keepdims=True)
    if mode == "dc":
        return waveforms

    if mode == "rms":
        rms = tf.sqrt(tf.reduce_mean(tf.square(waveforms), axis=1, keepdims=True) + 1e-9)
        scale = tf.where(rms > rms_floor, rms_target / rms, tf.ones_like(rms))
        return tf.clip_by_value(waveforms * scale, -1.0, 1.0)

    raise ValueError(f"Unknown audio preprocessing mode: {mode}")


def _log_mel_spectrograms(waveforms, num_mel_bins=NUM_MEL_BINS, preprocess="none"):
    waveforms = preprocess_waveforms(waveforms, mode=preprocess)
    stfts = tf.signal.stft(
        waveforms,
        frame_length=FRAME_LENGTH,
        frame_step=FRAME_STEP,
        fft_length=FFT_LENGTH
    )
    spectrograms = tf.square(tf.abs(stfts))

    num_spectrogram_bins = spectrograms.shape[-1]
    mel_weight_matrix = tf.signal.linear_to_mel_weight_matrix(
        num_mel_bins=num_mel_bins,
        num_spectrogram_bins=num_spectrogram_bins,
        sample_rate=SAMPLE_RATE,
        lower_edge_hertz=20.0,
        upper_edge_hertz=4000.0,
    )

    mel_spectrograms = tf.tensordot(spectrograms, mel_weight_matrix, axes=1)
    return tf.math.log(mel_spectrograms + 1e-6)


def compute_mfccs(waveforms, num_mfcc=NUM_MFCC, preprocess="none"):
    log_mel = _log_mel_spectrograms(waveforms, preprocess=preprocess)
    mfccs = tf.signal.mfccs_from_log_mel_spectrograms(log_mel)[..., :num_mfcc]

    return tf.expand_dims(mfccs, axis=-1)  # [N, 49, num_mfcc, 1]


def compute_log_mels(waveforms, num_mel_bins=NUM_MEL_BINS, preprocess="none"):
    log_mel = _log_mel_spectrograms(
        waveforms,
        num_mel_bins=num_mel_bins,
        preprocess=preprocess,
    )
    return tf.expand_dims(log_mel, axis=-1)


def compute_audio_features(
    waveforms,
    feature_type="mfcc",
    num_mfcc=NUM_MFCC,
    num_mel_bins=NUM_MEL_BINS,
    preprocess="none",
):
    if feature_type == "mfcc":
        return compute_mfccs(waveforms, num_mfcc=num_mfcc, preprocess=preprocess)
    if feature_type == "log_mel":
        return compute_log_mels(
            waveforms,
            num_mel_bins=num_mel_bins,
            preprocess=preprocess,
        )
    raise ValueError(f"Unknown feature type: {feature_type}")
