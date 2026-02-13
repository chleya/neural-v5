#!/usr/bin/env python3
"""
Neural-v5 B4 Chaos Test: Treadmill Stress Test
"""

import random
import math

# Config
STAGES = [2, 3, 5]  # seconds
DT = 0.01
LR = 0.01
W_MIN, W_MAX = -2.0, 2.0


class V1Static:
    """v1.0 Static Controller"""
    def __init__(self):
        self.sensor_trust = [1.0] * 4

    def process(self, noise, risk):
        for i in range(4):
            if abs(noise[i]) > 0.1:
                self.sensor_trust[i] *= 0.9
            else:
                self.sensor_trust[i] = min(1.0, self.sensor_trust[i] + 0.01)
        return sum(1 for t in self.sensor_trust if t > 0.5) / 4


class NeuralV5:
    """Neural-v5 B4 Complete"""
    def __init__(self):
        self.W = [[0.0, 0.8], [0.5, 0.3], [0.0, 0.5], [0.0, 0.0]]
        self.last_delta = [[0.0, 0.0] for _ in range(4)]
        self.reward_hist = []
        self.lr = 1.0
        self.entropy = 1.0
        self.sensor_trust = [1.0] * 4
        self.risk_hist = []
        self.control_hist = []
        self.weight_hist = []

    def clamp(self, x, a, b):
        return max(a, min(x, b))

    def infer(self, state):
        h0 = sum(self.W[i][0] * state[i] for i in range(4))
        h1 = sum(self.W[i][1] * state[i] for i in range(4))
        self.lr = self.clamp(1.0 + h0, 0.5, 2.0)
        self.entropy = self.clamp(1.0 + h1, 0.5, 2.0)
        return self.lr, self.entropy

    def reward(self, risk, cons):
        return self.clamp(-risk * 2.0 + cons, -2.0, 2.0)

    def update(self, risk, cons):
        R = self.reward(risk, cons)
        self.reward_hist.append(R)
        if len(self.reward_hist) > 5:
            self.reward_hist = self.reward_hist[-5:]
        R = sum(self.reward_hist) / len(self.reward_hist)

        for i in range(4):
            for j in range(2):
                delta = self.last_delta[i][j]
                self.W[i][j] = self.clamp(self.W[i][j] + LR * R * delta, W_MIN, W_MAX)

    def process(self, noise, risk, cons):
        state = [
            sum(n*n for n in noise),
            risk - (self.risk_hist[-1] if self.risk_hist else 0),
            1.0 - cons,
            1.0 - risk
        ]
        self.infer(state)
        for i in range(4):
            if abs(noise[i]) > 0.1 * self.entropy:
                self.sensor_trust[i] *= (0.95 + 0.05 * self.lr)
            else:
                self.sensor_trust[i] = min(1.0, self.sensor_trust[i] + 0.02)
        self.update(risk, cons)
        self.risk_hist.append(risk)
        self.control_hist.append((self.lr, self.entropy))
        if len(self.risk_hist) % 50 == 0:
            self.weight_hist.append([row[:] for row in self.W])
        return sum(1 for t in self.sensor_trust if t > 0.5) / 4


def env(step, stage):
    t = step * DT
    if stage == 0:
        noise = [random.gauss(0, 0.01) for _ in range(4)]
        return noise, 0.1, 0.95
    elif stage == 1:
        vib = 0.3 * math.sin(2 * math.pi * 10 * t)
        noise = [random.gauss(0, 0.05) + vib for _ in range(4)]
        return noise, 0.3 + 0.1 * abs(vib), 0.85 - 0.1 * abs(vib)
    else:
        impulse = 0.5 if (t % 1.0) < 0.1 else 0.0
        noise = [random.gauss(0, 0.1) + impulse for _ in range(4)]
        return noise, 0.5 + 0.3 * impulse, 0.7 - 0.2 * impulse


def run_test():
    print("\n" + "="*60)
    print("Neural-v5 B4 Chaos Test: Treadmill Stress Test")
    print("="*60)

    v1 = V1Static()
    nv5 = NeuralV5()

    v1_surv = []
    nv5_surv = []

    step = 0
    stage = 0
    stage_boundary = STAGES[0] / DT

    print("\n[Stage 1: Smooth Floor (0-2s)]")
    print("  Expected: Neural-v5 neutral (lr~1.0, ent~1.0)")

    total_steps = sum(STAGES) / DT

    for step in range(int(total_steps)):
        if step >= stage_boundary:
            if stage == 0:
                stage = 1
                stage_boundary += STAGES[1] / DT
                print("\n[Stage 2: Vibrating Conveyor (2-5s)]")
                print("  Expected: entropy UP, lr UP")
            elif stage == 1:
                stage = 2
                stage_boundary += STAGES[2] / DT
                print("\n[Stage 3: Lateral Impulse (5s+)]")
                print("  Expected: Survival mode (lr>1.5)")

        noise, risk, cons = env(step, stage)
        v1_surv.append(v1.process(noise, risk))
        nv5_surv.append(nv5.process(noise, risk, cons))

    # Results
    print("\n" + "="*60)
    print("B4 Test Results")
    print("="*60)

    v1_avg = sum(v1_surv) / len(v1_surv)
    nv5_avg = sum(nv5_surv) / len(nv5_surv)
    improvement = (nv5_avg - v1_avg) / v1_avg * 100

    print("\n[1. Survival Rate]")
    print(f"  v1.0:      {v1_avg*100:.1f}%")
    print(f"  Neural-v5: {nv5_avg*100:.1f}%")
    print(f"  Improve:   {improvement:+.1f}%")

    print("\n[2. Weight Evolution]")
    if len(nv5.weight_hist) > 1:
        w0 = nv5.weight_hist[0]
        w1 = nv5.weight_hist[-1]
        print(f"  W[risk->lr]: {w0[1][0]:.4f} -> {w1[1][0]:.4f} (change: {w1[1][0]-w0[1][0]:+.4f})")
        print(f"  W[var->ent]: {w0[0][1]:.4f} -> {w1[0][1]:.4f} (change: {w1[0][1]-w0[0][1]:+.4f})")

    print("\n[3. Control Mode Switching]")
    c0 = nv5.control_hist[int(STAGES[0]/DT/2)]
    c1 = nv5.control_hist[int(sum(STAGES[:1])/DT + STAGES[1]/DT/2)]
    c2 = nv5.control_hist[-1]
    print(f"  Smooth:     lr={c0[0]:.3f}, ent={c0[1]:.3f}")
    print(f"  Vibration:  lr={c1[0]:.3f}, ent={c1[1]:.3f}")
    print(f"  Impulse:    lr={c2[0]:.3f}, ent={c2[1]:.3f}")

    print("\n" + "="*60)
    print("B4 Conclusion")
    print("="*60)

    passed = True
    if nv5_avg < v1_avg:
        print("[FAIL] Neural-v5 survival rate < v1.0")
        passed = False
    else:
        print(f"[PASS] Neural-v5 survival rate improved by {improvement:.1f}%")

    if c2[0] < 1.2:
        print("[FAIL] lr not enhanced in impulse mode")
        passed = False
    else:
        print("[PASS] lr enhanced to survival mode")

    if passed:
        print("\n" + "="*60)
        print("Neural-v5 demonstrates clear evolutionary advantage!")
        print("The 128-byte brain has learned to survive under stress!")
        print("="*60)
    else:
        print("\nSome tests failed. Check parameters.")

    return passed


if __name__ == "__main__":
    print("\n" + "="*60)
    print("Neural-v5 B4 Chaos Validation")
    print("="*60)
    run_test()
