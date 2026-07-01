from tensorflow.keras import layers, models


def _tiny_ds_cnn(input_shape, num_classes, base_channels):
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


def _ds_block(x, filters, strides=(1, 1), name="ds"):
    x = layers.DepthwiseConv2D(
        (3, 3),
        strides=(1, 1),
        padding="same",
        use_bias=False,
        name=f"{name}_dw",
    )(x)
    x = layers.BatchNormalization(name=f"{name}_dw_bn")(x)
    x = layers.ReLU(name=f"{name}_dw_relu")(x)
    if strides != (1, 1):
        x = layers.MaxPooling2D(
            pool_size=strides,
            strides=strides,
            padding="same",
            name=f"{name}_pool",
        )(x)
    x = layers.Conv2D(filters, (1, 1), padding="same", use_bias=False, name=f"{name}_pw")(x)
    x = layers.BatchNormalization(name=f"{name}_pw_bn")(x)
    x = layers.ReLU(name=f"{name}_pw_relu")(x)
    return x


def _small_ds_cnn(input_shape, num_classes, base_channels):
    """Still MCU-sized, but less starved than the tiny baseline."""
    inputs = layers.Input(shape=input_shape)

    x = layers.Conv2D(
        base_channels,
        (3, 3),
        strides=(2, 1),
        padding="same",
        use_bias=False,
        name="stem_conv",
    )(inputs)
    x = layers.BatchNormalization(name="stem_bn")(x)
    x = layers.ReLU(name="stem_relu")(x)

    x = _ds_block(x, base_channels, name="block1")
    x = _ds_block(x, base_channels + 8, strides=(2, 1), name="block2")
    x = _ds_block(x, base_channels * 2, strides=(2, 2), name="block3")

    x = layers.GlobalAveragePooling2D(name="global_pool")(x)
    outputs = layers.Dense(num_classes, name="logits")(x)
    return models.Model(inputs=inputs, outputs=outputs, name="kws_small_ds_cnn")


def _small_plus_ds_cnn(input_shape, num_classes, base_channels):
    """Better small candidate: still U5-friendly, but with more capacity."""
    inputs = layers.Input(shape=input_shape)

    x = layers.Conv2D(
        base_channels,
        (3, 3),
        strides=(2, 1),
        padding="same",
        use_bias=False,
        name="stem_conv",
    )(inputs)
    x = layers.BatchNormalization(name="stem_bn")(x)
    x = layers.ReLU(name="stem_relu")(x)

    x = _ds_block(x, base_channels, name="block1")
    x = _ds_block(x, base_channels + 8, strides=(2, 1), name="block2")
    x = _ds_block(x, base_channels * 2, strides=(2, 2), name="block3")
    x = _ds_block(x, base_channels * 2 + 16, strides=(2, 1), name="block4")

    x = layers.GlobalAveragePooling2D(name="global_pool")(x)
    x = layers.Dropout(0.10, name="dropout")(x)
    outputs = layers.Dense(num_classes, name="logits")(x)
    return models.Model(inputs=inputs, outputs=outputs, name="kws_small_plus_ds_cnn")


def _conv_block(x, filters, strides=(1, 1), name="conv"):
    x = layers.Conv2D(
        filters,
        (3, 3),
        strides=strides,
        padding="same",
        use_bias=False,
        name=f"{name}_conv",
    )(x)
    x = layers.BatchNormalization(name=f"{name}_bn")(x)
    x = layers.ReLU(name=f"{name}_relu")(x)
    return x


def _conv_stack(x, filters, repeats=2, first_strides=(1, 1), name="stack"):
    """Stack standard Conv2D blocks while keeping every op Cube.AI/NPU friendly."""
    for index in range(repeats):
        strides = first_strides if index == 0 else (1, 1)
        x = _conv_block(x, filters, strides=strides, name=f"{name}_{index + 1}")
    return x


def _n6_wide_cnn(input_shape, num_classes, base_channels):
    """N6-oriented candidate: standard convolutions to keep Neural-ART busy."""
    inputs = layers.Input(shape=input_shape)

    x = _conv_block(inputs, base_channels, name="stem")
    x = _conv_block(x, base_channels + 16, strides=(2, 1), name="conv1")
    x = _conv_block(x, base_channels * 2, strides=(2, 1), name="conv2")
    x = _conv_block(x, base_channels * 3, strides=(2, 2), name="conv3")
    x = _conv_block(x, base_channels * 4, strides=(2, 1), name="conv4")

    x = layers.Conv2D(
        base_channels * 4,
        (1, 1),
        padding="same",
        use_bias=False,
        name="mix_conv",
    )(x)
    x = layers.BatchNormalization(name="mix_bn")(x)
    x = layers.ReLU(name="mix_relu")(x)

    x = layers.GlobalAveragePooling2D(name="global_pool")(x)
    x = layers.Dropout(0.20, name="dropout")(x)
    outputs = layers.Dense(num_classes, name="logits")(x)
    return models.Model(inputs=inputs, outputs=outputs, name="kws_n6_wide_cnn")


def _n6_compact_cnn(input_shape, num_classes, base_channels):
    """Middle candidate: smaller than n6_wide, but still Neural-ART friendly."""
    inputs = layers.Input(shape=input_shape)

    x = _conv_block(inputs, base_channels, name="stem")
    x = _conv_block(x, base_channels + 8, strides=(2, 1), name="conv1")
    x = _conv_block(x, base_channels * 2, strides=(2, 1), name="conv2")
    x = _conv_block(x, base_channels * 3, strides=(2, 2), name="conv3")

    x = layers.Conv2D(
        base_channels * 3,
        (1, 1),
        padding="same",
        use_bias=False,
        name="mix_conv",
    )(x)
    x = layers.BatchNormalization(name="mix_bn")(x)
    x = layers.ReLU(name="mix_relu")(x)

    x = layers.GlobalAveragePooling2D(name="global_pool")(x)
    x = layers.Dropout(0.25, name="dropout")(x)
    outputs = layers.Dense(num_classes, name="logits")(x)
    return models.Model(inputs=inputs, outputs=outputs, name="kws_n6_compact_cnn")


