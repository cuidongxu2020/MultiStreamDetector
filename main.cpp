#include "SearchVideo.h"
#include <cstdlib>
#include <mutex>
#include <map>
#include <chrono>
#include <thread>
#include <fstream>
#include <iostream>
#include <atomic>
#include <sstream>
// #include "crow_all.h"
#include <crow.h>

// 任务体
struct Task {
    std::string status; // 任务状态：pending, processing, completed, failed
    std::string result_path; // 结果文件路径
    std::chrono::system_clock::time_point start_time; // 开始时间
    std::chrono::system_clock::time_point end_time; // 结束时间
};

// 全局变量用于任务管理
std::mutex tasks_mutex;
std::map<std::string, Task> tasks;

std::atomic<bool> should_exit{false};

int main() {
    crow::SimpleApp app;

    CROW_ROUTE(app, "/helloworld") //没有指定 .methods(...)，默认就是处理 GET 请求
    ([] {
        crow::json::wvalue x;
        x["message"] = "Hello, World!";
        return x; //会返回一个默认的 200 OK状态码的响应，这表示请求成功。
        // return crow::response(200,x);
    });

    // 退出路由
    CROW_ROUTE(app, "/exit")
    ([](const crow::request &req) {
        auto key = req.url_params.get("key");
        if (key && std::string(key) == "8083") {
            should_exit = true;
            return crow::response(200, "Server is shutting down...");
        }
        return crow::response(403, "Invalid key.");
    });


    CROW_ROUTE(app, "/receive").methods("POST"_method)([](const crow::request &req) {
        std::string flag = req.url_params.get("flag");

        std::string inputVideo = flag + ".mp4";
        std::ofstream out(inputVideo, std::ios::binary);
        out.write(req.body.c_str(), static_cast<std::streamsize>(req.body.size()));
        out.close();

        // 记录任务状态
        {
            std::lock_guard<std::mutex> lock(tasks_mutex);
            tasks[flag] = {
                "pending",
                "",
                std::chrono::system_clock::now(),
                std::chrono::system_clock::time_point()
            };
        }

        // 启动处理任务
        std::thread task_thread([flag, inputVideo]() {
            try {
                {
                    std::lock_guard<std::mutex> lock(tasks_mutex);
                    tasks[flag].status = "processing";
                }

                // 创建并启动 SearchVideo 任务
                const std::string engine_file_path{"../models/yolov8s.engine"};
                std::vector<std::string> targetClasses = {"car"};
                std::string resultDir = "../output";
                std::string clipDir = "clips";
                std::string concatList = "clips/list.txt";
                std::string outputVideo = flag + "_finished.mp4";
                int batchSize = 4;
                int inference_Threads = 2;
                int writerThreadCount = 1;
                int JUMP = 3;

                SearchVideo sv;
                sv.run(engine_file_path, targetClasses, resultDir, inputVideo, clipDir,
                       concatList, outputVideo, batchSize, inference_Threads,
                       writerThreadCount, JUMP);

                // 更新任务状态
                std::lock_guard<std::mutex> lock(tasks_mutex);
                tasks[flag].status = "completed";
                tasks[flag].result_path = outputVideo;
                tasks[flag].end_time = std::chrono::system_clock::now();
                std::cout << "Task " << flag << " completed" << std::endl;
            } catch (const std::exception &e) {
                std::lock_guard<std::mutex> lock(tasks_mutex);
                tasks[flag].status = "failed";
                tasks[flag].end_time = std::chrono::system_clock::now();
                std::cout << "Task " << flag << " failed: " << e.what() << std::endl;
            }
        });
        task_thread.detach(); // 分离线程，让它在后台运行，完成后会自动释放资源

        return crow::response{flag};
    });

    // 返回结果 路由 传来flag返回对应的结果视频
    CROW_ROUTE(app, "/result")([](const crow::request &req) {
        auto flag = req.url_params.get("flag");

        std::string filename = std::string(flag) + "_finished.mp4";
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            return crow::response(404, "File not found");
        }

        crow::response res;
        res.code = 200;
        res.set_header("Content-Type", "video/mp4");
        res.set_header("Content-Disposition", "attachment; filename=\"" + filename + "\"");

        std::ostringstream sstr;
        sstr << file.rdbuf();
        res.body = sstr.str();
        return res;
    });

    // 添加状态查询接口
    CROW_ROUTE(app, "/task_status")([](const crow::request &req) {
        auto flag_ptr = req.url_params.get("flag");
        if (flag_ptr == nullptr) {
            return crow::response("Missing flag parameter");
        }
        const std::string flag = flag_ptr;

        std::lock_guard<std::mutex> lock(tasks_mutex);
        auto it = tasks.find(flag);
        if (it == tasks.end()) {
            return crow::response(404, "Task not found");
        }

        const auto &task = it->second;
        crow::json::wvalue result;
        result["flag"] = flag;
        result["status"] = task.status;
        result["result_path"] = task.result_path;

        // 计算耗时
        auto now = std::chrono::system_clock::now();
        auto end_time = task.status == "pending" || task.status == "processing" ? now : task.end_time;
        auto duration = std::chrono::duration_cast<std::chrono::seconds>(
            end_time - task.start_time).count();
        result["duration_seconds"] = static_cast<int>(duration);

        return crow::response(result);
    });

    // 在子线程中运行 Crow，主线程负责监控是否退出
    std::thread server_thread([&]() {
        // app.run()方法是阻塞的，调用后会一直运行直到服务器停止。如果在主线程调用，就无法执行其他代码
        app.port(8083).multithreaded().run(); //.multithreaded() - 启用多线程模式，让服务器可以同时处理多个请求
    });
    // 主线程轮询退出标志
    while (!should_exit) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    app.stop(); // 停止 Crow 服务器
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    std::cout << "Crow stop called\n";
    server_thread.join(); // 等待线程结束

    // const std::string engine_file_path{"../models/yolov8s.engine"};
    // std::vector<std::string> targetClasses = {"car"}; //（）
    // std::string resultDir = "../output"; //（）
    // fs::path inputVideo = "../data/8.mp4";
    // std::string clipDir = "clips";
    // std::string concatList = "clips/list.txt";
    // std::string outputVideo = inputVideo.stem().string() + "_finished.mp4";
    // int batchSize = 4;
    // int inference_Threads = 2; // 启动消费者线程池
    // int writerThreadCount = 1; // 写入线程
    // int JUMP = 3; // 每多少帧处理一次
    // SearchVideo sv;
    // sv.run(engine_file_path, targetClasses, resultDir, inputVideo, clipDir, concatList, outputVideo, batchSize,
    //        inference_Threads, writerThreadCount, JUMP);
    return 0;
}
