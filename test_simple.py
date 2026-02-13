#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Neural-v5 Feature Test (Simplified)
"""

import math
import sys

# Config
SMOOTH_ALPHA = 0.8

class MockPosture:
    def __init__(self):
        self.imu = [0.0, 0.0, 1.0]
        self.fall_risk = 0.1
        self.consensus_conf = 1.0
        self.balance_margin = 0.8

class Extractor:
    def __init__(self):
        self.last_risk = 0.0
    
    def norm_log(self, x):
        if x <= 0: return 0.0
        return math.log(1 + x) / math.log(101)
    
    def clamp(self, x, min_v, max_v):
        return max(min_v, min(x, max_v))
    
    def get_state(self, p):
        raw = {
            'var': self.norm_log(sum((p.imu[i] - (0 if i<2 else 1))**2 for i in range(3))),
            'trend': self.clamp(p.fall_risk - self.last_risk, -1, 1),
            'cons': self.clamp(abs(1.0 - p.consensus_conf), 0, 1),
            'margin': p.balance_margin
        }
        self.last_risk = p.fall_risk
        return raw

def test():
    p = MockPosture()
    e = Extractor()
    
    print("="*60)
    print("Neural-v5 Feature Test (B1 Phase)")
    print("="*60)
    
    # Scenario 1: Normal
    print("\n[Scenario 1: Smooth Floor]")
    p.imu = [0.0, 0.0, 1.0]
    p.fall_risk = 0.1
    p.balance_margin = 0.8
    s = e.get_state(p)
    print(f"  var={s['var']:.4f} (exp~0), trend={s['trend']:.4f}, margin={s['margin']:.4f}")
    
    # Scenario 2: Gravel
    print("\n[Scenario 2: Gravel Terrain]")
    p.imu = [0.1, 0.05, 1.05]
    p.fall_risk = 0.3
    p.balance_margin = 0.5
    s = e.get_state(p)
    print(f"  var={s['var']:.4f} (exp~0.2), trend={s['trend']:.4f}, cons={s['cons']:.4f}")
    
    # Scenario 3: Disturbance
    print("\n[Scenario 3: Disturbance]")
    p.fall_risk = 0.6
    s = e.get_state(p)
    print(f"  trend={s['trend']:.4f} (exp>0.3), margin={s['margin']:.4f} (exp<0.4)")
    
    # Monotonicity
    print("\n[Monotonicity Test]")
    trends = []
    for risk in [0.1, 0.3, 0.5, 0.7, 0.9]:
        p.fall_risk = risk
        s = e.get_state(p)
        trends.append(s['trend'])
        print(f"  risk={risk:.1f} -> trend={s['trend']:.4f}")
    
    print("\n" + "="*60)
    print("Test Complete!")
    print("="*60)

if __name__ == "__main__":
    test()