def _n6_logmel_compact_cnn(input_shape, num_classes, base_channels):
    """Compact standard-conv model for wider log-mel features.

    The first two blocks downsample both time and frequency so 40-bin log-mel
    inputs stay affordable while still using Neural-ART-friendly Conv2D layers.
    """
    inputs = layers.Input(shape=input_shape)

    x = _conv_block(inputs, base_channels, strides=(2, 2), name="stem")
    x = _conv_block(x, base_channels + 8, strides=(2, 2), name="conv1")
    x = _conv_block(x, base_channels * 2, strides=(2, 1), name="conv2")
    x = _conv_block(x, base_channels * 3, strides=(2, 2), name="conv3")

    x = layers.Conv2D(
        base_channels * 3,
        (1, 1),
        padding="same",
        use_bias=False,
        name="mix_conv",
    )(x)
    x = layers.BatchNormalization(name="mix_bn")(x)
    x = layers.ReLU(name="mix_relu")(x)

    x = layers.GlobalAveragePooling2D(name="global_pool")(x)
    x = layers.Dropout(0.20, name="dropout")(x)
    outputs = layers.Dense(num_classes, name="logits")(x)
    return models.Model(inputs=inputs, outputs=outputs, name="kws_n6_logmel_compact_cnn")


def _n6_logmel_time_cnn(input_shape, num_classes, base_channels):
    """Log-mel model that preserves more early time detail.

    The clean compact model downsamples time and frequency immediately. This
    variant only downsamples frequency in the stem, then downsamples time later.
    It costs more MACC, but targets short-word confusions such as three/tree and
    four/forward without changing the feature pipeline.
    """
    inputs = layers.Input(shape=input_shape)

    x = _conv_block(inputs, base_channels, strides=(1, 2), name="stem")
    x = _conv_block(x, base_channels + 8, strides=(2, 2), name="conv1")
    x = _conv_block(x, base_channels * 2, strides=(2, 1), name="conv2")
    x = _conv_block(x, base_channels * 3, strides=(2, 2), name="conv3")

    x = layers.Conv2D(
        base_channels * 3,
        (1, 1),
        padding="same",
        use_bias=False,
        name="mix_conv",
    )(x)
    x = layers.BatchNormalization(name="mix_bn")(x)
    x = layers.ReLU(name="mix_relu")(x)

    x = layers.GlobalAveragePooling2D(name="global_pool")(x)
    x = layers.Dropout(0.25, name="dropout")(x)
    outputs = layers.Dense(num_classes, name="logits")(x)
    return models.Model(inputs=inputs, outputs=outputs, name="kws_n6_logmel_time_cnn")


def _n6_logmel_accuracy_cnn(input_shape, num_classes, base_channels):
    """Higher-capacity log-mel CNN for accuracy hunting.

    This variant deliberately spends more MACC than the current compact model.
    It keeps only Conv2D/BatchNorm/ReLU/GAP/Dense ops so Cube.AI and Neural-ART
    still see a straightforward dense graph, but it preserves more early time
    detail and adds same-resolution conv blocks before each downsample.
    """
    inputs = layers.Input(shape=input_shape)

    x = _conv_stack(
        inputs,
        base_channels,
        repeats=2,
        first_strides=(1, 2),
        name="stem",
    )
    x = _conv_stack(
        x,
        base_channels * 2,
        repeats=2,
        first_strides=(2, 2),
        name="stage1",
    )
    x = _conv_stack(
        x,
        base_channels * 3,
        repeats=2,
        first_strides=(2, 1),
        name="stage2",
    )
    x = _conv_stack(
        x,
        base_channels * 4,
        repeats=2,
        first_strides=(2, 2),
        name="stage3",
    )

    x = layers.Conv2D(
        base_channels * 4,
        (1, 1),
        padding="same",
        use_bias=False,
        name="mix_conv",
    )(x)
    x = layers.BatchNormalization(name="mix_bn")(x)
    x = layers.ReLU(name="mix_relu")(x)

    x = layers.GlobalAveragePooling2D(name="global_pool")(x)
    x = layers.Dropout(0.30, name="dropout")(x)
    outputs = layers.Dense(num_classes, name="logits")(x)
    return models.Model(inputs=inputs, outputs=outputs, name="kws_n6_logmel_accuracy_cnn")


def build_model(input_shape=(49, 10, 1), num_classes=12, base_channels=16, variant="tiny"):
    """Build an int8-friendly keyword-spotting CNN."""
    if variant == "tiny":
        return _tiny_ds_cnn(input_shape, num_classes, base_channels)
    if variant == "small":
        return _small_ds_cnn(input_shape, num_classes, base_channels)
    if variant == "small_plus":
        return _small_plus_ds_cnn(input_shape, num_classes, base_channels)
    if variant == "n6_wide":
        return _n6_wide_cnn(input_shape, num_classes, base_channels)
    if variant == "n6_compact":
        return _n6_compact_cnn(input_shape, num_classes, base_channels)
    if variant == "n6_logmel_compact":
        return _n6_logmel_compact_cnn(input_shape, num_classes, base_channels)
    if variant == "n6_logmel_time":
        return _n6_logmel_time_cnn(input_shape, num_classes, base_channels)
    if variant == "n6_logmel_accuracy":
        return _n6_logmel_accuracy_cnn(input_shape, num_classes, base_channels)
    raise ValueError(f"Unknown model variant: {variant}")
