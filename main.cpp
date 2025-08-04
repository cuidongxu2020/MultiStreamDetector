#include "opencv2/opencv.hpp"
#include "yolov8_batch.h"
#include <chrono>
#include <fstream>
#include <threads.h>
#include <tbb/concurrent_queue.h>
#include <cstdlib> // for system()
#include <iomanip> // for std::setprecision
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

// 返回intervals 闭区间 [start, end]
std::vector<std::pair<int, int> > findTargetIntervals(const std::vector<bool> &hasTarget) {
    std::vector<std::pair<int, int> > intervals;
    int start = -1;
    for (int i = 0; i < static_cast<int>(hasTarget.size()); ++i) {
        if (hasTarget[i]) {
            if (start == -1) {
                start = i; // 有了 且没开始，进入起点
            }
        } else {
            if (start != -1) {
                intervals.emplace_back(start, i - 1); // 没有对象且start，保存区间
                start = -1;
            }
        }
    }

    if (start != -1) {
        // 如果结尾时仍在目标段，补上最后区间
        intervals.emplace_back(start, static_cast<int>(hasTarget.size()) - 1);
    }
    return intervals;
}


bool generateTimestampsCSV(const std::string &videoPath, const std::string &outputCSV) {
    if (!std::filesystem::exists(videoPath)) {
        safe_print(PrintMode::ERROR, "输入视频文件不存在:" + videoPath);
        return false;
    }
    // ffprobe -v error -select_streams v:0    -show_entries frame=pkt_pts_time   -of csv=p=0 8.mp4 > timestamps.csv
    std::string cmd = "ffprobe -v error -select_streams v:0 "
                      "-show_entries frame=pkt_pts_time "
                      "-of csv=p=0 "
                      "\"" + videoPath + "\" > \"" + outputCSV + "\"";
    safe_print("生成时间戳 CSV: " + cmd);

    int ret = std::system(cmd.c_str());
    if (ret != 0) {
        safe_print(PrintMode::ERROR, "ffprobe 执行失败，返回码: " + std::to_string(ret));
        return false;
    }

    return true;
}

// 读取帧时间戳 CSV
std::vector<double> loadFrameTimestamps(const std::string &filePath) {
    std::vector<double> timestamps;
    std::ifstream file(filePath);
    std::string line;
    while (std::getline(file, line)) {
        try {
            timestamps.push_back(std::stod(line));
        } catch (...) {
            continue;
        }
    }
    return timestamps;
}

std::vector<std::pair<int, int> > mergeCloseIntervals(const std::vector<std::pair<int, int> > &intervals,
                                                      int max_gap_frames) {
    std::vector<std::pair<int, int> > merged;
    if (intervals.empty()) return merged;

    auto current = intervals[0];
    for (int i = 1; i < intervals.size(); ++i) {
        const auto &next = intervals[i];
        if (next.first - current.second <= max_gap_frames) {
            current.second = next.second; // 间隔太小，合并
        } else {
            //current所在区间无法向后融合，保存当前，开始新段
            merged.push_back(current);
            current = next;
        }
    }
    merged.push_back(current); // 收尾
    return merged;
}

// 写剪辑命令 + 执行 + 写 list.txt
void clipVideoByIntervals(const std::string &inputVideo,
                          const std::vector<std::pair<int, int> > &frameIntervals,
                          const std::vector<double> &timestamps,
                          const std::string &clipDir,
                          const std::string &concatListPath,
                          const std::string &outputVideo,
                          double fps) {
    fs::create_directories(clipDir);
    std::ofstream concatFile(concatListPath);
    const double epsilon = 0.5 / fps; // 保留半帧的冗余区间
    if (!concatFile.is_open()) {
        safe_print(PrintMode::ERROR, "无法写入 concat list 文件");
        return;
    }

    for (size_t i = 0; i < frameIntervals.size(); ++i) {
        int startFrame = frameIntervals[i].first;
        int endFrame = frameIntervals[i].second;

        if (startFrame >= timestamps.size() || endFrame >= timestamps.size()) {
            safe_print(PrintMode::ERROR, "非法帧号: " + std::to_string(startFrame) + " 或 " + std::to_string(endFrame));
            continue;
        }

        double startTime = std::max(0.0, timestamps[startFrame] - epsilon);
        double endTime = timestamps[endFrame + 1] + epsilon; // +1 保证尾帧包含在内
        double duration = endTime - startTime;

        std::ostringstream clipPath;
        clipPath << clipDir << "/clip_" << std::setfill('0') << std::setw(3) << i << ".mp4";

        std::ostringstream cmd;
        // 使用 ffmpeg 剪辑视频
        // -ss: 开始时间，-t: 持续时间，-i : 输入视频，-c copy: 复制编码
        // -y: 覆盖输出文件
        //ffmpeg -ss 12.34 -to 45.67 -i input.mp4 -avoid_negative_ts make_zero -fflags +genpts -reset_timestamps 1 -c copy clip_001.mp4
        cmd << "ffmpeg -y -ss " << std::fixed << std::setprecision(6) << startTime
                << " -t " << duration
                << " -i \"" << inputVideo << "\""
                << " -avoid_negative_ts make_zero -fflags +genpts -reset_timestamps 1"
                << " -c copy \"" << clipPath.str() << "\"";

        safe_print(PrintMode::ERROR, "执行剪辑: " + cmd.str());
        std::system(cmd.str().c_str());

        // 写入 list.txt 用于 concat
        concatFile << "file '" << fs::path(clipPath.str()).filename().string() << "'\n";
    }

    concatFile.close();

    // 拼接输出视频
    std::ostringstream concatCmd;
    concatCmd << "ffmpeg -y -f concat -safe 0 -i \"" << concatListPath
            << "\" -c copy \"" << outputVideo << "\"";
    std::cout << "执行拼接: " << concatCmd.str() << std::endl;
    std::system(concatCmd.str().c_str());
}

