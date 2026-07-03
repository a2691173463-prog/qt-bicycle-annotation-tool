#!/usr/bin/env python3
import argparse
import json
import os
import sys
import time

import torch
import yaml
from ultralytics import YOLO


def parse_args():
    parser = argparse.ArgumentParser(description="YOLO11 目标检测训练脚本")
    parser.add_argument("--data_dir", type=str, required=True, help="数据集根目录")
    parser.add_argument("--epochs", type=int, default=30, help="训练轮数")
    parser.add_argument("--batch_size", type=int, default=16, help="批次大小")
    parser.add_argument("--lr", type=float, default=0.001, help="学习率")
    parser.add_argument("--img_size", type=int, default=640, help="输入图片尺寸")
    parser.add_argument("--device", type=str, default="auto", help="训练设备 (auto/cpu/cuda/0)")
    parser.add_argument("--val_ratio", type=float, default=0.0, help="验证集比例 (0.0-0.4)，若为0则使用已有val目录")
    return parser.parse_args()


def create_data_yaml(data_dir, val_ratio=0.0):
    """自动探测数据集结构并生成配置文件"""
    import random
    import shutil
    
    data_dir_abs = os.path.abspath(data_dir)
    
    # 默认使用 Structure A (images/train)
    train_img_dir = os.path.join(data_dir_abs, "images", "train")
    train_lbl_dir = os.path.join(data_dir_abs, "labels", "train")
    val_img_dir = os.path.join(data_dir_abs, "images", "val")
    val_lbl_dir = os.path.join(data_dir_abs, "labels", "val")
    
    # 探测是否为 Structure B (train/images)
    if not os.path.exists(train_img_dir):
        if os.path.exists(os.path.join(data_dir_abs, "train", "images")):
            train_img_dir = os.path.join(data_dir_abs, "train", "images")
            train_lbl_dir = os.path.join(data_dir_abs, "train", "labels")
            
            # 优先使用 valid/images，其次 val/images
            if os.path.exists(os.path.join(data_dir_abs, "valid", "images")):
                val_img_dir = os.path.join(data_dir_abs, "valid", "images")
                val_lbl_dir = os.path.join(data_dir_abs, "valid", "labels")
            else:
                val_img_dir = os.path.join(data_dir_abs, "val", "images")
                val_lbl_dir = os.path.join(data_dir_abs, "val", "labels")

    # 如果指定了 val_ratio 且验证集图片目录不存在，则自动从训练集划分
    if val_ratio > 0 and not os.path.exists(val_img_dir):
        print(f"[数据集划分] 验证集比例: {val_ratio*100:.0f}%，正在自动划分...")
        if os.path.exists(train_img_dir):
            # 收集所有图片
            supported_exts = (".jpg", ".jpeg", ".png", ".bmp", ".webp")
            all_images = [f for f in os.listdir(train_img_dir)
                          if f.lower().endswith(supported_exts)]
            
            if len(all_images) > 0:
                random.seed(42)
                random.shuffle(all_images)
                n_val = max(1, int(len(all_images) * val_ratio))
                val_images = set(all_images[:n_val])
                
                # 创建验证集目录
                os.makedirs(val_img_dir, exist_ok=True)
                os.makedirs(val_lbl_dir, exist_ok=True)
                
                # 移动/复制验证集图片及对应的标注文件
                moved_count = 0
                for img in val_images:
                    base = os.path.splitext(img)[0]
                    src_img = os.path.join(train_img_dir, img)
                    dst_img = os.path.join(val_img_dir, img)
                    
                    # 移动图片
                    if os.path.exists(src_img):
                        shutil.move(src_img, dst_img)
                        
                        # 移动对应的 label (.txt)
                        src_lbl = os.path.join(train_lbl_dir, base + ".txt")
                        dst_lbl = os.path.join(val_lbl_dir, base + ".txt")
                        if os.path.exists(src_lbl):
                            shutil.move(src_lbl, dst_lbl)
                        moved_count += 1
                        
                print(f"[数据集划分] 完成：{len(all_images) - moved_count} 训练图片，{moved_count} 验证集图片")
            else:
                print("[数据集划分] 警告：训练图片目录为空，跳过自动划分")
        else:
            print("[数据集划分] 警告：无法找到训练图片目录，跳过自动划分")

    # 转换为相对于 data_dir_abs 的相对路径，供 yaml 配置文件使用
    train_rel = os.path.relpath(train_img_dir, data_dir_abs).replace("\\", "/")
    val_rel = os.path.relpath(val_img_dir, data_dir_abs).replace("\\", "/")

    yaml_content = {
        "path": data_dir_abs,
        "train": train_rel,
        "val": val_rel,
        "names": {0: "bicycle"},
    }

    yaml_path = os.path.join(data_dir_abs, "temp_data.yaml")
    with open(yaml_path, "w", encoding="utf-8") as f:
        yaml.dump(yaml_content, f, default_flow_style=False, allow_unicode=True)

    return yaml_path


