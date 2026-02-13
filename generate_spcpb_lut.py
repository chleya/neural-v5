#!/usr/bin/env python3
"""
SPCPB LUT 生成器
生成 λ_max = 0.015 × (∑w)^0.72 的查表
"""

import math

def generate_lut():
    print("/*")
    print(" * SPCPB 查找表")
    print(" * 自动生成: generate_spcpb_lut.py")
    print(" * 公式: lambda_max = 0.015 × (weighted_sum)^0.72")
    print(" */")
    print("")
    print("static const float SPCPB_LUT[201] = {")
    
    for i in range(0, 201):
        w_sum = i / 10.0  # 0.0 ~ 20.0
        val = 0.015 * math.pow(w_sum, 0.72)
        
        if (i + 1) % 8 == 0:
            print(f"    {val:.4f}f,  // {i//10}.{i%10}")
        else:
            print(f"    {val:.4f}f,", end="")
        
        if i < 200:
            print("")
        else:
            print(" // End of LUT")
    
    print("};")
    print("")
    print("/*")
    print(" * v5_spcpb_lookup - SPCPB查表")
    print(" * @param weighted_sum: 加权和 (0~20)")
    print(" * @return: lambda_max边界值")
    print(" */")
    print("float v5_spcpb_lookup(float weighted_sum)")
    print("{")
    print("    uint16_t idx = (uint16_t)(weighted_sum * 10.0f);")
    print("    if (idx > 200) idx = 200;")
    print("    return SPCPB_LUT[idx];")
    print("}")
    print("")
    print("/*")
    print(" * v5_spcpb_lookup_safe - 安全查表 (带边界)")
    print(" */")
    print("float v5_spcpb_lookup_safe(float weighted_sum)")
    print("{")
    print("    if (weighted_sum <= 0.0f)")
    print("        return 0.0f;  // 避免除零")
    print("    if (weighted_sum >= 20.0f)")
    print("        return SPCPB_LUT[200];")
    print("    return v5_spcpb_lookup(weighted_sum);")
    print("}")

def generate_partial_lut():
    """生成部分LUT示例 (前20项)"""
    print("\n\n/* 前20项预览 (用于验证) */")
    print("/*")
    print(" * Index | weighted_sum | lambda_max")
    print(" *-------|--------------|------------")
    for i in range(0, 20):
        w_sum = i / 10.0
        val = 0.015 * math.pow(w_sum, 0.72)
        print(f" *  {i:3d}   |    {w_sum:4.1f}     |   {val:.4f}")
    print(" */")

if __name__ == "__main__":
    print("="*60)
    print("  SPCPB LUT Generator")
    print("  公式: λ_max = 0.015 × (∑w)^0.72")
    print("="*60)
    generate_lut()
    generate_partial_lut()
    print("\n/* 使用方法:")
    print(" * 1. 运行: python generate_spcpb_lut.py > spcpb_lut.c")
    print(" * 2. 复制输出到 v5_spcpb_lut.h")
    print(" */")
