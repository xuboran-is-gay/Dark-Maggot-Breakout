#include "updater.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <system_error>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#  include <process.h>
#  define MAG_POPEN  _popen
#  define MAG_PCLOSE _pclose
#else
#  include <sys/types.h>
#  include <sys/wait.h>
#  include <unistd.h>
#  define MAG_POPEN  popen
#  define MAG_PCLOSE pclose
#endif

#ifdef __ANDROID__
#  include <SDL_system.h>
#  include <jni.h>
#endif

namespace fs = std::filesystem;

// ===========================================================================
// 版本号
// ===========================================================================

std::string normalizeVersion(const std::string& v) {
    std::string s;
    size_t i = 0;
    while (i < v.size() && (unsigned char)v[i] <= ' ') ++i;
    if (i < v.size() && (v[i] == 'v' || v[i] == 'V')) ++i;
    for (; i < v.size(); ++i) {
        char c = v[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') break;
        s += c;
    }
    return s;
}

int compareVersion(const std::string& a, const std::string& b) {
    std::string sa = normalizeVersion(a), sb = normalizeVersion(b);
    size_t ia = 0, ib = 0;
    for (int part = 0; part < 8; ++part) {
        long na = 0, nb = 0;
        while (ia < sa.size() && std::isdigit((unsigned char)sa[ia])) na = na * 10 + (sa[ia++] - '0');
        while (ib < sb.size() && std::isdigit((unsigned char)sb[ib])) nb = nb * 10 + (sb[ib++] - '0');
        if (na != nb) return na < nb ? -1 : 1;
        // 跳过 '.' / '-' / '+'
        if (ia < sa.size() && !std::isdigit((unsigned char)sa[ia])) ++ia;
        if (ib < sb.size() && !std::isdigit((unsigned char)sb[ib])) ++ib;
        if (ia >= sa.size() && ib >= sb.size()) break;
        if (ia >= sa.size() && ib < sb.size()) {
            // a 已经结束，b 还有非零段 => a < b
            bool more = false;
            for (size_t k = ib; k < sb.size(); ++k)
                if (std::isdigit((unsigned char)sb[k]) && sb[k] != '0') more = true;
            return more ? -1 : 0;
        }
        if (ib >= sb.size() && ia < sa.size()) {
            bool more = false;
            for (size_t k = ia; k < sa.size(); ++k)
                if (std::isdigit((unsigned char)sa[k]) && sa[k] != '0') more = true;
            return more ? 1 : 0;
        }
    }
    return 0;
}

bool assetMatchesPlatform(const std::string& name) {
#if defined(_WIN32)
    return name.find("windows") != std::string::npos;
#elif defined(__ANDROID__)
    return name.size() > 4 && name.compare(name.size() - 4, 4, ".apk") == 0;
#else
    return name.find("linux") != std::string::npos;
#endif
}

// ===========================================================================
// SHA-256（自带实现，避免依赖 openssl / 平台库）
// ===========================================================================
namespace {

struct Sha256 {
    u32 h[8];
    u64 len = 0;
    u8  buf[64];
    size_t bufLen = 0;

    Sha256() {
        static const u32 init[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                    0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
        std::memcpy(h, init, sizeof h);
    }
    static u32 rotr(u32 x, int n) { return (x >> n) | (x << (32 - n)); }

    void block(const u8* p) {
        static const u32 K[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
            0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
            0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
            0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
            0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
            0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
            0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
            0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
            0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
        u32 w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = ((u32)p[i * 4] << 24) | ((u32)p[i * 4 + 1] << 16) |
                   ((u32)p[i * 4 + 2] << 8) | (u32)p[i * 4 + 3];
        for (int i = 16; i < 64; ++i) {
            u32 s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            u32 s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        u32 a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
        for (int i = 0; i < 64; ++i) {
            u32 S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            u32 ch = (e & f) ^ (~e & g);
            u32 t1 = k + S1 + ch + K[i] + w[i];
            u32 S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            u32 maj = (a & b) ^ (a & c) ^ (b & c);
            u32 t2 = S0 + maj;
            k = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d;
        h[4] += e; h[5] += f; h[6] += g; h[7] += k;
    }

    void update(const void* data, size_t n) {
        const u8* p = (const u8*)data;
        len += n;
        while (n > 0) {
            size_t take = std::min(n, sizeof buf - bufLen);
            std::memcpy(buf + bufLen, p, take);
            bufLen += take;
            p += take;
            n -= take;
            if (bufLen == 64) { block(buf); bufLen = 0; }
        }
    }

    std::string hexDigest() {
        u64 bits = len * 8;
        u8 pad = 0x80;
        update(&pad, 1);
        u8 zero = 0;
        while (bufLen != 56) update(&zero, 1);
        u8 lenBytes[8];
        for (int i = 0; i < 8; ++i) lenBytes[i] = (u8)(bits >> (56 - i * 8));
        update(lenBytes, 8);
        char out[65];
        for (int i = 0; i < 8; ++i)
            std::snprintf(out + i * 8, 9, "%08x", h[i]);
        out[64] = 0;
        return std::string(out);
    }
};

std::string sha256File(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return std::string();
    Sha256 ctx;
    std::vector<char> buf(1 << 16);
    while (f) {
        f.read(buf.data(), (std::streamsize)buf.size());
        std::streamsize got = f.gcount();
        if (got > 0) ctx.update(buf.data(), (size_t)got);
    }
    return ctx.hexDigest();
}

// ===========================================================================
// 小工具
// ===========================================================================
std::string pathJoin(const std::string& a, const std::string& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    char last = a.back();
    if (last == '/' || last == '\\') return a + b;
    return a + "/" + b;
}

#ifndef __ANDROID__
std::string trimStr(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (unsigned char)s[a] <= ' ') ++a;
    while (b > a && (unsigned char)s[b - 1] <= ' ') --b;
    return s.substr(a, b - a);
}

// 把多行错误信息压成一行，方便塞进状态栏。
std::string oneLine(const std::string& s, size_t maxLen = 90) {
    std::string out;
    bool space = false;
    for (char c : s) {
        if (c == '\n' || c == '\r' || c == '\t' || c == ' ') { space = true; continue; }
        if (space && !out.empty()) out += ' ';
        space = false;
        out += c;
        if (out.size() >= maxLen) { out += "…"; break; }
    }
    return trimStr(out);
}

std::string quoteArg(const std::string& s) {
#ifdef _WIN32
    return "\"" + s + "\"";
#else
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
#endif
}

// 运行命令并抓取 stdout+stderr，返回退出码（-1 = 无法启动）。
int runCapture(const std::string& cmd, std::string* out) {
    std::string full = cmd + " 2>&1";
    FILE* p = MAG_POPEN(full.c_str(), "r");
    if (!p) return -1;
    if (out) out->clear();
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, p)) > 0) {
        if (out) {
            out->append(buf, n);
            if (out->size() > 400000) break;
        }
    }
    int st = MAG_PCLOSE(p);
    if (st == -1) return -1;
#ifdef _WIN32
    return st;
#else
    if (WIFEXITED(st)) return WEXITSTATUS(st);
    return -1;
#endif
}

bool spawnDetached(const std::string& cmd) {
#ifdef _WIN32
    std::vector<char> buf(cmd.begin(), cmd.end());
    buf.push_back(0);
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessA(nullptr, buf.data(), nullptr, nullptr, FALSE,
                             CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP,
                             nullptr, nullptr, &si, &pi);
    if (!ok) return false;
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return true;
#else
    pid_t pid = fork();
    if (pid < 0) return false;
    if (pid == 0) {
        setsid();
        pid_t mid = fork();
        if (mid != 0) _exit(0);
        execl("/bin/sh", "sh", "-c", cmd.c_str(), (char*)nullptr);
        _exit(127);
    }
    int st = 0;
    waitpid(pid, &st, 0);
    return true;
#endif
}

bool fileExists(const std::string& p) {
    std::error_code ec;
    return fs::exists(p, ec) && fs::is_regular_file(p, ec);
}

// 解压目录里如果只有一个子目录（发布包通常打成 <名字>/ 一层），进到里面。
std::string unwrapSingleDir(const std::string& dir) {
    std::error_code ec;
    std::string onlyDir;
    int entries = 0;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        ++entries;
        if (entries > 1) return dir;
        if (it->is_directory(ec)) onlyDir = it->path().string();
        else return dir;
    }
    return (entries == 1 && !onlyDir.empty()) ? onlyDir : dir;
}
#endif // !__ANDROID__

// ===========================================================================
// 极简 JSON 读取（GitHub 的 releases/latest 结构固定，够用）
// ===========================================================================
bool jsonStr(const std::string& js, size_t from, const char* key, std::string& out) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = js.find(pat, from);
    if (p == std::string::npos) return false;
    size_t i = p + pat.size();
    while (i < js.size() && (unsigned char)js[i] <= ' ') ++i;
    if (i >= js.size() || js[i] != ':') return false;
    ++i;
    while (i < js.size() && (unsigned char)js[i] <= ' ') ++i;
    if (i >= js.size() || js[i] != '"') return false;
    ++i;
    std::string s;
    while (i < js.size() && js[i] != '"') {
        if (js[i] == '\\' && i + 1 < js.size()) {
            char e = js[i + 1];
            if (e == 'n') s += '\n';
            else if (e == 't') s += '\t';
            else if (e == 'r') s += '\r';
            else if (e == 'u') {
                // 版本号/文件名都是 ASCII，跳过 \uXXXX
                i += 6;
                continue;
            } else s += e;
            i += 2;
        } else {
            s += js[i++];
        }
    }
    out = s;
    return true;
}