def detect_cuda_info():
    try:
        if not torch.cuda.is_available() or torch.cuda.device_count() == 0:
            return None

        major, minor = torch.cuda.get_device_capability(0)
        return {
            "name": torch.cuda.get_device_name(0),
            "capability": (major, minor),
            "capability_tag": f"sm_{major}{minor}",
            "supported_arches": set(getattr(torch.cuda, "get_arch_list", lambda: [])()),
        }
    except Exception as exc:
        print(f"[Device] CUDA 设备探测失败: {exc}")
        return None


def resolve_training_device(requested_device):
    requested = (requested_device or "auto").strip().lower()
    cuda_info = detect_cuda_info()

    print(f"[Device] 请求训练设备: {requested_device}")
    print(f"[Device] PyTorch: {torch.__version__}, CUDA: {torch.version.cuda}")

    if cuda_info:
        supported_arches = sorted(cuda_info["supported_arches"])
        supported_text = ", ".join(supported_arches) if supported_arches else "unknown"
        print(f"[Device] 检测到 GPU: {cuda_info['name']} ({cuda_info['capability_tag']})")
        print(f"[Device] 当前 PyTorch 支持的 CUDA 架构: {supported_text}")
    else:
        print("[Device] 当前未检测到可用 CUDA 设备")

    if requested == "cpu":
        print("[Device] 已按请求使用 CPU 训练")
        return "cpu"

    wants_cuda = requested in {"auto", "cuda", "0"}
    if not wants_cuda:
        print(f"[Device] 未知设备参数: {requested_device}，已回退到 CPU")
        return "cpu"

    if not cuda_info:
        if requested == "auto":
            print("[Device] 自动模式下未找到可用 GPU，已自动切换到 CPU")
        else:
            print("[Device] 请求使用 CUDA，但未找到可用 GPU，已自动切换到 CPU")
        return "cpu"

    capability_tag = cuda_info["capability_tag"]
    if capability_tag not in cuda_info["supported_arches"]:
        if requested == "auto":
            print(
                "[Device] 自动模式检测到当前 GPU 架构与已安装 PyTorch 不兼容，"
                f"{capability_tag} 不在支持列表中，已自动切换到 CPU"
            )
        else:
            print(
                "[Device] 请求使用 CUDA，但当前 GPU 架构与已安装 PyTorch 不兼容，"
                f"{capability_tag} 不在支持列表中，已自动切换到 CPU"
            )
        return "cpu"

    print("[Device] CUDA 兼容性检查通过，将使用 CUDA:0")
    return "0"


def find_latest_model_dir(base_dir, prefix):
    """查找最新的模型目录（带自增编号）"""
    if not os.path.exists(base_dir):
        return None
    candidates = [d for d in os.listdir(base_dir) if d.startswith(prefix)]
    if not candidates:
        return None
    
    # 修复排序 Bug：根据目录后面的数字大小进行排序，避免字符排序的 Bug（如 10 排在 2 前面）
    def get_dir_number(name):
        num_part = name[len(prefix):]
        if not num_part:
            return 0
        try:
            return int(num_part)
        except ValueError:
            return -1
            
    candidates.sort(key=get_dir_number)
    return os.path.join(base_dir, candidates[-1])


def parse_best_map_from_results(results_csv_path):
    """从 results.csv 解析最佳 mAP (mAP50-95)"""
    if not os.path.exists(results_csv_path):
        return -1.0
    try:
        import csv
        with open(results_csv_path, mode="r", encoding="utf-8") as f:
            reader = csv.reader(f)
            # 清理列标题两端的空格并映射
            headers = [h.strip() for h in next(reader)]
            
            # 查找包含 'mAP50-95' 的列索引
            map_idx = -1
            for idx, h in enumerate(headers):
                if 'mAP50-95' in h:
                    map_idx = idx
                    break
            
            if map_idx == -1:
                return -1.0
            
            # 收集该列的所有数值并求最大值
            map_values = []
            for row in reader:
                if not row or len(row) <= map_idx:
                    continue
                try:
                    val = float(row[map_idx].strip())
                    map_values.append(val)
                except ValueError:
                    continue
            
            if not map_values:
                return -1.0
            return max(map_values)
    except Exception as e:
        print(f"[Error] 解析 results.csv 失败: {e}")
        return -1.0


