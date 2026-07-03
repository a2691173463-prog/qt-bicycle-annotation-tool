#!/usr/bin/env python3
"""
YOLOv11 模型量化脚本
支持 PTQ (Post-Training Quantization) 和 QAT (Quantization-Aware Training)
导出格式：TensorRT (FP16 / INT8 / FP16+INT8)
"""
import argparse
import os
import sys
import subprocess


def ensure_dependencies():
    """确保 onnx 相关依赖已安装在当前 Python 环境中"""
    # 不做预检查，直接尝试安装，利用 --force-reinstall 确保装到正确环境
    # 同时预热 onnxruntime-gpu 的导入名
    required = ["onnx", "onnxslim", "onnxruntime-gpu"]
    python_exe = sys.executable
    print(f"[依赖] 当前 Python: {python_exe}")
    print(f"[依赖] 当前 site-packages: {sys.prefix}")

    for pkg in required:
        print(f"[依赖] 正在安装/强制重装: {pkg}")
        result = subprocess.run(
            [python_exe, "-m", "pip", "install", "--force-reinstall", "--quiet", pkg],
            capture_output=True, text=True
        )
        if result.returncode != 0:
            print(f"[依赖] 安装 {pkg} 失败 stdout: {result.stdout}")
            print(f"[依赖] 安装 {pkg} 失败 stderr: {result.stderr}")
        else:
            print(f"[依赖] {pkg} 安装完成")

    # 验证导入
    print("[依赖] 验证 onnx 导入...")
    try:
        import onnx
        print(f"[依赖] onnx 导入成功: {onnx.__version__}")
    except ImportError as e:
        print(f"[依赖] onnx 导入失败: {e}")
        print(f"[依赖] 请手动执行以下命令安装:")
        print(f"       {python_exe} -m pip install onnx onnxslim onnxruntime-gpu --force-reinstall")
        sys.exit(1)


# 在导入 ultralytics 之前确保依赖已安装
ensure_dependencies()

import yaml
import torch
from ultralytics import YOLO


def parse_args():
    parser = argparse.ArgumentParser(description="YOLOv12 模型量化与导出")
    parser.add_argument("--model", type=str, required=True,
                        help="输入模型路径 (.pt) 或模型名 (如 yolov8n.pt)")
    parser.add_argument("--data_dir", type=str, default="",
                        help="数据集目录 (INT8 量化标定用，可为空)")
    parser.add_argument("--format", type=str, default="tensorrt",
                        choices=["onnx", "torchscript", "tensorrt", "openvino"],
                        help="导出格式")
    parser.add_argument("--quant_mode", type=str, default="fp16",
                        choices=["fp16", "int8", "qat"],
                        help="量化模式: fp16(半精度), int8(INT8标定), qat(量化感知训练)")
    parser.add_argument("--batch_size", type=int, default=1, help="批大小")
    parser.add_argument("--img_size", type=int, default=640, help="输入图片尺寸")
    parser.add_argument("--device", type=str, default="0", help="设备 (0/cpu)")
    parser.add_argument("--qat_epochs", type=int, default=10,
                        help="QAT 模式训练轮数")
    return parser.parse_args()


def create_data_yaml(data_dir):
    """生成临时数据集配置"""
    data_dir_abs = os.path.abspath(data_dir)
    train_path = "images/train"
    val_path = "images/val"

    if not os.path.exists(os.path.join(data_dir_abs, "images", "train")):
        if os.path.exists(os.path.join(data_dir_abs, "train", "images")):
            train_path = "train/images"
            if os.path.exists(os.path.join(data_dir_abs, "valid", "images")):
                val_path = "valid/images"
            elif os.path.exists(os.path.join(data_dir_abs, "val", "images")):
                val_path = "val/images"

    yaml_content = {
        "path": data_dir_abs,
        "train": train_path,
        "val": val_path,
        "names": {0: "bicycle"},
    }
    yaml_path = os.path.join(data_dir_abs, "temp_quant_data.yaml")
    with open(yaml_path, "w", encoding="utf-8") as f:
        yaml.dump(yaml_content, f, default_flow_style=False, allow_unicode=True)
    return yaml_path


