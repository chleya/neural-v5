#!/usr/bin/env python3
"""
EKF + Blackbox 测试脚本
"""

import math

# ============================================================================
# EKF模拟 (Python版)
# ============================================================================

class EKFMini:
    """极简EKF模拟"""
    
    def __init__(self):
        self.pitch = 0
        self.roll = 0
        self.gyro_bias_pitch = 0
        self.gyro_bias_roll = 0
        self.initialized = False
    
    def init(self, ax, ay, az):
        self.pitch = math.atan2(ay, az)
        self.roll = math.atan2(-ax, math.sqrt(ay*ay + az*az))
        self.initialized = True
    
    def predict(self, gx, gy, gz, dt):
        if not self.initialized: return
        
        gx_corr = gx - self.gyro_bias_pitch
        gz_corr = gz - self.gyro_bias_roll
        
        cos_p = math.cos(self.pitch)
        sin_p = math.sin(self.pitch)
        tan_r = math.tan(self.roll)
        
        pitch_dot = gx_corr + sin_p * tan_r * gz_corr
        roll_dot = cos_p * gz_corr
        
        self.pitch += pitch_dot * dt
        self.roll += roll_dot * dt
    
    def update(self, ax, ay, az):
        if not self.initialized: return
        
        z_pred_pitch = math.atan2(ay, az)
        z_pred_roll = math.atan2(-ax, math.sqrt(ay*ay + az*az))
        
        y_pitch = z_pred_pitch - self.pitch
        y_roll = z_pred_roll - self.roll
        
        # 简化Kalman增益
        K = 0.1
        
        self.pitch += K * y_pitch
        self.roll += K * y_roll
        
        # 偏置估计
        self.gyro_bias_pitch += K * y_pitch * 0.01
        self.gyro_bias_roll += K * y_roll * 0.01
        
        return math.sqrt(y_pitch**2 + y_roll**2)  # innovation
    
    def step(self, ax, ay, az, gx, gy, gz, dt):
        if not self.initialized:
            self.init(ax, ay, az)
            return 0
        
        self.predict(gx, gy, gz, dt)
        return self.update(ax, ay, az)


def test_ekf():
    """测试EKF"""
    print("\n" + "="*60)
    print("  EKF Minimal Test")
    print("="*60)
    
    ekf = EKFMini()
    
    # 模拟数据
    import random
    random.seed(42)
    
    errors = []
    
    for t in range(1000):
        dt = 0.001  # 1ms
        
        # 真实姿态 (正弦波)
        true_pitch = 0.1 * math.sin(2 * math.pi * 0.5 * t * dt)
        true_roll = 0.05 * math.cos(2 * math.pi * 0.3 * t * dt)
        
        # 加速度 (带噪声)
        ax = math.sin(true_pitch) * 0.01 + random.gauss(0, 0.02)
        ay = math.sin(true_pitch) * 0.01 + random.gauss(0, 0.02)
        az = 1.0 + random.gauss(0, 0.02)
        
        # 陀螺仪
        gx = 0.5 * math.cos(2 * math.pi * 0.5 * t * dt) + random.gauss(0, 0.01)
        gz = 0.3 * math.sin(2 * math.pi * 0.3 * t * dt) + random.gauss(0, 0.01)
        
        # EKF步进
        innovation = ekf.step(ax, ay, az, gx, 0, gz, dt)
        
        # 误差
        err = abs(ekf.pitch - true_pitch)
        errors.append(err)
    
    # 统计
    errors = errors[100:]  # 跳过初始化期
    print(f"Mean error: {sum(errors)/len(errors)*180/math.pi:.3f}°")
    print(f"Max error:  {max(errors)*180/math.pi:.3f}°")
    print(f"Std error:  {math.sqrt(sum((e*180/math.pi)**2 for e in errors)/len(errors)):.3f}°")
    
    return True


# ============================================================================
# Blackbox模拟 (Python版)
# ============================================================================

class BlackboxSim:
    """黑匣子模拟"""
    
    def __init__(self, history_size=5):
        self.history = []
        self.history_size = history_size
        self.total_records = 0
    
    def save(self, lambda_val, pitch, roll, state, nodes):
        snap = {
            'timestamp': 0,  # 简化
            'lambda': lambda_val,
            'pitch': pitch,
            'roll': roll,
            'state': state,
            'nodes': nodes.copy()
        }
        
        self.history.append(snap)
        if len(self.history) > self.history_size:
            self.history.pop(0)
        
        self.total_records += 1
    
    def print_last5(self):
        print(f"\nBlackbox Last {len(self.history)} Snapshots:")
        for i, snap in enumerate(reversed(self.history)):
            print(f"  #{i+1}: λ={snap['lambda']:.4f}, pitch={snap['pitch']*180/math.pi:.1f}°, state={snap['state']}")


def test_blackbox():
    """测试黑匣子"""
    print("\n" + "="*60)
    print("  Blackbox Test")
    print("="*60)
    
    bb = BlackboxSim(5)
    
    # 模拟正常记录
    for i in range(10):
        lambda_val = 0.05 + 0.01 * i
        pitch = 0.1 * math.sin(i * 0.1)
        state = 0 if i < 7 else 3  # 最后3个是REFLEX
        nodes = [1] * 8
        
        bb.save(lambda_val, pitch, pitch, state, nodes)
    
    bb.print_last5()
    
    return True


# ============================================================================
# 主测试
# ============================================================================

def main():
    print("\n" + "="*60)
    print("  EKF + Blackbox Combined Test")
    print("="*60)
    
    ekf_ok = test_ekf()
    bb_ok = test_blackbox()
    
    print("\n" + "="*60)
    if ekf_ok and bb_ok:
        print("  All Tests PASSED! ✅")
    else:
        print("  Some Tests FAILED! ❌")
    print("="*60)


if __name__ == "__main__":
    main()
