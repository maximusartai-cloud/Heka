from pathlib import Path

from openwakeword.model import Model


class WakeWord:
    def __init__(self, cfg):
        self.name = cfg.get("name", "hey_jarvis")
        self.threshold = float(cfg.get("threshold", 0.5))
        if self.name.endswith((".tflite", ".onnx")) or Path(self.name).exists():
            framework = "tflite" if self.name.endswith(".tflite") else "onnx"
            self.model = Model(wakeword_models=[self.name], inference_framework=framework)
        else:
            self.model = Model(wakeword_models=[self.name], inference_framework="onnx")
        self.keys = list(self.model.prediction_buffer.keys())

    def wait(self, mic):
        for frame in mic.frames():
            self.model.predict(frame)
            score = max(self.model.prediction_buffer[k][-1] for k in self.keys)
            if score >= self.threshold:
                self.model.reset()
                return
