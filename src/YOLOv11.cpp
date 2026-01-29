#include "YOLOv11.h"
#include <iostream>
#include <algorithm>

//构造函数，从onnx 加载模型文件
YOLOv11::YOLOv11(const std::string& model_path) {
    this->model_path = model_path;
    loadClassNames();

    // Only load model if path is not empty
    if (!model_path.empty()) {
        try {
            net = cv::dnn::readNetFromONNX(model_path);             //如果传入的路径非空，则尝试读取onnx模型路径
            net.setPreferableBackend(cv::dnn::DNN_BACKEND_CUDA);    //DNN_BACKEND_OPENCV指定推理后端（最稳定不一定最快）这里可以使用DNN_BACKEND_CUDA
            net.setPreferableTarget(cv::dnn::DNN_TARGET_CUDA);      //指定运行设备CPU ，可以改成DNN_TARGET_CUDA

            std::cout << "Model loaded successfully: " << model_path << std::endl;
        } catch (const cv::Exception& e) {                           //捕获异常，打印日志
            std::cerr << "Error loading model: " << e.what() << std::endl;
            throw;//使构造函数失效
        }
    } else {
        std::cout << "YOLOv11 initialized without model. Use setModel() to load a model." << std::endl;//如果不是onnx 格式，使用setModel设置模型格式
    }
}

//置信度阈值
void YOLOv11::setConf(float conf) {
    conf_threshold = conf;
}
//IoU阈值（多“可靠”的边框被保留）
void YOLOv11::setNMS(float nms) {
    nms_threshold = nms;
}

//支持其他格式的模型设置
void YOLOv11::setModel(const std::string& model_path) {
    this->model_path = model_path;

    // Only load model if path is not empty
    if (!model_path.empty()) {
        try {
            // Load new model
            net = cv::dnn::readNetFromONNX(model_path);
            net.setPreferableBackend(cv::dnn::DNN_BACKEND_CUDA);
            net.setPreferableTarget(cv::dnn::DNN_TARGET_CUDA);

            std::cout << "Model loaded successfully: " << model_path << std::endl;
        } catch (const cv::Exception& e) {
            std::cerr << "Error loading model: " << e.what() << std::endl;
            throw;
        }
    } else {
        std::cout << "Warning: Empty model path provided. No model loaded." << std::endl;
    }
}


//预处理
/* 将opencv 中的cv::Mat 图片转换为神经网络可直接使用的4D Blob张量
    blob --- 处理后的4D Tensor 
    1.0/255.0 --- 归一化 将像素值[0,255]->[0,1]
    cv::Scalar(0,0,0) ---表示 不减均值pixel = pixel - 0;
    true --- swapRB
    false --- crop是否裁剪图片到目标尺寸false 表示值resize 不裁剪
    */
void YOLOv11::preprocessImage(const cv::Mat& image) {
    original_size = image.size();
    cv::dnn::blobFromImage(image, blob, 1.0/255.0, input_size, cv::Scalar(0,0,0), true, false, CV_32F);
}

//运行时推理
void YOLOv11::runInference() {
    net.setInput(blob);//输入转化后的blob (连续的4D内存)
    std::vector<cv::Mat> outputs;
    net.forward(outputs, net.getUnconnectedOutLayersNames());//推理过程：正向传递计算（即网络检测），将输出数据存在output中
    output_blob = outputs[0];//自yolov9之后，无conf，输出层shape (包括x,y,width ,higth,cls[0],cla[1],...cla[n-1])注意这里标定的点为中心点(此处shape为12)
} 
//后处理
void YOLOv11::postprocessResults() {
     detections.clear();//清空上一帧检测结果（防止边框叠加）

     //Transpose [1, 12, 8400] to [8400, 12]
     cv::Mat output;
     //排序：属性-->选框，方便for 循环遍历
     cv::transpose(output_blob.reshape(1, output_blob.size[1]), output);//输出层是上面的outputs,至于这里size[1]//这一步不会与霍夫变换有关系吧？
     /*
     通道可以理解为“行”，单通道即为单行数组（一维），双通道在（二维数组）2行的基础上进行排列
    output.size  的格式为 1   C      N  
                            通道    数组元素
                        1   12     8400
     此处是将1*12通道 转化为 12*1通道（这里的转换只改变视图，不改变内存中的排列顺序）
                        12   1     8400
     get_blob.size={1,12,8400}
     get_blob.size[1]=12
     //看起来像转置矩阵，实则只改变视图（
     
     改变视图后：rows:8400  cols:12
     */
    
    
     //在这里加一个循环 改写为多类目标检测
     int data_end=output.cols-1;
     int data_begin=4;
     for (int i = 0; i < output.rows; ++i) {
         float* data = output.ptr<float>(i);//指向data[i][0]

         float x_center = data[0];
         float y_center = data[1];
         float width = data[2];
         float height = data[3];
        for(int j=data_begin;j<data_end;++j){
         // Get class scores (start from index 4)
    float confidence= data[j]; // 从第五个开始（包括第五个）即依次为各个目标的置信度
    int class_id =j-4;         // 单类模型固定 class_id，没错，单类只有一个class_id，因此
        
            //如果识别结果在阈值之内，则进行边框绘制
         if (confidence >= conf_threshold && confidence <= 1.0f) {
            // Convert from normalized coordinates [0,1] to pixel coordinates
             float scale_x = static_cast<float>(original_size.width) / input_size.width;
             float scale_y = static_cast<float>(original_size.height) / input_size.height;
            //把 YOLO 的“中心点坐标 + 宽高”格式，转换成 OpenCV 常用的“左上角坐标”，同时把坐标从模型输入尺寸映射回原图尺寸
             int x = static_cast<int>((x_center - width / 2.0f) * scale_x);
             int y = static_cast<int>((y_center - height / 2.0f) * scale_y);
             int w = static_cast<int>(width * scale_x);
             int h = static_cast<int>(height * scale_y);

             // Clamp to image bounds
             x = std::max(0, std::min(x, original_size.width - 1));
             y = std::max(0, std::min(y, original_size.height - 1));
             w = std::max(1, std::min(w, original_size.width - x));
             h = std::max(1, std::min(h, original_size.height - y));

             cv::Rect box(x, y, w, h);

             Detection detection;
             detection.confidence = confidence;
             detection.class_id = class_id;
             detection.box = box;
             detection.class_name = getClassName(class_id);

             detections.push_back(detection);
        
        }
     }//由于yolov11中没有conf这个维度，所以也可以去除了非极大值抑制的步骤，简化部署过程（但这里依然保留，因为作者懒且菜）
     
     // Apply NMS
     //非极大值抑制，防止边框重叠
     //YOLO 原始检测框里，删除高度重叠、置信度低的重复框
     std::vector<int> indices;//目录，指数
     std::vector<cv::Rect> boxes;//边框
     std::vector<float> confidences;//置信度

     for (const auto& det : detections) {//置信度遍历，使用det遍历detections中的元素，封装box 和 confidence //auto自动类型推到C14 特性
         boxes.push_back(det.box);
         confidences.push_back(det.confidence);
     }

     cv::dnn::NMSBoxes(boxes, confidences, conf_threshold, nms_threshold, indices);
     std::vector<Detection> filtered_detections;
     for (int idx : indices) {
         filtered_detections.push_back(detections[idx]);
     }
     detections = filtered_detections;
    }
}




