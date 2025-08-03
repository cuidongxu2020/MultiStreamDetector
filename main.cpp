#include "opencv2/opencv.hpp"
#include "yolov8_batch.h"
#include <chrono>
#include <fstream>
#include <threads.h>
#include <tbb/concurrent_queue.h>
// #include "crow_all.h"
#include <crow.h>
namespace fs = ghc::filesystem;


const std::vector<std::string> CLASS_NAMES = {
    "person", "bicycle", "car", "motorcycle", "airplane", "bus", "train",
    "truck", "boat", "traffic light", "fire hydrant", "stop sign", "parking meter", "bench",
    "bird", "cat", "dog", "horse", "sheep", "cow", "elephant",
    "bear", "zebra", "giraffe", "backpack", "umbrella", "handbag", "tie",
    "suitcase", "frisbee", "skis", "snowboard", "sports ball", "kite", "baseball bat",
    "baseball glove", "skateboard", "surfboard", "tennis racket", "bottle", "wine glass", "cup",
    "fork", "knife", "spoon", "bowl", "banana", "apple", "sandwich",
    "orange", "broccoli", "carrot", "hot dog", "pizza", "donut", "cake",
    "chair", "couch", "potted plant", "bed", "dining table", "toilet", "tv",
    "laptop", "mouse", "remote", "keyboard", "cell phone", "microwave", "oven",
    "toaster", "sink", "refrigerator", "book", "clock", "vase", "scissors",
    "teddy bear", "hair drier", "toothbrush"
};


const std::vector<std::vector<unsigned int> > COLORS = {
    {0, 114, 189}, {217, 83, 25}, {237, 177, 32}, {126, 47, 142}, {119, 172, 48}, {77, 190, 238},
    {162, 20, 47}, {76, 76, 76}, {153, 153, 153}, {255, 0, 0}, {255, 128, 0}, {191, 191, 0},
    {0, 255, 0}, {0, 0, 255}, {170, 0, 255}, {85, 85, 0}, {85, 170, 0}, {85, 255, 0},
    {170, 85, 0}, {170, 170, 0}, {170, 255, 0}, {255, 85, 0}, {255, 170, 0}, {255, 255, 0},
    {0, 85, 128}, {0, 170, 128}, {0, 255, 128}, {85, 0, 128}, {85, 85, 128}, {85, 170, 128},
    {85, 255, 128}, {170, 0, 128}, {170, 85, 128}, {170, 170, 128}, {170, 255, 128}, {255, 0, 128},
    {255, 85, 128}, {255, 170, 128}, {255, 255, 128}, {0, 85, 255}, {0, 170, 255}, {0, 255, 255},
    {85, 0, 255}, {85, 85, 255}, {85, 170, 255}, {85, 255, 255}, {170, 0, 255}, {170, 85, 255},
    {170, 170, 255}, {170, 255, 255}, {255, 0, 255}, {255, 85, 255}, {255, 170, 255}, {85, 0, 0},
    {128, 0, 0}, {170, 0, 0}, {212, 0, 0}, {255, 0, 0}, {0, 43, 0}, {0, 85, 0},
    {0, 128, 0}, {0, 170, 0}, {0, 212, 0}, {0, 255, 0}, {0, 0, 43}, {0, 0, 85},
    {0, 0, 128}, {0, 0, 170}, {0, 0, 212}, {0, 0, 255}, {0, 0, 0}, {36, 36, 36},
    {73, 73, 73}, {109, 109, 109}, {146, 146, 146}, {182, 182, 182}, {219, 219, 219}, {0, 114, 189},
    {80, 183, 189}, {128, 128, 0}
};