std::atomic<bool> should_exit{false};

int main() {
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
    // std::vector<std::string> targetClasses = {"person", "car"}; //（）
    std::vector<std::string> targetClasses = {"car"}; //（）
    std::string resultDir = "../output"; //（）
    // std::vector<fs::path> videoPathList{
    //     // "../data/1.mp4",
    //     // "../data/2.mp4",
    //     // "../data/3.mp4",
    //     // "../data/4.mp4",
    //     // "../data/5.mp4",
    //     // "../data/6.mp4",
    //     // "../data/7.mp4",
    //     ""
    // };
    fs::path inputVideo = "../data/8.mp4";
    std::string timestampCSV = "timestamps.csv";
    std::string clipDir = "clips";
    std::string concatList = "clips/list.txt";
    // std::string outputVideo = "final_output.mp4";
    std::string outputVideo = inputVideo.stem().string() + "_output.mp4";
    // 自动生成 timestamps.csv
    if (!generateTimestampsCSV(inputVideo.string(), timestampCSV)) {
        std::cerr << "时间戳提取失败" << std::endl;
        return 1;
    }
    // 加载时间戳
    std::vector<double> timestamps = loadFrameTimestamps(timestampCSV);


    std::vector<cv::String> imagePathList;
    std::vector<Object> objs;
    cv::Mat res, image;
    cv::Size size = cv::Size{640, 640};
    int batchSize = 4;
    int inference_Threads = 2; // 启动消费者线程池
    int writerThreadCount = 1; // 写入线程
    int JUMP = 3; // 每多少帧处理一次

    tbb::concurrent_bounded_queue<Batch> queue; ///  Intel TBB
    queue.set_capacity(1200); // 设置队列容量，有必要
    tbb::concurrent_bounded_queue<ImageSaveItem> saveQueue;
    std::atomic<bool> writerDone(false);
    std::atomic<bool> done{false};
    std::atomic<int> frameCounter{0};
    cv::Size inputSize{640, 640};
    double fps;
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
    std::thread producer;
    fps = cv::VideoCapture(inputVideo.string()).get(cv::CAP_PROP_FPS);
    if (isVideo(inputVideo)) {
        cv::VideoCapture cap(inputVideo.string());
        totalFrames += static_cast<int>(cap.get(cv::CAP_PROP_FRAME_COUNT));

        std::string videoName = fs::path(inputVideo.string()).filename().string();
        safe_print("有" + std::to_string(totalFrames) + "帧");
        producer = std::thread(frameProducer, inputVideo.string(), std::ref(queue), std::ref(done), batchSize,
                               videoName,
                               JUMP);
    } else {
        safe_print("输入路径不是视频文件: " + inputVideo.string());
        return -1;
    }

    // int numThreads = static_cast<int>(std::thread::hardware_concurrency()) - 1;
    std::vector<std::thread> workers;
    for (int id = 1; id <= inference_Threads; ++id)
        // workers.push_back(std::thread(workerConsumer, id, ...));
        workers.emplace_back(workerConsumer, id,
                             std::ref(engine_file_path), std::ref(queue), std::ref(done),
                             std::ref(frameCounter), inputSize, resultDir,
                             std::ref(CLASS_NAMES), std::ref(targetClasses), std::ref(saveQueue));

    std::vector hasTarget(totalFrames + JUMP * 2, false); // hasTarget[i] 表示第 i 帧是否包含车
    std::vector<std::thread> writerThreads;
    for (int i = 0; i < writerThreadCount; ++i)
        writerThreads.emplace_back(imageWriterThread, std::ref(saveQueue), std::ref(writerDone),
                                   std::ref(CLASS_NAMES), std::ref(COLORS), std::ref(hasTarget));

    while (!done || frameCounter.load() * JUMP < totalFrames) {
        // 主线程显示进度
        safe_print(PrintMode::INFO, "\r已处理: " + std::to_string(frameCounter.load()) + " 帧", true);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    calculate_time("inference cost", start, std::chrono::system_clock::now());

    producer.join(); // 确保生产者线程完成
    safe_print("读取视频线程完成...");
    for (auto &w: workers)
        w.join();
    safe_print("推理完成...，等待图像写入线程完成...");

    writerDone = true; // 设置writerDone标志，通知写入线程可以退出
    for (auto &w: writerThreads)
        w.join();
    safe_print("image write线程完成");

    auto end = std::chrono::system_clock::now();
    safe_print("处理完成，总共处理帧数: " + std::to_string(frameCounter.load()) + " 帧");
    calculate_time("all time cost", start, end);

    safe_print("fps" + std::to_string(fps));

    // 填补未检测帧的状态
    for (int i = 1; i < hasTarget.size(); ++i) {
        if (i % JUMP != 0)
            hasTarget[i] = hasTarget[i - 1]; // 如果不是每JUMP帧,则继承前一帧的状态
    }
    // 基于 hasTarget 找出初步区间
    std::vector<std::pair<int, int> > intervals = findTargetIntervals(hasTarget);
    // 两段视频间隔不超过2秒（fps帧），就并间区间  增加合并区间的要求间隔以解决微重复片段
    auto final_intervals = mergeCloseIntervals(intervals, static_cast<int>(2*fps));
    // 剪辑 + 拼接
    clipVideoByIntervals(inputVideo.string(), final_intervals, timestamps, clipDir, concatList, outputVideo, fps);

    return 0;
}
