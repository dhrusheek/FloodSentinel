import pandas as pd
import tensorflow as tf
from sklearn.model_selection import train_test_split
from sklearn.preprocessing import LabelEncoder, StandardScaler
import numpy as np

# =========================
# 1. LOAD DATASET
# =========================

df = pd.read_csv("flood_sustained_5000.csv")

# Use sensor value as feature
X = df[["raw_value"]].values
y = df["label"].values

# Encode labels
encoder = LabelEncoder()
y = encoder.fit_transform(y)

# Normalize input
scaler = StandardScaler()
X = scaler.fit_transform(X)

# Split dataset
X_train, X_test, y_train, y_test = train_test_split(
    X, y, test_size=0.2, random_state=42
)

# =========================
# 2. BUILD TINY MODEL
# =========================

model = tf.keras.Sequential([
    tf.keras.layers.Dense(8, activation='relu', input_shape=(1,)),
    tf.keras.layers.Dense(4, activation='relu'),
    tf.keras.layers.Dense(len(np.unique(y)), activation='softmax')
])

model.compile(
    optimizer='adam',
    loss='sparse_categorical_crossentropy',
    metrics=['accuracy']
)

model.fit(X_train, y_train, epochs=40, verbose=1)

# =========================
# 3. TEST ACCURACY
# =========================

loss, acc = model.evaluate(X_test, y_test)
print("Accuracy:", acc)

# =========================
# 4. CONVERT TO TFLITE
# =========================

converter = tf.lite.TFLiteConverter.from_keras_model(model)
converter.optimizations = [tf.lite.Optimize.DEFAULT]

tflite_model = converter.convert()

with open("model.tflite", "wb") as f:
    f.write(tflite_model)

print("TFLite model saved")

# =========================
# 5. CONVERT TO model.h
# =========================

def convert_to_header(model_path, header_path):

    with open(model_path, "rb") as f:
        data = f.read()

    hex_array = ", ".join(f"0x{b:02x}" for b in data)

    header = f"""
#ifndef MODEL_H
#define MODEL_H

const unsigned char model[] = {{
{hex_array}
}};

const unsigned int model_len = {len(data)};

#endif
"""

    with open(header_path, "w") as f:
        f.write(header)

convert_to_header("model.tflite", "model.h")

print("model.h generated in root folder")