bool jsonInt(const std::string& js, size_t from, const char* key, i64& out) {
    std::string pat = std::string("\"") + key + "\"";
    size_t p = js.find(pat, from);
    if (p == std::string::npos) return false;
    size_t i = p + pat.size();
    while (i < js.size() && (unsigned char)js[i] <= ' ') ++i;
    if (i >= js.size() || js[i] != ':') return false;
    ++i;
    while (i < js.size() && (unsigned char)js[i] <= ' ') ++i;
    bool neg = false;
    if (i < js.size() && js[i] == '-') { neg = true; ++i; }
    if (i >= js.size() || !std::isdigit((unsigned char)js[i])) return false;
    i64 v = 0;
    while (i < js.size() && std::isdigit((unsigned char)js[i])) v = v * 10 + (js[i++] - '0');
    out = neg ? -v : v;
    return true;
}

} // namespace

// ===========================================================================
// 网络层
// ===========================================================================
namespace {

#ifdef __ANDROID__
// ---- Android: 走 Java 的 HttpURLConnection（原生侧没有 TLS） ----------------
JNIEnv* androidEnv() { return (JNIEnv*)SDL_AndroidGetJNIEnv(); }

// 从 Activity 的 ClassLoader 里找类。attached 线程上 FindClass 用的是系统
// class loader，找不到我们自己的类，所以必须绕这一圈。
jclass androidFindClass(JNIEnv* env, const char* name) {
    jobject act = (jobject)SDL_AndroidGetActivity();
    if (!act) return nullptr;
    jclass actCls = env->GetObjectClass(act);
    if (!actCls) return nullptr;
    jmethodID getCl = env->GetMethodID(actCls, "getClassLoader", "()Ljava/lang/ClassLoader;");
    jobject cl = getCl ? env->CallObjectMethod(act, getCl) : nullptr;
    if (!cl) { env->DeleteLocalRef(actCls); return nullptr; }
    jclass clCls = env->GetObjectClass(cl);
    jmethodID loadClass = clCls ? env->GetMethodID(clCls, "loadClass",
                                                   "(Ljava/lang/String;)Ljava/lang/Class;")
                                : nullptr;
    jclass out = nullptr;
    if (loadClass) {
        jstring jn = env->NewStringUTF(name);
        out = (jclass)env->CallObjectMethod(cl, loadClass, jn);
        env->DeleteLocalRef(jn);
        if (env->ExceptionCheck()) { env->ExceptionClear(); out = nullptr; }
    }
    env->DeleteLocalRef(clCls);
    env->DeleteLocalRef(cl);
    env->DeleteLocalRef(actCls);
    return out;
}

bool androidHttpGet(const std::string& url, std::string& out, std::string& err) {
    JNIEnv* env = androidEnv();
    if (!env) { err = "JNI 环境不可用"; return false; }
    jclass cls = androidFindClass(env, "com/maggot/breakout/UpdateHelper");
    if (!cls) { err = "找不到 UpdateHelper 类"; return false; }
    jmethodID m = env->GetStaticMethodID(cls, "httpGet", "(Ljava/lang/String;)Ljava/lang/String;");
    if (!m) { env->DeleteLocalRef(cls); err = "找不到 httpGet 方法"; return false; }
    jstring ju = env->NewStringUTF(url.c_str());
    jstring jr = (jstring)env->CallStaticObjectMethod(cls, m, ju);
    env->DeleteLocalRef(ju);
    bool ok = true;
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        // 取出异常信息
        jthrowable ex = env->ExceptionOccurred();
        (void)ex;
        err = "网络请求失败（Android）";
        ok = false;
    } else if (!jr) {
        err = "服务器没有返回内容";
        ok = false;
    } else {
        const char* cs = env->GetStringUTFChars(jr, nullptr);
        out = cs ? cs : "";
        if (cs) env->ReleaseStringUTFChars(jr, cs);
    }
    if (jr) env->DeleteLocalRef(jr);
    env->DeleteLocalRef(cls);
    return ok;
}