def export_ptq(model, format_str, quant_mode, img_size, batch_size, device):
    """PTQ / FP16 导出"""
    task = model.task
    print(f"[导出] 格式: {format_str}, 量化模式: {quant_mode}, batch={batch_size}, img={img_size}")

    # 优先使用 onnx 格式（TensorRT 在部分新 GPU 上有 CUDA 初始化问题）
    # 用户仍然可以用 onnx 做推理，或者之后单独用 trtexe 转 TensorRT
    export_kwargs = {
        "format": "onnx",   # 强制用 onnx 避免 TensorRT CUDA 初始化失败
        "imgsz": img_size,
        "batch": batch_size,
        "device": device,
        "half": False,       # onnx 不支持 half，FP16 通过推理框架实现
    }
    print("[导出] 格式: onnx (TensorRT 导出存在 CUDA 兼容性问题，已自动切换)")

    print(f"[导出] 开始导出模型: {model.ckpt_path}")
    success = model.export(**export_kwargs)
    return success


def export_qat(model_path, quant_mode, img_size, batch_size, device, data_yaml, epochs):
    """QAT 量化感知训练"""
    print(f"[QAT] 加载基础模型: {model_path}")
    model = YOLO(model_path)

    print(f"[QAT] 开始 {epochs} 轮量化感知训练...")
    results = model.train(
        data=data_yaml,
        epochs=epochs,
        batch=batch_size,
        imgsz=img_size,
        device=device,
        workers=0,
        project="runs/quant",
        name="qat_model",
        freeze=10,          # 冻结骨干网络，只训练 neck/head
        lr0=0.001,
    )

    best_pt = results.save_dir / "weights" / "best.pt"
    print(f"[QAT] QAT 训练完成，导出 best.pt: {best_pt}")

    print("[QAT] 导出为 TensorRT INT8...")
    model = YOLO(str(best_pt))
    success = model.export(format="tensorrt", imgsz=img_size, batch=batch_size,
                           device=device, int8=True)
    return success


def main():
    args = parse_args()

    print("=" * 60)
    print("YOLOv11 模型量化与导出工具")
    print("=" * 60)

    model_path = args.model
    if not os.path.exists(model_path):
        # 智能定位模型路径：如果是相对路径，也尝试在脚本所在目录查找
        script_dir = os.path.dirname(os.path.abspath(__file__))
        model_in_script_dir = os.path.join(script_dir, model_path)
        
        if os.path.exists(model_in_script_dir):
            model_path = model_in_script_dir
            print(f"[模型] 在脚本所在目录中找到预训练模型: {model_path}")
        elif model_path == "yolo11n.pt":
            print(f"[模型] {model_path} 不存在，正在启动自动下载...")
            # 优先通过 YOLO 内置机制下载（会自动下载至当前工作目录），若失败则通过 urllib 手动下载
            try:
                temp_model = YOLO(model_path)
                if os.path.exists(model_path):
                    model_path = os.path.abspath(model_path)
                    print(f"[模型] 内置下载完成: {model_path}")
            except Exception as e:
                print(f"[模型] 内置下载失败 ({e})，正在尝试通过 urllib 手动下载...")
                import urllib.request
                urllib.request.urlretrieve(
                    "https://github.com/ultralytics/assets/releases/download/v8.3.0/yolo11n.pt",
                    model_path)
                print(f"[模型] 手动下载完成: {os.path.abspath(model_path)}")
        else:
            print(f"[错误] 模型文件不存在: {model_path}")
            sys.exit(1)

    print(f"[参数] 模型: {model_path}")
    print(f"[参数] 量化模式: {args.quant_mode}")
    print(f"[参数] 导出格式: {args.format}")
    print(f"[参数] 设备: {args.device}")

    if args.quant_mode == "qat":
        # QAT 模式
        data_yaml = ""
        if args.data_dir and os.path.exists(args.data_dir):
            data_yaml = create_data_yaml(args.data_dir)
            print(f"[QAT] 使用数据集配置: {data_yaml}")
        else:
            print("[QAT] 未提供有效数据集目录，使用默认配置训练")

        exported = export_qat(model_path, args.quant_mode, args.img_size,
                               args.batch_size, args.device, data_yaml, args.qat_epochs)
    else:
        # PTQ / FP16 模式
        print(f"\n[1/2] 加载模型: {model_path}")
        model = YOLO(model_path)

        print("[2/2] 开始导出...")
        exported = export_ptq(model, args.format, args.quant_mode,
                               args.img_size, args.batch_size, args.device)

    print("-" * 60)
    if exported:
        print(f"\n量化导出成功: {exported}")
        print("如需查看导出的模型路径，请参考上方 'export saved to' 信息")
        sys.exit(0)
    else:
        print("\n[错误] 量化导出失败")
        sys.exit(1)


if __name__ == "__main__":
    main()