// void checkSystemMemory() {
//     size_t free_memory, total_memory;
//     cudaMemGetInfo(&free_memory, &total_memory);
//     std::cout << "GPU 总内存: " << total_memory / 1024 / 1024 << " MB" << std::endl;
//     std::cout << "GPU 可用内存: " << free_memory / 1024 / 1024 << " MB" << std::endl;
//
//     std::ifstream meminfo("/proc/meminfo");
//     std::string line;
//     while (std::getline(meminfo, line)) {
//         if (line.find("MemTotal") != std::string::npos ||
//             line.find("MemFree") != std::string::npos ||
//             line.find("MemAvailable") != std::string::npos) {
//             std::cout << line << std::endl;
//         }
//     }
// }
void calculate_time(const std::string &info, const std::chrono::system_clock::time_point &start,
                    const std::chrono::system_clock::time_point &end) {
    auto ms = (double) std::chrono::duration_cast<std::chrono::microseconds>(end - start).count() / 1000.;
    if (ms >= 60000.0) {
        int total_ms = static_cast<int>(ms);
        int minutes = total_ms / 60000;
        int seconds = (total_ms % 60000) / 1000;
        int millis = total_ms % 1000;
        printf("%s: %d min %d s %d ms\n", info.c_str(), minutes, seconds, millis);
    } else if (ms >= 1000.0) {
        printf("%s: %.3f s\n", info.c_str(), ms / 1000.0);
    } else {
        printf("%s: %.3f ms\n", info.c_str(), ms);
    }
}

void VideoDetect(const std::string &engine_file_path, const fs::path &video_path,
                 const std::vector<std::string> &targetClasses, const std::string &resultDir,
                 int batchSize, int inference_Threads, int writerThreadCount) {
}

bool isVideo(const fs::path &path) {
    std::string suffix = path.extension().string();
    return (suffix == ".mp4" || suffix == ".avi" || suffix == ".m4v" || suffix == ".mpeg" || suffix == ".mov"
            || suffix == ".mkv");
}

bool isImage(const fs::path &path) {
    std::string suffix = path.extension().string();
    return (suffix == ".jpg" || suffix == ".jpeg" || suffix == ".png");
}

