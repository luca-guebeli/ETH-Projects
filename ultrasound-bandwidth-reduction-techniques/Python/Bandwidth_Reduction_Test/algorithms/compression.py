from sklearn.preprocessing import QuantileTransformer

def compress_rf_data(data):
    transformer = QuantileTransformer(output_distribution='normal')
    return transformer.fit_transform(data[['Signal']])

