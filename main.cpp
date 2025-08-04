#include "SearchVideo.h"
#include <cstdlib>

// #include "crow_all.h"
#include <crow.h>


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
    std::vector<std::string> targetClasses = {"car"}; //（）
    std::string resultDir = "../output"; //（）
    fs::path inputVideo = "../data/8.mp4";
    std::string clipDir = "clips";
    std::string concatList = "clips/list.txt";
    std::string outputVideo = inputVideo.stem().string() + "_output.mp4";
    int batchSize = 4;
    int inference_Threads = 2; // 启动消费者线程池
    int writerThreadCount = 1; // 写入线程
    int JUMP = 3; // 每多少帧处理一次
    SearchVideo sv;
    sv.run(engine_file_path, targetClasses, resultDir, inputVideo, clipDir, concatList, outputVideo, batchSize,
           inference_Threads, writerThreadCount, JUMP);

    return 0;
}
