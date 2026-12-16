from openwakeword.model import Model


class WakeWord:
    def __init__(self, cfg):
        self.name = cfg.get("name", "hey_jarvis")
        self.threshold = float(cfg.get("threshold", 0.5))
        self.model = Model(wakeword_models=[self.name], inference_framework="onnx")

    def wait(self, mic):
        for frame in mic.frames():
            self.model.predict(frame)
            score = self.model.prediction_buffer[self.name][-1]
            if score >= self.threshold:
                self.model.reset()
                return
