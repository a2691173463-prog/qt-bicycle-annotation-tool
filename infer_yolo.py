#!/usr/bin/env python3
"""
YOLOv12 推理脚本 - 输出 JSON 格式检测结果
支持 .pt / .onnx / .torchscript / .tensorrt 等格式
"""
import argparse
import json
import os
import sys
import time
from pathlib import Path

import numpy as np
import cv2
from ultralytics import YOLO


def parse_args():
    parser = argparse.ArgumentParser(description="YOLOv12 推理脚本")
    parser.add_argument("--model", type=str, required=True, help="模型路径 (.pt / .onnx / .tensorrt)")
    parser.add_argument("--image", type=str, required=True, help="图片路径")
    parser.add_argument("--conf", type=float, default=0.25, help="置信度阈值")
    parser.add_argument("--iou", type=float, default=0.45, help="IoU 阈值")
    parser.add_argument("--img_size", type=int, default=640, help="推理图片尺寸")
    parser.add_argument("--device", type=str, default="0", help="设备 (0/cpu)")
    parser.add_argument("--save", type=str, default="",
                        help="结果图片保存路径 (可选)")
    return parser.parse_args()


def run_inference(model_path, image_path, conf, iou, img_size, device, save_path):
    """执行推理并返回 JSON 格式结果"""
    print(f"[推理] 加载模型: {model_path}", flush=True)
    model = YOLO(model_path)

    print(f"[推理] 图片: {image_path}", flush=True)
    if not os.path.exists(image_path):
        result = {
            "success": False,
            "error": f"图片不存在: {image_path}",
            "detections": [],
            "image_path": image_path,
        }
        print(json.dumps(result, ensure_ascii=False), flush=True)
        return result

    # 执行推理
    start_time = time.time()
    results = model.predict(
        source=image_path,
        conf=conf,
        iou=iou,
        imgsz=img_size,
        device=device,
        verbose=False,
        save=False,
    )
    elapsed = time.time() - start_time

    # 解析结果
    detections = []
    if results and len(results) > 0:
        r = results[0]
        if r.boxes is not None and len(r.boxes) > 0:
            boxes = r.boxes.xyxy.cpu().numpy()       # [N, 4] xyxy 格式
            scores = r.boxes.conf.cpu().numpy()        # [N]
            class_ids = r.boxes.cls.cpu().numpy()     # [N]

            img_h, img_w = r.orig_shape

            for i in range(len(boxes)):
                x1, y1, x2, y2 = boxes[i]
                detections.append({
                    "class_id": int(class_ids[i]),
                    "class_name": "bicycle",         # 固定为 bicycle
                    "confidence": float(scores[i]),
                    "bbox": {
                        "x1": float(x1),
                        "y1": float(y1),
                        "x2": float(x2),
                        "y2": float(y2),
                    },
                    "bbox_abs": {
                        "x1": float(x1 / img_w * 100),
                        "y1": float(y1 / img_h * 100),
                        "x2": float(x2 / img_w * 100),
                        "y2": float(y2 / img_h * 100),
                    },
                })

    # 保存带标注的图片
    if save_path and detections:
        annotated = r.plot()
        cv2.imwrite(save_path, annotated)
        print(f"[推理] 结果图已保存: {save_path}", flush=True)

    # 计算平均置信度
    avg_confidence = float(np.mean(scores).item()) if len(scores) > 0 else 0.0

    result = {
        "success": True,
        "model_path": model_path,
        "image_path": image_path,
        "image_width": img_w,
        "image_height": img_h,
        "detection_count": len(detections),
        "avg_confidence": round(avg_confidence, 4),
        "detections": detections,
        "inference_time_ms": round(elapsed * 1000, 2),
    }

    print(json.dumps(result, ensure_ascii=False), flush=True)
    return result


def main():
    args = parse_args()

    print(f"[推理] 模型: {args.model}", flush=True)
    print(f"[推理] 图片: {args.image}", flush=True)
    print(f"[推理] 置信度阈值: {args.conf}", flush=True)
    print(f"[推理] IoU 阈值: {args.iou}", flush=True)

    # 参数验证
    if not os.path.exists(args.model):
        result = {
            "success": False,
            "error": f"模型文件不存在: {args.model}",
            "detections": [],
        }
        print(json.dumps(result, ensure_ascii=False), flush=True)
        sys.exit(1)

    if not os.path.exists(args.image):
        result = {
            "success": False,
            "error": f"图片文件不存在: {args.image}",
            "detections": [],
        }
        print(json.dumps(result, ensure_ascii=False), flush=True)
        sys.exit(1)

    save_path = args.save if args.save else ""
    run_inference(args.model, args.image, args.conf, args.iou,
                  args.img_size, args.device, save_path)


if __name__ == "__main__":
    main()