bool androidHttpDownload(const std::string& url, const std::string& dest, std::string& err) {
    JNIEnv* env = androidEnv();
    if (!env) { err = "JNI 环境不可用"; return false; }
    jclass cls = androidFindClass(env, "com/maggot/breakout/UpdateHelper");
    if (!cls) { err = "找不到 UpdateHelper 类"; return false; }
    jmethodID m = env->GetStaticMethodID(cls, "download",
                                         "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)J");
    if (!m) { env->DeleteLocalRef(cls); err = "找不到 download 方法"; return false; }
    jstring ju = env->NewStringUTF(url.c_str());
    jstring jd = env->NewStringUTF(dest.c_str());
    jstring js = env->NewStringUTF("");  // 下载阶段不校验，随后在 C++ 侧统一校验
    jlong got = env->CallStaticLongMethod(cls, m, ju, jd, js);
    env->DeleteLocalRef(ju);
    env->DeleteLocalRef(jd);
    env->DeleteLocalRef(js);
    bool ok = true;
    if (env->ExceptionCheck()) { env->ExceptionClear(); err = "下载失败（Android）"; ok = false; }
    else if (got < 0) { err = "下载失败"; ok = false; }
    env->DeleteLocalRef(cls);
    return ok;
}

// 返回空串表示成功，否则是给玩家看的原因。
std::string androidInstallApk(const std::string& path) {
    JNIEnv* env = androidEnv();
    if (!env) return "JNI 环境不可用";
    jclass cls = androidFindClass(env, "com/maggot/breakout/UpdateHelper");
    if (!cls) return "找不到 UpdateHelper 类";
    jmethodID m = env->GetStaticMethodID(cls, "installApk", "(Ljava/lang/String;)Ljava/lang/String;");
    if (!m) { env->DeleteLocalRef(cls); return "找不到 installApk 方法"; }
    jstring jp = env->NewStringUTF(path.c_str());
    jstring jr = (jstring)env->CallStaticObjectMethod(cls, m, jp);
    env->DeleteLocalRef(jp);
    std::string err;
    if (env->ExceptionCheck()) { env->ExceptionClear(); err = "打开安装程序失败"; }
    else if (jr) {
        const char* cs = env->GetStringUTFChars(jr, nullptr);
        err = cs ? cs : "";
        if (cs) env->ReleaseStringUTFChars(jr, cs);
    }
    if (jr) env->DeleteLocalRef(jr);
    env->DeleteLocalRef(cls);
    return err;
}
#else
std::string curlBase() {
    std::string c = "curl -sS -L --connect-timeout 15";
    c += " -H \"Accept: application/vnd.github+json\"";
    c += " -H \"User-Agent: MaggotBreakout-Updater\"";
    return c;
}

