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

static std::string trim(const std::string &s) {
    size_t a = 0;
    while (a < s.size() && std::isspace((unsigned char) s[a])) ++a;
    if (a == s.size()) return "";
    size_t b = s.size() - 1;
    while (b > a && std::isspace((unsigned char) s[b])) --b;
    return s.substr(a, b - a + 1);
}

static std::vector<std::string> parseJsonLikeArray(const std::string &s) {
    // 仅支持简单的 ["a","b"] 风格，忽略转义等复杂情况
    std::vector<std::string> out;
    std::string cur;
    bool inQuotes = false;
    for (size_t i = 0; i < s.size(); ++i) {
        char c = s[i];
        if (c == '"') {
            if (inQuotes) {
                out.push_back(cur);
                cur.clear();
            }
            inQuotes = !inQuotes;
        } else if (inQuotes) {
            cur.push_back(c);
        }
    }
    return out;
}

//从HTTP请求的 Content-Type 头部中提取"boundary"边界参数分隔符，后续分割不同的表单项
static std::string getBoundary(const std::string &contentType) {
    // （处理 multipart/form-data 类型的请求）
    const std::string key = "boundary="; //定义要搜索的关键词 "boundary="
    size_t pos = contentType.find(key);
    if (pos == std::string::npos) return "";
    std::string b = contentType.substr(pos + key.size()); //从 "boundary=" 后面的位置开始截取字符串，获取边界值
    // 有些浏览器会带引号 boundary="----WebKit..."
    if (!b.empty() && b.front() == '"' && b.back() == '"')
        b = b.substr(1, b.size() - 2);
    return "--" + b; // 寻找时使用前缀 "--"，因为在 multipart 消息中，边界标记行总是以 "--" 开头，以这种形式分隔：--[boundary]
    //boundary=----WebKitFormBoundary7MA4YWxkTrZu0gW"，返回值会是 "------WebKitFormBoundary7MA4YWxkTrZu0gW"
}

// 解析 multipart/form-data 格式的请求体，提取 flag、selectedClasses 和文件数据
static void parseMultipart(const std::string &body, const std::string &boundary,
                           std::string &flag, std::vector<std::string> &selectedClasses,
                           std::string &fileData, std::string &fileNameOut) {
    size_t pos = 0;
    while (true) {
        //遍历整个 body，这是 multipart/form-data 格式解析的必然要求
        pos = body.find(boundary, pos);
        if (pos == std::string::npos) break;
        pos += boundary.size();

        // 检查结束边界 "--"
        if (pos + 2 <= body.size() && body.substr(pos, 2) == "--") break;
        if (pos + 2 <= body.size() && body.substr(pos, 2) == "\r\n") pos += 2;

        // header 与 数据之间以 "\r\n\r\n" 分隔
        size_t headerEnd = body.find("\r\n\r\n", pos);
        if (headerEnd == std::string::npos) break;
        std::string header = body.substr(pos, headerEnd - pos);
        size_t dataStart = headerEnd + 4;

        // 下一个 boundary 为数据结束位置
        size_t nextBoundary = body.find(boundary, dataStart);
        if (nextBoundary == std::string::npos) break;
        size_t dataEnd = nextBoundary;
        // 去掉数据尾部可能的 CRLF
        if (dataEnd >= 2 && body.substr(dataEnd - 2, 2) == "\r\n") dataEnd -= 2;

        std::string data = body.substr(dataStart, dataEnd - dataStart);

        // 解析 header 中的 name 和 filename
        std::string name;
        std::string filename;
        size_t namePos = header.find("name=\"");
        if (namePos != std::string::npos) {
            size_t ns = namePos + 6;
            size_t ne = header.find('"', ns);
            if (ne != std::string::npos) name = header.substr(ns, ne - ns);
        }
        size_t filePos = header.find("filename=\"");
        if (filePos != std::string::npos) {
            size_t fs = filePos + 10;
            size_t fe = header.find('"', fs);
            if (fe != std::string::npos) filename = header.substr(fs, fe - fs);
        }

        if (!filename.empty()) {
            fileData = data;
            fileNameOut = filename;
        } else {
            if (name == "flag") flag = trim(data);
            else if (name == "selectedClasses") {
                selectedClasses.push_back(trim(data));
            }
        }

        pos = nextBoundary;
    }
    //前端用的是数组字符串，需要解析，实际上传时连同中括号会变成一个字符串
    if (selectedClasses.size() == 1) {
        std::string s = selectedClasses[0];
        std::string t = trim(s);
        if (!t.empty() && t.front() == '[' && t.back() == ']') {
            auto parsed = parseJsonLikeArray(t);
            selectedClasses = parsed; // 如果解析成功，替换 selectedClasses
        }
    }
}

// 全局变量用于任务管理
std::mutex tasks_mutex;
std::map<std::string, Task> tasks;

std::atomic<bool> should_exit{false};
std::map<std::string, std::vector<std::string> > analysisResults; //<guid, analysisResults>