def main():
    args = parse_args()
    actual_device = resolve_training_device(args.device)

    print("=" * 60)
    print("YOLO11 目标检测训练已启动")
    print("=" * 60)
    print(f"[Device] 实际使用训练设备: {actual_device}")

    if not os.path.exists(args.data_dir):
        print(f"[Error] 数据集目录不存在: {args.data_dir}")
        sys.exit(1)

    print("[1/3] 正在探测数据集结构并生成配置...")
    yaml_path = create_data_yaml(args.data_dir, val_ratio=args.val_ratio)

    print("\n[2/3] 正在加载 YOLO11 预训练模型...")
    model_name = "yolo11n.pt"
    
    # 智能定位模型路径：优先当前工作目录，其次脚本所在目录
    script_dir = os.path.dirname(os.path.abspath(__file__))
    model_path = os.path.abspath(model_name)
    
    if not os.path.exists(model_path):
        model_in_script_dir = os.path.join(script_dir, model_name)
        if os.path.exists(model_in_script_dir):
            model_path = model_in_script_dir
            print(f"[模型] 在脚本所在目录中找到预训练模型: {model_path}")
        else:
            print(f"[模型] {model_name} 不存在，正在启动自动下载...")
            # 优先通过 YOLO 内置机制下载（会自动下载至当前工作目录），若失败则通过 urllib 手动下载
            try:
                # 尝试通过 YOLO() 内置下载器下载
                temp_model = YOLO(model_name)
                if os.path.exists(model_name):
                    model_path = os.path.abspath(model_name)
                    print(f"[模型] 内置下载完成: {model_path}")
            except Exception as e:
                print(f"[模型] 内置下载失败 ({e})，正在尝试通过 urllib 手动下载...")
                import urllib.request
                urllib.request.urlretrieve(
                    "https://github.com/ultralytics/assets/releases/download/v8.3.0/yolo11n.pt",
                    model_path)
                print(f"[模型] 手动下载完成: {model_path}")
                
    model = YOLO(model_path)

    # 记录开始时间
    start_time = time.time()

    print("\n[3/3] 开始训练进程...")
    print("-" * 60)

    try:
        model.train(
            data=yaml_path,
            epochs=args.epochs,
            batch=args.batch_size,
            lr0=args.lr,
            imgsz=args.img_size,
            device=actual_device,
            workers=0,
            project=os.path.abspath("runs/train"),
            name="bicycle_model",
        )
    except Exception as e:
        training_time = time.time() - start_time
        print(f"\n[Error] 训练过程中出现错误: {e}")
        # 输出失败 JSON
        print(json.dumps({
            "event": "training_complete",
            "success": False,
            "error": str(e),
            "training_time_sec": round(training_time, 1),
        }))
        sys.exit(1)

    training_time = time.time() - start_time

    # 查找最新模型目录，解析 best mAP
    runs_base = os.path.abspath("runs/train")
    latest_dir = find_latest_model_dir(runs_base, "bicycle_model")
    model_name = os.path.basename(latest_dir) if latest_dir else "unknown"
    best_map = -1.0
    if latest_dir:
        results_csv = os.path.join(latest_dir, "results.csv")
        best_map = parse_best_map_from_results(results_csv)

    result_json = {
        "event": "training_complete",
        "success": True,
        "model_name": model_name,
        "dataset_path": os.path.abspath(args.data_dir),
        "epochs": args.epochs,
        "batch_size": args.batch_size,
        "learning_rate": args.lr,
        "image_size": args.img_size,
        "device": actual_device,
        "best_map": round(best_map, 4),
        "training_time_sec": round(training_time, 1),
    }
    print("\n[TRAINING_RESULT]" + json.dumps(result_json) + "[/TRAINING_RESULT]")

    print("-" * 60)
    print("\n训练成功完成!")
    sys.exit(0)


if __name__ == "__main__":
    main()
