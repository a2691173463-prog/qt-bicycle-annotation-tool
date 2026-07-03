# Qt Bicycle Annotation Tool

本项目是一个基于 Qt Widgets 与 YOLO 的自行车目标标注、训练、量化和推理工具。程序提供图片数据集管理、类别管理、矩形框标注、YOLO 标签读写、模型训练、模型量化、推理检测和统计展示等功能，适合完成从数据标注到模型验证的完整实验流程。

## 主要模块

- `MainWindow`：负责主界面、菜单栏、工具栏、图片列表和各业务入口的交互调度。
- `AnnotationCanvas`：负责图片显示、矩形框绘制、缩放查看和检测框叠加展示。
- `AnnotationData`、`YoloAnnotationIo`：负责标注数据结构维护、YOLO 标签格式转换和 `.txt` 标注文件读写。
- `DatasetManager`、`CategoryManager`：负责图片导入、重命名、删除、标注状态统计和类别维护。
- `TrainingProcess`、`QuantizeProcess`、`InferenceProcess`：负责从 Qt 程序中启动训练、量化和推理任务，并回传执行日志与结果。
- `train_yolo.py`、`quantize_yolo.py`、`infer_yolo.py`：负责 YOLO 模型训练、量化导出和推理检测的 Python 端实现。
- `StatisticsManager`、`StatisticsDialog`：负责训练/推理记录的 SQLite 存储、图表展示和 CSV 导出。

## 项目结构

```text
.
├── AnnotationTool.pro
├── main.cpp
├── mainwindow.*
├── annotationcanvas.*
├── datasetmanager.*
├── categorymanager.*
├── trainingprocess.*
├── quantizeprocess.*
├── inferenceprocess.*
├── statisticsmanager.*
├── train_yolo.py
├── quantize_yolo.py
├── infer_yolo.py
├── bicycle_dataset/
├── yolo11n.pt
└── yolov8n.pt
```

## 运行环境

- Qt 6 / Qt Creator
- C++17
- Python 3
- ultralytics
- torch
- opencv-python

打开 `AnnotationTool.pro` 后可在 Qt Creator 中配置套件并构建运行。Python 训练、量化和推理功能需要提前安装对应依赖，并保证脚本运行环境能够访问项目根目录下的数据集和模型文件。