bool desktopHttpGet(const std::string& url, const std::string& tmpPath,
                    std::string& out, std::string& err) {
    std::string code;
    std::string cmd = curlBase() + " --max-time 40 -o " + quoteArg(tmpPath) +
                      " -w \"%{http_code}\" " + quoteArg(url);
    int rc = runCapture(cmd, &code);
    if (rc == 127) { err = "系统里没有 curl"; return false; }
    if (rc != 0) { err = oneLine(code); if (err.empty()) err = "网络请求失败"; return false; }
    std::string http = trimStr(code);
    if (http != "200") {
        std::ifstream ef(tmpPath, std::ios::binary);
        std::string body((std::istreambuf_iterator<char>(ef)), std::istreambuf_iterator<char>());
        std::string detail;
        jsonStr(body, 0, "message", detail);
        err = "GitHub 返回 HTTP " + http;
        if (!detail.empty()) err += "：" + oneLine(detail, 60);
        else if (http == "403") err += "（可能触发了访问频率限制）";
        return false;
    }
    std::ifstream f(tmpPath, std::ios::binary);
    if (!f) { err = "读取响应失败"; return false; }
    out.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return !out.empty();
}

bool desktopHttpDownload(const std::string& url, const std::string& dest, std::string& err) {
    std::string code;
    std::string cmd = curlBase() + " --max-time 1800 -o " + quoteArg(dest) +
                      " -w \"%{http_code}\" " + quoteArg(url);
    int rc = runCapture(cmd, &code);
    if (rc == 127) { err = "系统里没有 curl"; return false; }
    if (rc != 0) { err = oneLine(code); if (err.empty()) err = "下载失败"; return false; }
    std::string http = trimStr(code);
    if (http != "200") { err = "下载失败，HTTP " + http; return false; }
    return fileExists(dest);
}

