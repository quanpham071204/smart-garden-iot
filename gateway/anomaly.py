"""T09: sliding-window z-score anomaly detector."""
from collections import defaultdict, deque
from statistics import mean, pstdev


class ZScoreDetector:
    """Keeps a window per (device, key); flags values far from the window mean."""

    def __init__(self, window=30, min_samples=10, threshold=3.0, min_std=0.5, max_run=5):
        self.window = window
        self.min_samples = min_samples
        self.threshold = threshold
        self.min_std = min_std   # floor on std so tiny noise is not flagged
        self.max_run = max_run   # after this many anomalies in a row, accept the new level
        self._buf = defaultdict(lambda: deque(maxlen=window))
        self._run = defaultdict(int)

    def check(self, device, key, value):
        """Return (is_anomaly, z, mean, std). The value is tested against the
        window BEFORE it is added, so a spike does not hide itself."""
        k = (device, key)
        buf = self._buf[k]
        result = (False, 0.0, value, 0.0)
        if len(buf) >= self.min_samples:
            m = mean(buf)
            s = max(pstdev(buf), self.min_std)
            z = (value - m) / s
            result = (abs(z) > self.threshold, z, m, s)
        if result[0]:
            self._run[k] += 1
            if self._run[k] >= self.max_run:   # level shift, not a spike: re-learn
                buf.clear()
                buf.append(value)
                self._run[k] = 0
        else:
            self._run[k] = 0
            buf.append(value)
        return result
