#pragma once
// 更新检查 + 自动下载（只用 GitHub 官方 Releases API，不需要自建服务器）
//
// 流程：GET /repos/<repo>/releases/latest -> 比较 tag_name 与 kGameVersion
//       -> 下载当前平台的资源 -> 用 API 返回的 digest(sha256) 校验 -> 安装并重启
//
// 网络访问按平台分工：
//   Linux / Windows : 调系统自带的 curl（Win10 1803+ 与所有主流发行版都有）
//   Android         : 走 Java 的 HttpURLConnection（见 UpdateHelper.java）
#include "core.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// ---- 单一版本来源 -----------------------------------------------------------
// 改这一行就够了；./tools/bump_version.sh 会把它同步到 Android 工程。
constexpr const char* kGameVersion = "0.2.6";
constexpr const char* kGitHubRepo = "xuboran-is-gay/Dark-Maggot-Breakout";
constexpr const char* kGitHubLatestUrl =
    "https://api.github.com/repos/xuboran-is-gay/Dark-Maggot-Breakout/releases/latest";

// "v0.2.6" / "V0.2.6 " -> "0.2.6"
std::string normalizeVersion(const std::string& v);
// 逐段比较主版本号：a<b 返回负数，相等返回 0，a>b 返回正数。
int compareVersion(const std::string& a, const std::string& b);
// 当前平台在 Releases 里该挑哪个资源。
bool assetMatchesPlatform(const std::string& name);

enum class UpdateState {
    IDLE,         // 还没检查过
    CHECKING,     // 正在请求 releases/latest
    UP_TO_DATE,   // 已经是最新
    AVAILABLE,    // 发现新版本，可以下载
    DOWNLOADING,  // 下载中（progress 0..1）
    VERIFYING,    // 校验 sha256
    READY,        // 下载并校验完成，可以安装
    FAILED        // 出错，message 里有原因
};

struct UpdateAsset {
    std::string name;
    std::string url;
    std::string digest;  // "sha256:xxxx"，GitHub 从 2024 起随每个资源返回
    i64 size = 0;
};

struct UpdateStatus {
    UpdateState state = UpdateState::IDLE;
    std::string latestTag;      // "v0.2.6"
    std::string latestVersion;  // "0.2.6"
    std::string message;        // 直接显示给玩家的文案
    float progress = 0.f;       // 0..1
    UpdateAsset asset;
    std::string filePath;       // 下载好的更新包绝对路径
};

class Updater {
public:
    // workDir：可写的临时/工作目录（存档目录）。installDir：可执行文件所在目录。
    void init(const std::string& workDir, const std::string& installDir);

    void startCheck();
    void startDownload();
    // 安装并重启。返回 false 表示当前状态不允许。
    bool startApply();
    // 主线程消费一次「请退出游戏」的请求。
    bool takeApplyRequest();

    bool busy();
    UpdateStatus status();
    bool checkedOnce() const { return checkedOnce_; }

    // 退出时调用；正在下载则取消并让工作线程自生自灭，不阻塞退出。
    void shutdown();

private:
    // 工作线程可能比 Updater 活得久（退出时下载还没结束），所以状态放在
    // shared_ptr 里由线程共同持有，避免 use-after-free。
    struct Shared {
        mutable std::mutex mtx;
        UpdateStatus st;
        std::atomic<bool> cancel{false};
    };
    std::shared_ptr<Shared> sh_ = std::make_shared<Shared>();
    std::thread worker_;
    std::atomic<bool> busy_{false};
    std::atomic<bool> applyRequested_{false};
    std::atomic<bool> checkedOnce_{false};
    std::string workDir_ = ".";
    std::string installDir_ = ".";

    void setState(UpdateState s, const std::string& msg);
    void setProgress(float p);
    void runCheck();
    void runDownload();
};