#endif // desktop

#ifndef __ANDROID__
bool unzipTo(const std::string& zip, const std::string& dir, std::string& err) {
    std::error_code ec;
    fs::create_directories(dir, ec);
#ifdef _WIN32
    std::string cmd = "powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass "
                      "-Command \"Expand-Archive -LiteralPath " +
                      quoteArg(zip) + " -DestinationPath " + quoteArg(dir) + " -Force\"";
#else
    std::string cmd = "unzip -o -q " + quoteArg(zip) + " -d " + quoteArg(dir);
#endif
    std::string out;
    int rc = runCapture(cmd, &out);
    if (rc != 0) { err = oneLine(out); if (err.empty()) err = "解压失败"; return false; }
    return true;
}
#endif // !__ANDROID__

} // namespace

// ===========================================================================
// Updater
// ===========================================================================

void Updater::init(const std::string& workDir, const std::string& installDir) {
    workDir_ = workDir;
    installDir_ = installDir;
    std::error_code ec;
    fs::create_directories(workDir_, ec);
}

bool Updater::busy() {
    if (worker_.joinable() && !busy_.load()) worker_.join();
    return busy_.load();
}

UpdateStatus Updater::status() {
    if (worker_.joinable() && !busy_.load()) worker_.join();
    std::lock_guard<std::mutex> lk(sh_->mtx);
    UpdateStatus s = sh_->st;
    if (s.state == UpdateState::DOWNLOADING && !s.filePath.empty() && s.asset.size > 0) {
        std::error_code ec;
        auto sz = fs::file_size(s.filePath, ec);
        if (!ec) s.progress = std::clamp((float)((double)sz / (double)s.asset.size), 0.f, .999f);
    }
    return s;
}

bool Updater::takeApplyRequest() { return applyRequested_.exchange(false); }

void Updater::setState(UpdateState s, const std::string& msg) {
    std::lock_guard<std::mutex> lk(sh_->mtx);
    sh_->st.state = s;
    sh_->st.message = msg;
    if (s != UpdateState::DOWNLOADING) sh_->st.progress = (s == UpdateState::READY) ? 1.f : 0.f;
}

void Updater::setProgress(float p) {
    std::lock_guard<std::mutex> lk(sh_->mtx);
    sh_->st.progress = std::clamp(p, 0.f, 1.f);
}

void Updater::startCheck() {
    if (busy_.exchange(true)) return;
    if (worker_.joinable()) worker_.join();
    sh_->cancel = false;
    {
        std::lock_guard<std::mutex> lk(sh_->mtx);
        sh_->st = UpdateStatus{};
        sh_->st.state = UpdateState::CHECKING;
        sh_->st.message = "正在检查更新…";
    }
    worker_ = std::thread([this] {
        runCheck();
        busy_ = false;
    });
}

void Updater::startDownload() {
    {
        std::lock_guard<std::mutex> lk(sh_->mtx);
        if (sh_->st.state != UpdateState::AVAILABLE) return;
    }
    if (busy_.exchange(true)) return;
    if (worker_.joinable()) worker_.join();
    sh_->cancel = false;
    worker_ = std::thread([this] {
        runDownload();
        busy_ = false;
    });
}