int main() {
    crow::SimpleApp app;

    CROW_ROUTE(app, "/helloworld") //没有指定 .methods(...)，默认就是处理 GET 请求
    ([] {
        crow::json::wvalue x;
        x["message"] = "Hello, World!";
        return x; //会返回一个默认的 200 OK状态码的响应，这表示请求成功。
        // return crow::response(200,x);
    });

    CROW_ROUTE(app, "/exit")
    ([](const crow::request &req) {
        auto key = req.url_params.get("key");
        if (key && std::string(key) == "8083") {
            should_exit = true;
            //删除目录下的所有.mp4文件
            std::string cmd = "rm -f *.mp4";
            std::system(cmd.c_str());
            return crow::response(200, "Server is shutting down...");
        }
        return crow::response(403, "Invalid key.");
    });

    // 接收视频文件、flag、selectedClasses
    CROW_ROUTE(app, "/receive").methods("POST"_method)([](const crow::request &req) {
        std::string contentType = req.get_header_value("Content-Type");
        std::string boundary = getBoundary(contentType);
        if (boundary.empty())
            return crow::response(400, "No boundary found");
        std::vector<std::string> selectedClasses;
        std::string flag, fileData, incomingFileName;
        parseMultipart(req.body, boundary, flag, selectedClasses, fileData, incomingFileName);
        if (flag.empty())
            return crow::response(400, "Missing flag or file");
        if (fileData.empty()) {
            // 如果没有文件数据，直接利用缓存视频
            std::ifstream in(flag + ".mp4", std::ios::binary);
            if (!in)
                return crow::response(400, "本地视频文件不存在: " + flag);
            std::ostringstream sstr;
            sstr << in.rdbuf();
            fileData = sstr.str();
            in.close();
        }
        // 保存文件
        std::string inputVideo = flag + ".mp4";
        std::ofstream out(inputVideo, std::ios::binary);
        out.write(fileData.c_str(), static_cast<std::streamsize>(fileData.size()));
        out.close();

        // std::string flag = req.url_params.get("flag");
        // std::string inputVideo = flag + ".mp4";
        // std::ofstream out(inputVideo, std::ios::binary);
        // //body直接写入文件
        // out.write(req.body.c_str(), static_cast<std::streamsize>(req.body.size()));
        // out.close();

        {
            // 记录任务状态
            std::lock_guard<std::mutex> lock(tasks_mutex);
            tasks[flag] = {
                "pending",
                "",
                std::chrono::system_clock::now(),
                std::chrono::system_clock::time_point()
            };
        }
        // 启动处理任务
        std::thread task_thread([flag, selectedClasses,inputVideo]() {
            try {
                {
                    std::lock_guard<std::mutex> lock(tasks_mutex);
                    tasks[flag].status = "processing";
                }
                // 创建并启动 SearchVideo 任务
                const std::string engine_file_path{"../models/yolov8s.engine"};
                // std::vector<std::string> targetClasses = {"car"};
                std::string resultDir = "../output";
                std::string clipDir = "clips";
                std::string concatList = "clips/list.txt";
                std::string outputVideo = flag + "_finished.mp4";
                int batchSize = 4;
                int inference_Threads = 2;
                int writerThreadCount = 1;
                int JUMP = 3;

                SearchVideo sv;
                int ret = sv.run(engine_file_path, selectedClasses, resultDir, inputVideo, clipDir,
                                 concatList, outputVideo, batchSize, inference_Threads,
                                 writerThreadCount, JUMP);
                analysisResults[flag] = sv.getAnalysisResults();

                // 更新任务状态
                std::lock_guard<std::mutex> lock(tasks_mutex);
                tasks[flag].status = "completed";
                if (ret == 0) {
                    tasks[flag].status = "completed";
                } else {
                    tasks[flag].status = "failed";
                }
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

    // 返回结果 传来flag，返回对应的结果视频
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
        file.close(); // 关闭文件流
        std::remove(filename.c_str()); // std::remove 删除视频文件
        std::cout << "File " << filename << " has been sent and deleted" << std::endl;
        return res;
    });

    // 状态查询接口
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
        crow::json::wvalue result; // 返回JSON格式响应，包含任务的状态信息（flag, status, result_path, duration_seconds）
        result["flag"] = flag;
        result["status"] = task.status;
        result["result_path"] = task.result_path;

        // 计算耗时
        auto now = std::chrono::system_clock::now();
        auto end_time = task.status == "pending" || task.status == "processing" ? now : task.end_time;
        auto duration = std::chrono::duration_cast<std::chrono::seconds>(
            end_time - task.start_time).count();
        result["duration_seconds"] = static_cast<int>(duration);

        return crow::response(result); //Crow框架会自动将其序列化为JSON字符串，并设置适当的 Content-Type 头
    });

    CROW_ROUTE(app, "/analysis")([](const crow::request &req) {
        const std::string flag = req.url_params.get("flag");
        crow::json::wvalue result = crow::json::wvalue::list();
        for (size_t i = 0; i < analysisResults[flag].size(); i++)
            result[i] = analysisResults[flag][i]; //analysisResults字符串vector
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