void YOLOv11::drawBoundingBoxes(cv::Mat& image) {
    for (const auto& det : detections) {

        // Line and text-box color (BGR)
        cv::Scalar box_color(35,200,150);  // (225,255,40) RGB → BGR

        // Text color: black
        cv::Scalar text_color(0, 0, 0);

        // Draw bounding box
        cv::rectangle(image, det.box, box_color, 2);

        // Create label text
        std::string label = det.class_name + " " +
            std::to_string(det.confidence).substr(0, 4);

        int font_face = cv::FONT_HERSHEY_SIMPLEX;
        double font_scale = 0.55;
        int thickness = 1;
        int baseline = 0;

        // Compute text size
        cv::Size text_size = cv::getTextSize(label, font_face,
                                             font_scale, thickness,
                                             &baseline);

        // ------------------------------------------
        // SHIFT requested:
        //   → move right +1 px
        //   → move up -2 px
        // ------------------------------------------
        int shift_x = 2;
        int shift_y = -4;

        // Base position (previous tight alignment)
        int text_x = det.box.x + 1 - 2 + shift_x;
        int text_y = det.box.y - 1 + shift_y;

        // If above screen, move to bottom
        if (text_y - text_size.height < 0) {
            text_y = det.box.y + det.box.height + text_size.height + 2;
        }

        cv::Point text_origin(text_x, text_y);

        // Background box (tight fit)
        cv::Rect bg_box(
            text_origin.x - 2,
            text_origin.y - text_size.height - 2,
            text_size.width + 4,
            text_size.height + baseline + 4
        );

        // Draw filled background
        cv::rectangle(image, bg_box, box_color, cv::FILLED);

        // Draw text
        cv::putText(image,
                    label,
                    cv::Point(text_origin.x, text_origin.y - 1),
                    font_face,
                    font_scale,
                    text_color,
                    thickness,
                    cv::LINE_AA);
    }
}

std::vector<Detection> YOLOv11::detect(const cv::Mat& image) {
    preprocessImage(image);
    runInference();
    postprocessResults();
    return detections;
}

std::vector<Detection> YOLOv11::getDetections() const {
    return detections;
}
//添加训练时使用的标签（可以用classes.txt和detect.yaml代替这一步（在更换模型时更加便利...有待探索，后期尝试））
void YOLOv11::loadClassNames() {
    class_names = {
        "blue",
        "red",
        "black",
        "yellow", 
        "safe_area_blue", 
        "safe_area_red",
        "departure_zone_red",
        "departure_zone_blue"
    };
    /*class_names={
         "person", "bicycle", "car", "motorcycle", "airplane", "bus", "train", "truck",
        "boat", "traffic light", "fire hydrant", "stop sign", "parking meter", "bench",
        "bird", "cat", "dog", "horse", "sheep", "cow", "elephant", "bear", "zebra",
        "giraffe", "backpack", "umbrella", "handbag", "tie", "suitcase", "frisbee",
        "skis", "snowboard", "sports ball", "kite", "baseball bat", "baseball glove",
        "skateboard", "surfboard", "tennis racket", "bottle", "wine glass", "cup",
        "fork", "knife", "spoon", "bowl", "banana", "apple", "sandwich", "orange",
        "broccoli", "carrot", "hot dog", "pizza", "donut", "cake", "chair", "couch",
        "potted plant", "bed", "dining table", "toilet", "tv", "laptop", "mouse",
        "remote", "keyboard", "cell phone", "microwave", "oven", "toaster", "sink",
        "refrigerator", "book", "clock", "vase", "scissors", "teddy bear", "hair drier",
        "toothbrush"
    };*/
}

std::string YOLOv11::getClassName(int class_id) const {
    if (class_id >= 0 && class_id < static_cast<int>(class_names.size())) {
        return class_names[class_id];
    }
    return "unknown";
}