void Updater::runCheck() {
    std::string body, err;
#ifdef __ANDROID__
    bool ok = androidHttpGet(kGitHubLatestUrl, body, err);
#else
    bool ok = desktopHttpGet(kGitHubLatestUrl, pathJoin(workDir_, "release.json"), body, err);
#endif
    if (sh_->cancel) return;
    if (!ok) { setState(UpdateState::FAILED, err); return; }

    std::string tag;
    if (!jsonStr(body, 0, "tag_name", tag) || tag.empty()) {
        setState(UpdateState::FAILED, "没能解析 GitHub 的返回内容");
        return;
    }

    UpdateAsset picked;
    {
        size_t arr = body.find("\"assets\"");
        if (arr != std::string::npos) {
            size_t i = body.find('[', arr);
            if (i != std::string::npos) {
                ++i;
                while (i < body.size()) {
                    while (i < body.size() &&
                           ((unsigned char)body[i] <= ' ' || body[i] == ',')) ++i;
                    if (i >= body.size() || body[i] == ']') break;
                    if (body[i] != '{') break;
                    size_t start = i;
                    int depth = 0;
                    bool inStr = false;
                    for (; i < body.size(); ++i) {
                        char c = body[i];
                        if (inStr) {
                            if (c == '\\') ++i;
                            else if (c == '"') inStr = false;
                        } else if (c == '"') inStr = true;
                        else if (c == '{') ++depth;
                        else if (c == '}') {
                            if (--depth == 0) { ++i; break; }
                        }
                    }
                    std::string obj = body.substr(start, i - start);
                    std::string name;
                    if (!jsonStr(obj, 0, "name", name)) continue;
                    if (!assetMatchesPlatform(name)) continue;
                    picked.name = name;
                    jsonStr(obj, 0, "browser_download_url", picked.url);
                    jsonStr(obj, 0, "digest", picked.digest);
                    i64 sz = 0;
                    if (jsonInt(obj, 0, "size", sz)) picked.size = sz;
                    if (!picked.url.empty()) break;
                    picked = UpdateAsset{};
                }
            }
        }
    }
    if (picked.url.empty()) {
        // 没有平台资源时退回约定好的直链，至少能下载。
        setState(UpdateState::FAILED, "这个版本没有当前平台的安装包");
        return;
    }

    std::string latest = normalizeVersion(tag);
    int cmp = compareVersion(latest, kGameVersion);
    {
        std::lock_guard<std::mutex> lk(sh_->mtx);
        sh_->st.latestTag = tag;
        sh_->st.latestVersion = latest;
        sh_->st.asset = picked;
    }
    checkedOnce_ = true;
    if (cmp <= 0) {
        setState(UpdateState::UP_TO_DATE,
                 "已是最新版本 " + std::string(kGameVersion));
    } else {
        setState(UpdateState::AVAILABLE, "发现新版本 " + tag);
    }
}

void Updater::runDownload() {
    UpdateAsset asset;
    {
        std::lock_guard<std::mutex> lk(sh_->mtx);
        asset = sh_->st.asset;
    }
    std::string file = pathJoin(workDir_, asset.name.empty() ? "update.pkg" : asset.name);
    std::error_code ec;
    fs::remove(file, ec);

    {
        std::lock_guard<std::mutex> lk(sh_->mtx);
        sh_->st.filePath = file;
        sh_->st.progress = 0.f;
        sh_->st.state = UpdateState::DOWNLOADING;
        sh_->st.message = "正在下载 " + asset.name;
    }

    std::string err;
#ifdef __ANDROID__
    bool ok = androidHttpDownload(asset.url, file, err);
#else
    bool ok = desktopHttpDownload(asset.url, file, err);
#endif
    if (sh_->cancel) return;
    if (!ok) {
        fs::remove(file, ec);
        setState(UpdateState::FAILED, err.empty() ? "下载失败" : err);
        return;
    }

    setState(UpdateState::VERIFYING, "正在校验文件…");
    if (!asset.digest.empty()) {
        std::string want = asset.digest;
        size_t colon = want.find(':');
        if (colon != std::string::npos) want = want.substr(colon + 1);
        std::string got = sha256File(file);
        if (sh_->cancel) return;
        if (got.empty()) {
            fs::remove(file, ec);
            setState(UpdateState::FAILED, "读取下载文件失败");
            return;
        }
        // 大小写不敏感比较
        bool same = got.size() == want.size();
        for (size_t i = 0; same && i < got.size(); ++i)
            same = std::tolower((unsigned char)got[i]) == std::tolower((unsigned char)want[i]);
        if (!same) {
            fs::remove(file, ec);
            setState(UpdateState::FAILED, "校验失败：下载文件与发布包不一致");
            return;
        }
    }

#if !defined(__ANDROID__)
    // 桌面端：解压到工作目录，记下真正的负载目录。
    std::string exDir = pathJoin(workDir_, "extracted");
    fs::remove_all(exDir, ec);
    if (!unzipTo(file, exDir, err)) {
        setState(UpdateState::FAILED, "解压失败：" + err);
        return;
    }
    if (sh_->cancel) return;
    {
        std::lock_guard<std::mutex> lk(sh_->mtx);
        sh_->st.filePath = unwrapSingleDir(exDir);
    }
#endif

    setState(UpdateState::READY, "下载完成，可以安装");
}