std::atomic<bool> should_exit{false};
int main(int argc, char **argv) {
    // const std::string engine_file_path{argv[1]};
    // const fs::path path{argv[2]};
    // if (argc != 3) {
    //     fprintf(stderr, "Usage: %s [engine_path] [image_path/image_dir/video_path]\n", argv[0]);
    //     return -1;
    // }

    // crow::SimpleApp app;
    // // 定义退出路由
    // CROW_ROUTE(app, "/exit")
    // ([](const crow::request& req) {
    //     auto key = req.url_params.get("key");
    //     if (key && std::string(key) == "8083") {
    //         should_exit = true;
    //         return "Server will exit.";
    //     }
    //     return "Invalid key.";
    // });
    //
    // CROW_ROUTE(app, "/helloworld")//没有指定 .methods(...)，默认就是处理 GET 请求
    // ([] {
    //     crow::json::wvalue x;
    //     x["message"] = "Hello, World!";
    //     return x;
    // });

    // CROW_ROUTE(app, "/low_price_recommend").methods("POST"_method)([](const crow::request &req) {
    //     auto x = crow::json::load(req.body); //变量x为具体传进来的参数
    //     // crow::json::wvalue为返回的json格式数据 通过x[""].s()将对应的参数转成string
    //     crow::json::wvalue return_ret({}); //返回结果
    //     if (!x) {
    //         //参数不全
    //         return_ret["status_code"] = std::string("0");
    //         return crow::response(return_ret);
    //     } else {
    //         return_ret = myfounction.low_price_recommend( //myfounction为封装的一个类创建的对象
    //             x["flight_date"].s(),
    //             x["flight_departure"].s(),
    //             x["flight_arrival"].s(),
    //             x["flight_agent"].s(),
    //             x["flight_retCounts"].s()
    //         );
    //         return crow::response(return_ret);
    //     }
    // });

    // // 在子线程中运行 Crow，主线程负责监控是否退出
    // std::thread server_thread([&]() {
    //     app.port(8083).multithreaded().run();//.multithreaded() - 启用多线程模式，让服务器可以同时处理多个请求
    // });
    // // 主线程轮询退出标志
    // while (!should_exit) {
    //     std::this_thread::sleep_for(std::chrono::milliseconds(100));
    // }
    // app.stop();               // 停止 Crow 服务器
    // server_thread.join();     // 等待线程结束


    const std::string engine_file_path{"../models/yolov8s.engine"};
    std::vector<fs::path> videoPathList{
        // "../data/1.mp4",
        // "../data/2.mp4",
        // "../data/3.mp4",
        // "../data/4.mp4",
        // "../data/5.mp4",
        // "../data/6.mp4",
        // "../data/7.mp4",
        "../data/8.mp4"
    };
    std::vector<std::string> targetClasses = {"person", "car"}; //（）
    std::string resultDir = "../output"; //（）


    std::vector<cv::String> imagePathList;
    std::vector<Object> objs;
    cv::Mat res, image;
    cv::Size size = cv::Size{640, 640};
    int batchSize = 4;
    int inference_Threads = 2; // 启动消费者线程池
    int writerThreadCount = 1; // 写入线程
    tbb::concurrent_bounded_queue<Batch> queue; ///  Intel TBB
    queue.set_capacity(1200); // 设置队列容量，有必要
    tbb::concurrent_bounded_queue<ImageSaveItem> saveQueue;
    std::atomic<bool> writerDone(false);
    std::atomic<bool> done{false};
    std::atomic<int> frameCounter{0};
    cv::Size inputSize{640, 640};
    int totalFrames = 0;

    std::cout << "只检测以下类别: ";
    for (const auto &cls: targetClasses)
        std::cout << cls << " ";

    // 准备输出目录
    if (fs::exists(resultDir)) {
        for (const auto &entry: fs::directory_iterator(resultDir))
            fs::remove_all(entry.path());
    } else fs::create_directories(resultDir);


    auto start = std::chrono::system_clock::now();
    // 启动生产者线程
    std::vector<std::thread> producers; //多少个视频就多少个生产者
    if (videoPathList.empty())
        return -1; // 如果没有视频路径，直接返回
    for (auto &path: videoPathList) {
        if (isVideo(path)) {
            cv::VideoCapture cap(path.string());
            totalFrames += static_cast<int>(cap.get(cv::CAP_PROP_FRAME_COUNT));

            std::string videoName = fs::path(path.string()).filename().string();
            safe_print("有" + std::to_string(totalFrames) + "帧");
            producers.emplace_back(frameProducer, path.string(), std::ref(queue), std::ref(done), batchSize, videoName);
        }
    }

    // int numThreads = static_cast<int>(std::thread::hardware_concurrency()) - 1;
    std::vector<std::thread> workers;
    for (int id = 1; id <= inference_Threads; ++id)
        workers.emplace_back(workerConsumer, id,
                             std::ref(engine_file_path), std::ref(queue), std::ref(done),
                             std::ref(frameCounter), inputSize, resultDir,
                             std::ref(CLASS_NAMES), std::ref(targetClasses), std::ref(saveQueue));

    std::vector<std::thread> writerThreads;
    for (int i = 0; i < writerThreadCount; ++i)
        writerThreads.emplace_back(imageWriterThread, std::ref(saveQueue), std::ref(writerDone),
                                   std::ref(CLASS_NAMES), std::ref(COLORS));

    while (!done || frameCounter.load() < totalFrames) {
        // 主线程显示进度
        safe_print(PrintMode::INFO, "\r已处理: " + std::to_string(frameCounter.load()) + " 帧", true);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    calculate_time("inference cost", start, std::chrono::system_clock::now());
    for (auto &w: producers)
        w.join(); // 确保生产者线程完成
    safe_print("读取视频线程完成...");
    for (auto &w: workers)
        w.join();
    safe_print("推理完成...，等待图像写入线程完成...");

    writerDone = true; // 设置writerDone标志，通知写入线程可以退出
    for (auto &w: writerThreads)
        w.join();
    safe_print("image write线程完成");

    auto end = std::chrono::system_clock::now();
    safe_print("处理完成，总共帧数: " + std::to_string(frameCounter.load()) + " 帧");
    calculate_time("all time cost", start, end);

    return 0;
}
