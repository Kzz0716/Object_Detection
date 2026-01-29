#include <opencv2/opencv.hpp>
#include "apps.h"
#include "VCOM.h"
#include "camera_driver.h"
#include "YOLOv11.h"

#include<chrono>
#include<iostream>

VCOM::VCOM com; // 串口

int main() {
    std::string model_path = "/home/kzz/Desktop/template/src/best.onnx";
    Camera cam("../include/camera_driver/cameraInit/HIKcamera0.yaml");
   
    if(!cam.isOpened()){
        std::cout<<"相机打开失败 !"<<std::endl;
        return -1;
    }
      // 初始化检测器
        YOLOv11 detector("");  //onnx格式路径可为空
        detector.setModel(model_path);  // Set model path using interface
        detector.setConf(0.25f);  // 设置置信度值域
        detector.setNMS(0.35f);   // NMS阈值：判断两个边框是否重复的IoU阈值

    cv::Mat image;
    
    while(1){

        cam.getFrame(image);
        if(image.empty()){
            std::cout<<"空帧!"<<std::endl;
            continue;
        }
        try {
        // 分步处理
        auto start = std::chrono::high_resolution_clock::now();

        detector.preprocessImage(image);    // 预处理
        detector.runInference();            // 运行推理
        detector.postprocessResults();      // 后处理
        std::vector<Detection> detections = detector.getDetections(); // Get results

        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

        // Draw and save results
        cv::Mat result_image = image.clone();
        detector.drawBoundingBoxes(result_image);
        cv::putText(
            result_image,
            cv::format("Inference:%.2ld ms",duration),
            {20,40},
            cv::FONT_HERSHEY_SIMPLEX,
            1.0,
            {0,255,0},
            2
        );
        // Display result
        cv::imshow("YOLO Detection Results", result_image);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return -1;
    }
        char c=(char)cv::waitKey(1);
        if(c=='q'||c=='Q')
            break;
    }
    cv::destroyAllWindows();
    cv::waitKey(0);

    return 0;
}