bool Updater::startApply() {
    std::string payload;
    {
        std::lock_guard<std::mutex> lk(sh_->mtx);
        if (sh_->st.state != UpdateState::READY) return false;
        payload = sh_->st.filePath;
    }
    if (payload.empty()) return false;

#ifdef __ANDROID__
    std::string err = androidInstallApk(payload);
    if (!err.empty()) {
        setState(UpdateState::FAILED, err);
        return false;
    }
    setState(UpdateState::READY, "已打开系统安装程序，按提示完成安装");
    return true;
#else
    std::string script = pathJoin(workDir_, "apply-update");
#  ifdef _WIN32
    script += ".ps1";
    std::ofstream f(script, std::ios::trunc);
    if (!f) { setState(UpdateState::FAILED, "无法写入更新脚本"); return false; }
    auto psq = [](const std::string& s) {
        std::string out = "'";
        for (char c : s) { if (c == '\'') out += "''"; else out += c; }
        out += "'";
        return out;
    };
    unsigned long pid = (unsigned long)GetCurrentProcessId();
    f << "$ErrorActionPreference = 'Stop'\n";
    f << "$target = " << pid << "\n";
    f << "while (Get-Process -Id $target -ErrorAction SilentlyContinue) { Start-Sleep -Milliseconds 300 }\n";
    f << "Start-Sleep -Milliseconds 500\n";
    f << "Copy-Item -Path " << psq(payload + "\\*") << " -Destination " << psq(installDir_)
      << " -Recurse -Force\n";
    f << "Start-Process -FilePath " << psq(pathJoin(installDir_, "maggot.exe"))
      << " -WorkingDirectory " << psq(installDir_) << "\n";
    f.close();
    if (!f) { setState(UpdateState::FAILED, "无法写入更新脚本"); return false; }
    std::string cmd = "powershell.exe -NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File \"" +
                      script + "\"";
#  else
    script += ".sh";
    std::ofstream f(script, std::ios::trunc);
    if (!f) { setState(UpdateState::FAILED, "无法写入更新脚本"); return false; }
    long pid = (long)getpid();
    f << "#!/bin/sh\n";
    f << "pid=" << pid << "\n";
    f << "while kill -0 \"$pid\" 2>/dev/null; do sleep 0.2; done\n";
    f << "sleep 0.3\n";
    f << "cd " << quoteArg(payload) << " || exit 1\n";
    f << "cp -a . " << quoteArg(installDir_ + "/") << " || exit 1\n";
    f << "cd " << quoteArg(installDir_) << " || exit 1\n";
    f << "exec ./maggot\n";
    f.close();
    if (!f) { setState(UpdateState::FAILED, "无法写入更新脚本"); return false; }
    std::string cmd = "/bin/sh " + quoteArg(script);
#  endif
    if (!spawnDetached(cmd)) {
        setState(UpdateState::FAILED, "无法启动更新程序");
        return false;
    }
    setState(UpdateState::READY, "正在重启并安装…");
    applyRequested_ = true;
    return true;
#endif
}

void Updater::shutdown() {
    sh_->cancel = true;
    if (worker_.joinable()) {
        if (busy_.load()) worker_.detach();
        else worker_.join();
    }
}
