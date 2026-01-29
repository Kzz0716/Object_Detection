# 目标检测
## YOLOv11 Object Detection
基于OpenCV dnn 的YOLOv11 目标检测，支持onnx模型推理

该项目是基于前辈~~前朝遗物~~的源码做出修改以达到调用相机进行实时目标检测的目的）
具体的内容可以转跳到
git clone https://github.com/xiangxiwf/YOLOv11_OpenCV_DNN.git
第一次尝试写小项目（即便有学长学姐的模板）依旧存在许多需要完善的地方,后期还会继续努力的ヽ(*≧ω≦)ﾉ

## 依赖项

- OpenCV 4.x (包含DNN模块) 这里使用4.12.0
- CMake 3.10+
- C++17编译器
- ONNX模型文件

## 模型
项目支持标准的YOLOv11 ONNX模型：
- YOLOv11n (Nano) - 最小最快
- YOLOv11s (Small)
- YOLOv11m (Medium)
- YOLOv11l (Large)
- YOLOv11x (Extra Large)

这次使用的是yolov11s.pt 

## .json
{
    "configurations": [
        {
            "name": "Linux",
            "includePath": [
                "${workspaceFolder}/**",
                "/usr/include/opencv4",
                "/usr/include",
                "/usr/include/c++/*"
            ],
            "defines": [],
            "compilerPath": "/usr/bin/g++",
            "cStandard": "c17",
            "cppStandard": "c++17",
            "intelliSenseMode": "linux-clang-x64"
        }
    ],
    "version": 4
}
## 其他
内含数据集
这里的内容只作为个人学习的记录，偶尔也会堆一些笔记...