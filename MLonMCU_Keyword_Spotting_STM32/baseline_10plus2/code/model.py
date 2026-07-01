from tensorflow.keras import layers, models

def build_model(input_shape=(49, 10, 1), num_classes=12, base_channels=16):
    """Small depthwise-separable CNN intended for int8 deployment on STM32/TFLM."""
    return models.Sequential([
        layers.Input(shape=input_shape),

        layers.Conv2D(base_channels, (3, 3), strides=(2, 2), padding="same", use_bias=False),
        layers.BatchNormalization(),
        layers.ReLU(),

        layers.DepthwiseConv2D((3, 3), padding="same", use_bias=False),
        layers.BatchNormalization(),
        layers.ReLU(),
        layers.Conv2D(base_channels, (1, 1), padding="same", use_bias=False),
        layers.BatchNormalization(),
        layers.ReLU(),

        layers.DepthwiseConv2D((3, 3), strides=(1, 1), padding="same", use_bias=False),
        layers.BatchNormalization(),
        layers.ReLU(),

        # Downsample only along the time axis; keeps the MFCC axis small and interpretable.
        layers.MaxPooling2D(pool_size=(2, 1), strides=(2, 1), padding="same"),

        layers.Conv2D(base_channels * 2, (1, 1), padding="same", use_bias=False),
        layers.BatchNormalization(),
        layers.ReLU(),

        layers.GlobalAveragePooling2D(),
        layers.Dense(num_classes)
    ])
