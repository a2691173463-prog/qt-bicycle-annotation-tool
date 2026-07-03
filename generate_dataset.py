#!/usr/bin/env python3
"""
生成自行车合成图片和 YOLO 标注文件
用于测试训练流程
"""

import os
import random
from PIL import Image, ImageDraw


def create_bicycle_image(width=640, height=640, output_path=None):
    """创建一张自行车图案的简单合成图"""
    # 创建空白画布
    img = Image.new('RGB', (width, height), color=(220, 220, 220))
    draw = ImageDraw.Draw(img)

    # 随机生成自行车的位置和大小
    scale = random.uniform(0.5, 1.0)
    cx = random.uniform(0.35, 0.65)
    cy = random.uniform(0.45, 0.65)
    x = int(cx * width)
    y = int(cy * height)

    # 颜色
    color_main = (random.randint(20, 80), random.randint(80, 120), random.randint(150, 200))
    color_accent = (50, 50, 200)
    color_wheel = (80, 80, 80)

    wheel_r = int(50 * scale)
    front_wheel = (x - int(80 * scale), y + int(50 * scale))
    rear_wheel = (x + int(80 * scale), y + int(50 * scale))

    # 画前轮
    draw.ellipse([front_wheel[0]-wheel_r, front_wheel[1]-wheel_r,
                  front_wheel[0]+wheel_r, front_wheel[1]+wheel_r],
                 outline=color_wheel, width=3)
    draw.ellipse([front_wheel[0]-5, front_wheel[1]-5,
                  front_wheel[0]+5, front_wheel[1]+5], fill=color_main)

    # 画后轮
    draw.ellipse([rear_wheel[0]-wheel_r, rear_wheel[1]-wheel_r,
                  rear_wheel[0]+wheel_r, rear_wheel[1]+wheel_r],
                 outline=color_wheel, width=3)
    draw.ellipse([rear_wheel[0]-5, rear_wheel[1]-5,
                  rear_wheel[0]+5, rear_wheel[1]+5], fill=color_main)

    # 画车架
    # 座管
    draw.line([(x, y - int(30*scale)), (x - int(30*scale), y - int(60*scale))], fill=color_main, width=4)
    draw.line([(x, y - int(30*scale)), (front_wheel[0], front_wheel[1] - wheel_r)], fill=color_main, width=4)
    # 下管
    draw.line([(x, y - int(30*scale)), (rear_wheel[0], rear_wheel[1] - wheel_r)], fill=color_main, width=4)
    # 后上叉
    draw.line([(x - int(30*scale), y - int(60*scale)), (rear_wheel[0], rear_wheel[1] - wheel_r)], fill=color_main, width=4)
    # 前叉
    draw.line([(front_wheel[0], front_wheel[1] - wheel_r), (x + int(20*scale), y - int(80*scale))], fill=color_main, width=4)
    # 把横
    draw.line([(x + int(20*scale), y - int(80*scale)), (x + int(50*scale), y - int(85*scale))], fill=color_main, width=4)

    # 画车座
    draw.ellipse([x - int(45*scale), y - int(70*scale),
                  x - int(15*scale), y - int(50*scale)], fill=color_accent)

    # 计算自行车边界框
    bike_left = min(front_wheel[0] - wheel_r, rear_wheel[0] - wheel_r) - 20
    bike_right = max(front_wheel[0] + wheel_r, rear_wheel[0] + wheel_r) + 20
    bike_top = y - int(90*scale)
    bike_bottom = max(front_wheel[1], rear_wheel[1]) + wheel_r + 10

    bike_left = max(0, bike_left)
    bike_top = max(0, bike_top)
    bike_right = min(width - 1, bike_right)
    bike_bottom = min(height - 1, bike_bottom)

    # 计算 YOLO 格式
    bbox_w = bike_right - bike_left
    bbox_h = bike_bottom - bike_top
    center_x = (bike_left + bike_right) / 2 / width
    center_y = (bike_top + bike_bottom) / 2 / height
    norm_w = bbox_w / width
    norm_h = bbox_h / height

    # 添加背景纹理
    for _ in range(100):
        px = random.randint(0, width-1)
        py = random.randint(0, height-1)
        draw.point((px, py), fill=(random.randint(200,230), random.randint(200,230), random.randint(200,230)))

    # 保存
    if output_path:
        img.save(output_path, 'JPEG', quality=85)

    return True, center_x, center_y, norm_w, norm_h


def generate_dataset(output_dir, num_images=12):
    """生成完整的数据集"""
    img_dir = os.path.join(output_dir, 'images', 'train')
    label_dir = os.path.join(output_dir, 'labels', 'train')

    os.makedirs(img_dir, exist_ok=True)
    os.makedirs(label_dir, exist_ok=True)

    print(f"生成 {num_images} 张自行车图片...")

    for i in range(num_images):
        img_path = os.path.join(img_dir, f'bicycle_{i+1:03d}.jpg')
        success, cx, cy, w, h = create_bicycle_image(640, 640, img_path)

        if success:
            label_path = os.path.join(label_dir, f'bicycle_{i+1:03d}.txt')
            with open(label_path, 'w') as f:
                f.write(f"0 {cx:.6f} {cy:.6f} {w:.6f} {h:.6f}\n")
            print(f"  [{i+1}/{num_images}] bicycle_{i+1:03d}.jpg")

    print(f"\n数据集生成完成!")
    print(f"目录: {output_dir}")
    print(f"  images/train/  ({num_images} 张)")
    print(f"  labels/train/ ({num_images} 个标注)")
    return True


if __name__ == '__main__':
    import sys
    output = 'd:/prjQt/task/bicycle_dataset'
    if len(sys.argv) > 1:
        output = sys.argv[1]
    generate_dataset(output, 12)
