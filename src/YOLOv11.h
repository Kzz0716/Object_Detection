#ifndef YOLOv11_HEAD_
#define YOLOv11_HEAD_

#include <opencv2/opencv.hpp>
#include <opencv2/dnn.hpp> //deep natural nextwork
#include <vector>
#include <string>


//检测结构体，封装输出层包含的变量
struct Detection {
    float confidence;
    int class_id;
    cv::Rect box;   //矩形 x,y,width,height
    std::string class_name;
};

class YOLOv11 {
public:
    YOLOv11(const std::string& model_path);

    // Configuration
    void setConf(float conf);      // Set confidence threshold
    void setNMS(float nms);        // Set NMS threshold
    void setModel(const std::string& model_path);  // Set ONNX model path

    // Core processing
    void preprocessImage(const cv::Mat& image);//预处理
    void runInference();                       //运行时处理
    void postprocessResults();                 //后处理
    void drawBoundingBoxes(cv::Mat& image);    //绘制矩形框
    
    
    // Convenience method
    std::vector<Detection> detect(const cv::Mat& image);

    // Getters
    std::vector<Detection> getDetections() const;//获取检测结果

private:
    cv::dnn::Net net;
    cv::Mat blob;
    cv::Mat output_blob;
    cv::Size original_size;
    std::vector<Detection> detections;
    std::vector<std::string> class_names;
    std::string model_path;  // 存储模型路径

    //阈值初始化
    float conf_threshold = 0.5f;
    float nms_threshold = 0.4f;

    //图像尺寸，与输入尺寸一致
    cv::Size input_size = cv::Size(640, 640);

    void loadClassNames();
    std::string getClassName(int class_id) const;
};




#endif