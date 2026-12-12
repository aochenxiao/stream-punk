// Copyright (c) 2026 aochenxiao
// SPDX-License-Identifier: MIT

/*
    T-40/T-41 Web GUI —— HTTP 入口

    只监听 127.0.0.1；只读端点由 api.cpp 提供，写端点由 write_api.cpp 提供
    （JSON → argv → run_cli，与 CLI 同一套保护/锁/审批/签署语义）。

        sp-type-gui [--port 18081] [--root <项目根>]
      默认 root = 当前目录，端口 18081。

    启动时生成 16 位十六进制随机 token，嵌入页面 window.SP_TOKEN；
    所有 /api/write/* 请求都必须带 X-SP-Token，且 Origin（若有）必须是
    http://127.0.0.1:<port>。

    请求日志写 stderr（方法/路径/状态），不打印 token。
*/

#include "http_server.hpp"
#include "sp_type_gui/api.hpp"
#include "sp_type_gui/write_api.hpp"

#include "sp_type/core.hpp"
#include "sp_type/cli.hpp"   // run_cli：新建方案直接复用 CLI 的 init 实现
#include "stream-punk/StreamPunkJson.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <optional>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <process.h>
// windows.h 必须在 http_server.hpp（winsock2.h）之后引入，否则会拉进 winsock.h 冲突。
#include <windows.h>
#include <objbase.h>
#include <shobjidl.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;
using sp_type_gui::GuiReply;

namespace {

struct Config {
    int      port    = 18081;
    fs::path root    = fs::current_path();
    fs::path gen_exe;   // sp-gen.exe（跨语言生成用；空=自动探测程序同目录）
};

Config parse_config(int argc, char** argv) {
    Config cfg;
    for (int i = 1; i < argc; ++i) {
        std::string const a = argv[i];
        if (a == "--port" && i + 1 < argc) {
            cfg.port = std::atoi(argv[++i]);
        } else if (a == "--root" && i + 1 < argc) {
            cfg.root = argv[++i];
        } else if (a == "--gen-exe" && i + 1 < argc) {
            cfg.gen_exe = argv[++i];
        } else if (a == "--help" || a == "-h") {
            std::cout << "用法: sp-type-gui [--port 18081] [--root <项目根>] [--gen-exe <sp-gen.exe>]\n";
            std::exit(0);
        } else {
            throw std::invalid_argument("未知参数: " + a);
        }
    }
    if (cfg.port <= 0 || cfg.port > 65535) {
        throw std::invalid_argument("端口超出范围: " + std::to_string(cfg.port));
    }
    return cfg;
}

// 16 位十六进制：random_device + 时间 + pid。
std::string make_token() {
    std::random_device rd;
    auto const now = std::chrono::steady_clock::now().time_since_epoch().count();
#ifdef _WIN32
    std::uint64_t const pid = static_cast<std::uint64_t>(::_getpid());
#else
    std::uint64_t const pid = static_cast<std::uint64_t>(::getpid());
#endif
    std::uint64_t h = static_cast<std::uint64_t>(rd());
    h ^= static_cast<std::uint64_t>(now) << 17;
    h ^= pid << 3;
    h *= 1099511628211ULL;

    std::ostringstream ss;
    ss << std::hex << std::setw(16) << std::setfill('0') << h;
    return ss.str();
}

std::string inject_token(std::string page, std::string const& token) {
    static std::string const placeholder = "__SP_TOKEN__";
    std::size_t const        pos         = page.find(placeholder);
    if (pos != std::string::npos) page.replace(pos, placeholder.size(), token);
    return page;
}

std::string path_of(std::string const& target) { return target.substr(0, target.find('?')); }

// ---------- 原生「选择文件夹 / 选择文件」对话框（Windows） ----------
// 浏览器的 File / FileSystemHandle 都拿不到绝对路径（安全模型），
// 所以「点一下选目录」只能由本机后端进程弹系统对话框实现。
#ifdef _WIN32
// 本机定义 GUID，避免为 libuuid 增加链接依赖。
CLSID const kClsidFileOpenDialog = {
    0xDC1C5A9C, 0xE88A, 0x4DDE, {0xA5, 0xA1, 0x60, 0xF8, 0x2A, 0x20, 0xAE, 0xF7}};
IID const kIidIFileOpenDialog = {
    0xD57C7288, 0xD4AD, 0x4768, {0xBE, 0x02, 0x9D, 0x96, 0x95, 0x32, 0xD9, 0x60}};

enum class PickState { Picked, Cancelled, Failed };

// 把某个窗口强行提到最前。
// 系统有「前台锁」：本进程没收到用户输入时 SetForegroundWindow 会被忽略，
// 于是把本线程 attach 到当前前台线程，借用它的前台权限后再提窗口；
// 同时临时置顶（HWND_TOPMOST），保证它一定压在浏览器/其它窗口之上。
void force_foreground(HWND hwnd) {
    if (hwnd == nullptr) return;
    ::SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);

    DWORD const fg_thread = ::GetWindowThreadProcessId(::GetForegroundWindow(), nullptr);
    DWORD const my_thread = ::GetCurrentThreadId();
    bool        attached  = false;
    if (fg_thread != 0 && fg_thread != my_thread) {
        attached = ::AttachThreadInput(my_thread, fg_thread, TRUE) != 0;
    }
    ::ShowWindow(hwnd, SW_SHOW);
    ::BringWindowToTop(hwnd);
    ::SetForegroundWindow(hwnd);
    ::SetActiveWindow(hwnd);
    if (attached) ::AttachThreadInput(my_thread, fg_thread, FALSE);
}

// Show() 是模态且阻塞调用线程的，所以用一个短命线程按标题轮询找到对话框再提前台。
// 找不到就自己退出，不影响主流程。
void kick_foreground(std::wstring const& title) {
    std::thread([title]() {
        for (int i = 0; i < 120; ++i) {   // 最多约 6s
            HWND const h = ::FindWindowW(nullptr, title.c_str());
            if (h != nullptr) {
                force_foreground(h);
                return;
            }
            ::Sleep(50);
        }
    }).detach();
}

PickState pick_with_dialog(bool folder_mode, fs::path& out, std::string& err) {
    HRESULT const hr_init =
        ::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    // RPC_E_CHANGED_MODE：本线程已用别的模型初始化过，仍可继续用 COM。
    bool const uninit = SUCCEEDED(hr_init);

    IFileOpenDialog* dlg = nullptr;
    HRESULT const    hr  = ::CoCreateInstance(kClsidFileOpenDialog, nullptr,
                                             CLSCTX_INPROC_SERVER, kIidIFileOpenDialog,
                                             reinterpret_cast<void**>(&dlg));
    if (FAILED(hr) || dlg == nullptr) {
        if (uninit) ::CoUninitialize();
        err = "无法创建系统选择对话框（HRESULT=" + std::to_string(static_cast<long>(hr)) + "）";
        return PickState::Failed;
    }

    FILEOPENDIALOGOPTIONS opts = 0;
    dlg->GetOptions(&opts);
    opts |= FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_NOCHANGEDIR;
    if (folder_mode) {
        opts |= FOS_PICKFOLDERS;
    } else {
        opts |= FOS_FILEMUSTEXIST;
    }
    dlg->SetOptions(opts);
    std::wstring title;
    if (folder_mode) {
        title = L"选择方案目录（其下需有 registry/）";
        dlg->SetTitle(title.c_str());
    } else {
        // 方案入口只认专属后缀 .sptype（内容仍是 JSON）；留一个「所有文件」逃生门，
        // 方便选老方案的 registry/*.json。
        COMDLG_FILTERSPEC const filters[] = {
            {L"方案文件 (*.sptype)", L"*.sptype"},
            {L"所有文件", L"*.*"},
        };
        dlg->SetFileTypes(2, filters);
        dlg->SetFileTypeIndex(1);
        dlg->SetDefaultExtension(L"sptype");
        title = L"选择方案文件（*.sptype）";
        dlg->SetTitle(title.c_str());
    }

    // 不传 owner：跨进程 owner 会让模态消息循环与激活状态互相拖累（实测出现延迟弹窗/
    // 自己消失）。改成 Show(nullptr) + 后台线程置顶并提前台，效果更稳。
    kick_foreground(title);

    HRESULT const hr_show = dlg->Show(nullptr);
    if (hr_show == HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
        dlg->Release();
        if (uninit) ::CoUninitialize();
        return PickState::Cancelled;
    }
    if (FAILED(hr_show)) {
        dlg->Release();
        if (uninit) ::CoUninitialize();
        err = "选择对话框异常结束（HRESULT=" + std::to_string(static_cast<long>(hr_show)) + "）";
        return PickState::Failed;
    }

    IShellItem* item  = nullptr;
    PickState   state = PickState::Failed;
    if (SUCCEEDED(dlg->GetResult(&item)) && item != nullptr) {
        PWSTR psz = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &psz)) && psz != nullptr) {
            out  = fs::path(psz);
            state = PickState::Picked;
            ::CoTaskMemFree(psz);
        } else {
            err = "无法取得所选路径";
        }
        item->Release();
    } else {
        err = "未取得选择结果";
    }

    dlg->Release();
    if (uninit) ::CoUninitialize();
    return state;
}
#endif

// 从「选中的路径」向上找最近的含 registry/ 的目录 —— 选文件时也能落到方案根。
fs::path ascend_to_workspace(fs::path picked) {
    std::error_code ec;
    fs::path        probe = picked;
    if (!fs::is_directory(probe, ec)) probe = probe.parent_path();
    for (;;) {
        if (probe.empty()) return {};
        if (fs::is_directory(probe / "registry", ec)) return probe;
        fs::path const up = probe.parent_path();
        if (up == probe || up.empty()) return {};
        probe = up;
    }
}

// 校验并规范化一个候选方案根（供 switch / browse 共用）。
bool is_workspace_root(fs::path const& p) {
    std::error_code ec;
    return !p.empty() && fs::is_directory(p, ec) && fs::is_directory(p / "registry", ec);
}

// 方案标记文件后缀：内容仍是 JSON 文本，但用专属后缀，和 registry/ 里的数据文件
// （types/*.json、config.json…）区分开，避免在文件对话框里误选。
// 约定：每个方案根目录下有一个与目录同名的标记文件 <dirname>.sptype。
constexpr char const* kSchemeExt = ".sptype";

fs::path scheme_marker_of(fs::path const& root) {
    std::string const name = root.filename().string();
    if (name.empty()) return root / ("scheme" + std::string(kSchemeExt));
    return root / (name + kSchemeExt);
}

std::string iso_now_utc() {
    std::time_t const t = std::time(nullptr);
    std::tm           tm{};
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    char buf[32] = {0};
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

// 写方案标记文件（内容 JSON，后缀 .sptype）。失败不致命：只是少了「选文件进方案」的入口。
bool write_marker_file(fs::path const& marker, std::string const& name, std::string& err) {
    std::ofstream f(marker, std::ios::binary | std::ios::trunc);
    if (!f) {
        err = "无法写入方案标记文件: " + marker.generic_string();
        return false;
    }
    sp::JsonVal o;
    o["kind"]          = "streampunk-scheme";
    o["name"]          = name;
    o["registry"]      = "registry";
    o["schemaVersion"] = static_cast<std::uint64_t>(sp_type::kSchemaVersion);
    o["createdAt"]     = iso_now_utc();
    o["generator"]     = "sp-type-gui";
    f << o.dump(2) << "\n";
    return true;
}

bool write_scheme_marker(fs::path const& root, std::string& err) {
    return write_marker_file(scheme_marker_of(root), root.filename().string(), err);
}



// 方案切换/卸载：验证 token 与 Origin 后，把 current_root 改到 body.root。
// body.root 为空字符串 = 卸载（清空 current_root）。
GuiReply handle_workspace_switch(sp_type_gui::http::Request const& req,
                                 std::string const& token,
                                 std::string const& allowed_origin,
                                 fs::path& current_root,
                                 std::function<void()> const& rebuild) {
    auto const jerr = [](int code, std::string const& msg) {
        sp::JsonVal o;
        o["ok"]      = false;
        o["code"]    = msg;
        o["message"] = msg;
        return GuiReply{code, "application/json; charset=utf-8", o.dump()};
    };

    if (req.header("x-sp-token") != token) return jerr(403, "Forbidden");
    std::string const org = req.header("origin");
    if (!org.empty() && org != allowed_origin) return jerr(403, "Forbidden");

    sp::JsonVal body;
    try {
        body = sp::JsonVal::parse(req.body);
    } catch (std::exception const&) {
        return jerr(400, "InvalidArgument");
    }
    std::string new_root;
    if (body.type == sp::JsonVal::Object && body.has_key("root")) {
        if (body["root"].type == sp::JsonVal::String) new_root = body["root"].strVal;
    }

    if (new_root.empty()) {
        current_root.clear();   // 卸载
    } else {
        fs::path          p(new_root);
        std::error_code   ec;
        fs::path const    abs = fs::absolute(p, ec).lexically_normal();
        if (!ec && !abs.empty()) p = abs;
        if (!is_workspace_root(p)) {
            return jerr(404, "目标目录不含 registry/，不是有效方案: " + p.generic_string());
        }
        // 老方案没有 .sptype 标记文件：切进来时补一个，保证「选文件进方案」始终可用。
        std::string marker_err;
        if (!fs::exists(scheme_marker_of(p), ec)) write_scheme_marker(p, marker_err);
        current_root = p;
    }
    rebuild();

    sp::JsonVal o;
    o["ok"]      = true;
    o["current"] = current_root.generic_string();
    return GuiReply{200, "application/json; charset=utf-8", o.dump()};
}

// 弹出系统「选择文件夹 / 选择文件」对话框，返回**方案根**（选文件会自动上溯）。
// 只做选择与校验，不切换；由前端确认后自行调 workspace/switch。
// 注意：HTTP 层是单线程串行，对话框打开期间其它请求会被阻塞（本地单人使用场景可接受）。
GuiReply handle_workspace_browse(sp_type_gui::http::Request const& req,
                                 std::string const& token,
                                 std::string const& allowed_origin) {
    auto const jerr = [](int code, std::string const& msg) {
        sp::JsonVal o;
        o["ok"]      = false;
        o["code"]    = msg;
        o["message"] = msg;
        return GuiReply{code, "application/json; charset=utf-8", o.dump()};
    };

    if (req.header("x-sp-token") != token) return jerr(403, "Forbidden");
    std::string const org = req.header("origin");
    if (!org.empty() && org != allowed_origin) return jerr(403, "Forbidden");

    bool folder_mode = true;
    bool raw_only   = false;
    try {
        sp::JsonVal const body = sp::JsonVal::parse(req.body);
        if (body.type == sp::JsonVal::Object && body.has_key("mode") &&
            body["mode"].type == sp::JsonVal::String) {
            folder_mode = body["mode"].strVal != "file";
        }
        // raw=true：只返回用户选中的原始路径，不向上找方案根（用于「输出目录」这类任意文件夹）
        if (body.type == sp::JsonVal::Object && body.has_key("raw") &&
            body["raw"].type == sp::JsonVal::Bool && body["raw"].bVal) {
            raw_only = true;
        }
    } catch (std::exception const&) {
        /* body 可为空，默认按文件夹模式 */
    }

    sp::JsonVal o;
    fs::path    picked;
#ifdef _WIN32
    std::string err;
    switch (pick_with_dialog(folder_mode, picked, err)) {
        case PickState::Cancelled:
            o["ok"]        = true;
            o["cancelled"] = true;
            o["current"]   = "";
            return GuiReply{200, "application/json; charset=utf-8", o.dump()};
        case PickState::Failed:
            return jerr(500, err.empty() ? "选择失败" : err);
        case PickState::Picked:
            break;
    }
#else
    (void)folder_mode;
    (void)picked;
    return jerr(501, "当前平台不支持系统文件对话框，请手输路径");
#endif

    // raw 模式：直接回传选中的路径（不做方案根推断）
    if (raw_only) {
        sp::JsonVal o2;
        o2["ok"]        = true;
        o2["cancelled"] = false;
        o2["picked"]    = picked.generic_string();
        o2["name"]      = picked.filename().string();
        return GuiReply{200, "application/json; charset=utf-8", o2.dump()};
    }

    fs::path const root = ascend_to_workspace(picked);
    if (root.empty()) {
        return jerr(404, "从所选路径向上未找到含 registry/ 的方案目录: " + picked.generic_string());
    }

    o["ok"]      = true;
    o["cancelled"] = false;
    o["current"] = root.generic_string();
    o["name"]    = root.filename().string();
    o["picked"]  = picked.generic_string();
    return GuiReply{200, "application/json; charset=utf-8", o.dump()};
}

// 新建方案：在 body.root 指定的（不存在或空的）目录里跑 `init`（与 CLI 同一套实现），
// 成功后自动切换过去。body.name 只是提示，root 才是真源。
GuiReply handle_workspace_create(sp_type_gui::http::Request const& req,
                                 std::string const& token,
                                 std::string const& allowed_origin,
                                 fs::path& current_root,
                                 std::function<void()> const& rebuild) {
    auto const jerr = [](int code, std::string const& msg) {
        sp::JsonVal o;
        o["ok"]      = false;
        o["code"]    = msg;
        o["message"] = msg;
        return GuiReply{code, "application/json; charset=utf-8", o.dump()};
    };

    if (req.header("x-sp-token") != token) return jerr(403, "Forbidden");
    std::string const org = req.header("origin");
    if (!org.empty() && org != allowed_origin) return jerr(403, "Forbidden");

    sp::JsonVal body;
    try {
        body = sp::JsonVal::parse(req.body);
    } catch (std::exception const&) {
        return jerr(400, "InvalidArgument");
    }
    std::string input;
    if (body.type == sp::JsonVal::Object && body.has_key("file") &&
        body["file"].type == sp::JsonVal::String) {
        input = body["file"].strVal;      // 推荐入口：具体到文件（xxx.sptype）
    } else if (body.type == sp::JsonVal::Object && body.has_key("root") &&
               body["root"].type == sp::JsonVal::String) {
        input = body["root"].strVal;      // 兼容：给目录也行，标记文件按目录名生成
    }
    if (input.empty()) return jerr(400, "缺少参数 file（新方案的目录或名称）");

    // 只填名字（不含任何分隔符/盘符）时，默认落在当前方案的同级目录，
    // 而不是服务进程的工作目录（否则会建到 exe 旁边）。
    std::string in = input;
    if (in.find('/') == std::string::npos && in.find('\\') == std::string::npos &&
        !(in.size() >= 2 && in[1] == ':')) {
        fs::path const base = current_root.empty() ? fs::current_path() : current_root.parent_path();
        in                 = (base / in).generic_string();
    }

    std::error_code ec;
    fs::path        picked = fs::absolute(fs::path(in), ec).lexically_normal();
    if (ec) return jerr(400, "路径无效: " + input);

    // 具体到文件：带 kSchemeExt 后缀 → 父目录是方案根；否则当作目录，标记文件用 <dirname>.sptype
    fs::path root;
    bool     marker_named_by_user = false;
    std::string ext = picked.extension().string();
    for (char& c : ext) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    if (ext == kSchemeExt) {
        root                   = picked.parent_path();
        marker_named_by_user   = true;
    } else {
        root = picked;
    }
    if (root.empty()) return jerr(400, "无法从路径推断方案目录: " + input);
    fs::path const marker = marker_named_by_user ? picked : scheme_marker_of(root);

    // 已存在的目录只允许「空目录」或「已有方案」两种；已有方案则直接切过去。
    if (fs::exists(root, ec)) {
        if (is_workspace_root(root)) {
            current_root = root;
            rebuild();
            sp::JsonVal o;
            o["ok"]      = true;
            o["existed"] = true;
            o["current"] = current_root.generic_string();
            o["marker"]  = marker.generic_string();
            return GuiReply{200, "application/json; charset=utf-8", o.dump()};
        }
        if (!fs::is_directory(root, ec)) return jerr(400, "目标已存在且不是目录: " + root.generic_string());
        if (!fs::is_empty(root, ec)) {
            return jerr(409, "目标目录非空且不含 registry/，拒绝初始化: " + root.generic_string());
        }
    } else if (!fs::create_directories(root, ec) || ec) {
        return jerr(500, "创建目录失败: " + root.generic_string() + " (" + ec.message() + ")");
    }

    // 与 CLI 完全同源：进程内跑 `init`（建 registry/versions、generated、config.json）
    std::ostringstream out;
    std::ostringstream err;
    std::vector<std::string> const args{"init"};
    int const rc = sp_type::run_cli(args, root, out, err);
    if (rc != 0) {
        return jerr(500, "初始化失败: " + (err.str().empty() ? out.str() : err.str()));
    }

    // 写方案标记文件：<dirname>.sptype 始终写一份；用户另指定了文件名就再写一份
    std::string marker_err;
    write_scheme_marker(root, marker_err);
    if (marker != scheme_marker_of(root)) {
        write_marker_file(marker, root.filename().string(), marker_err);
    }

    current_root = root;
    rebuild();

    sp::JsonVal o;
    o["ok"]      = true;
    o["existed"] = false;
    o["current"] = current_root.generic_string();
    o["marker"]  = marker.generic_string();
    o["log"]     = out.str();
    if (!marker_err.empty()) o["warning"] = marker_err;
    return GuiReply{200, "application/json; charset=utf-8", o.dump()};
}

// ---------- 跨语言生成 ----------
// 语言 → sp-gen 目标/输出文件名。sp-gen 的原生目标只有 ts/py/java，其余走 *-meta 变体，
// JS 走 spoi-js。真正的产物格式由 sp-gen 决定，这里只负责调度与落盘位置。
struct GenLang {
    char const* key;      // 前端按钮标识
    char const* target;   // sp-gen -t
    char const* filename; // 输出文件名
};

GenLang const kGenLangs[] = {
    {"TS", "ts", "stream_punk_data.ts"},
    {"JS", "spoi-js", "stream_punk_data.js"},
    {"Py", "py", "stream_punk_data.py"},
    {"Java", "java", "StreamPunkData.java"},
    {"Go", "go-meta", "stream_punk_data.go"},
    {"Rust", "rust-meta", "stream_punk_data.rs"},
    {"Kotlin", "kotlin-meta", "StreamPunkData.kt"},
};

GenLang const* find_gen_lang(std::string const& key) {
    for (auto const& g : kGenLangs) {
        if (key == g.key) return &g;
    }
    return nullptr;
}

std::string quote_arg(std::string const& s) { return "\"" + s + "\""; }

// 跑子进程并把 stdout+stderr 落到 logfile，返回退出码。
// 不用 system/_popen：cmd 的引号剥离规则会把「以引号开头的命令行」弄坏
// （实测报「文件名、目录名或卷标语法不正确」）。直接 CreateProcess 最稳。
int run_process(fs::path const& exe, std::vector<std::string> const& args,
                fs::path const& logfile, std::string& err) {
#ifdef _WIN32
    SECURITY_ATTRIBUTES sa{};
    sa.nLength        = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE h = ::CreateFileW(logfile.wstring().c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa,
                             CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        err = "无法创建日志文件: " + logfile.generic_string();
        return -1;
    }
    std::wstring cmd = L"\"" + exe.wstring() + L"\"";
    for (auto const& a : args) {
        cmd += L" \"" + fs::path(a).wstring() + L"\"";
    }
    STARTUPINFOW si{};
    si.cb          = sizeof(si);
    si.dwFlags     = STARTF_USESTDHANDLES;
    si.hStdOutput  = h;
    si.hStdError   = h;
    si.hStdInput   = nullptr;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(L'\0');
    BOOL const ok = ::CreateProcessW(nullptr, buf.data(), nullptr, nullptr, TRUE,
                                     CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    ::CloseHandle(h);
    if (!ok) {
        err = "无法启动 " + exe.generic_string();
        return -1;
    }
    ::WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    ::GetExitCodeProcess(pi.hProcess, &code);
    ::CloseHandle(pi.hProcess);
    ::CloseHandle(pi.hThread);
    return static_cast<int>(code);
#else
    (void)exe;
    (void)args;
    (void)logfile;
    err = "当前平台未实现";
    return -1;
#endif
}

bool read_text_file(fs::path const& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

// POST /api/write/gen  body: { langs: ["TS","Py"], outDir?: "generated" , dryRun?: bool }
// 步骤：1) render 刷新 C++ 生成物 2) export-meta 导出元数据 3) 逐语言调 sp-gen 落盘
GuiReply handle_gen(sp_type_gui::http::Request const& req,
                    std::string const& token,
                    std::string const& allowed_origin,
                    fs::path const& root,
                    fs::path const& gen_exe) {
    auto const jerr = [](int code, std::string const& msg) {
        sp::JsonVal o;
        o["ok"]      = false;
        o["code"]    = msg;
        o["message"] = msg;
        return GuiReply{code, "application/json; charset=utf-8", o.dump()};
    };
    if (req.header("x-sp-token") != token) return jerr(403, "Forbidden");
    std::string const org = req.header("origin");
    if (!org.empty() && org != allowed_origin) return jerr(403, "Forbidden");
    if (root.empty()) return jerr(409, "未加载方案");

    std::vector<std::string> langs;
    std::string              out_dir = "generated";
    bool                     dry_run = false;
    try {
        sp::JsonVal const body = sp::JsonVal::parse(req.body);
        if (body.type == sp::JsonVal::Object) {
            if (body.has_key("langs") && body["langs"].type == sp::JsonVal::Array) {
                for (auto const& v : body["langs"].arrVal) {
                    if (v.type == sp::JsonVal::String) langs.push_back(v.strVal);
                }
            }
            if (body.has_key("outDir") && body["outDir"].type == sp::JsonVal::String &&
                !body["outDir"].strVal.empty()) {
                out_dir = body["outDir"].strVal;
            }
            if (body.has_key("dryRun")) dry_run = true;
        }
    } catch (std::exception const&) {
        return jerr(400, "InvalidArgument");
    }
    if (langs.empty()) return jerr(400, "没有选择任何目标语言");

    std::error_code ec;
    fs::path        out_root = fs::path(out_dir);
    if (out_root.is_relative()) out_root = root / out_root;
    out_root = out_root.lexically_normal();

    // 1) C++ 生成物（registry → generated/*.inc），这是当前真正接通的一条
    std::ostringstream r_out, r_err;
    int const render_rc = sp_type::run_cli({"render"}, root, r_out, r_err);

    // 2) 导出元数据（sp-gen 的输入），放在 out_root 下的隐藏文件
    fs::create_directories(out_root, ec);
    fs::path const meta = out_root / ".gen-meta.bin";
    std::ostringstream m_out, m_err;
    int const meta_rc = sp_type::run_cli({"export-meta", "--out", meta.string()}, root, m_out, m_err);

    sp::JsonVal results;
    results.type = sp::JsonVal::Array;

    for (auto const& key : langs) {
        GenLang const* g = find_gen_lang(key);
        sp::JsonVal    item;
        item["lang"] = key;
        if (g == nullptr) {
            item["status"] = "unsupported";
            item["log"]    = "未知语言";
            results.arrVal.push_back(item);
            continue;
        }
        if (meta_rc != 0) {
            item["status"] = "failed";
            item["log"]    = m_err.str().empty() ? m_out.str() : m_err.str();
            results.arrVal.push_back(item);
            continue;
        }
        if (gen_exe.empty() || !fs::exists(gen_exe, ec)) {
            item["status"] = "skipped";
            item["log"]    = "未找到 sp-gen.exe（启动加 --gen-exe，或放到本程序同目录）";
            results.arrVal.push_back(item);
            continue;
        }
        fs::path const lang_dir = out_root / key;
        fs::create_directories(lang_dir, ec);
        fs::path const target_file = lang_dir / g->filename;
        fs::path const log_file    = lang_dir / ".sp-gen.log";
        std::vector<std::string> const gen_args{"-t", g->target, "-m", meta.string(), "-p",
                                                target_file.string()};
        item["target"] = g->target;
        item["path"]   = target_file.generic_string();
        if (dry_run) {
            item["status"] = "preview";
            item["log"]    = quote_arg(gen_exe.string()) + " -t " + g->target + " -m " +
                          quote_arg(meta.string()) + " -p " + quote_arg(target_file.string());
            results.arrVal.push_back(item);
            continue;
        }
        std::string err;
        int const   rc = run_process(gen_exe, gen_args, log_file, err);
        std::string out_text;
        read_text_file(log_file, out_text);
        if (rc == 0 && fs::exists(target_file, ec)) {
            item["status"] = "ok";
        } else {
            item["status"] = "failed";
            std::string log = err.empty() ? out_text : err;
            if (log.size() > 800) log = log.substr(log.size() - 800);
            item["log"] = log.empty() ? ("sp-gen 退出码 " + std::to_string(rc)) : log;
        }
        results.arrVal.push_back(item);
    }

    sp::JsonVal o;
    o["ok"]           = true;
    o["outDir"]       = out_root.generic_string();
    o["renderStatus"] = render_rc == 0 ? "ok" : "failed";
    o["renderLog"]    = render_rc == 0 ? r_out.str() : (r_err.str().empty() ? r_out.str() : r_err.str());
    o["meta"]         = meta.generic_string();
    o["results"]      = results;
    return GuiReply{200, "application/json; charset=utf-8", o.dump()};
}

// 未加载任何方案时的空状态响应。
GuiReply empty_state_reply(std::string const& path, fs::path const& boot_root) {
    if (path == "/api/workspaces") {
        try {
            sp_type::CoreApi tmp(boot_root);
            return sp_type_gui::handle_request(tmp, "GET", path);
        } catch (std::exception const&) {
        }
    }
    if (path == "/api/status") {
        sp::JsonVal o;
        o["ok"]            = true;
        o["root"]          = "";
        o["schemaVersion"] = static_cast<std::uint64_t>(sp_type::kSchemaVersion);
        o["typeCount"]     = 0;
        o["legacyCount"]   = 0;
        sp::JsonVal problems;
        problems.type = sp::JsonVal::Array;
        o["problems"] = problems;
        return GuiReply{200, "application/json; charset=utf-8", o.dump()};
    }
    if (path == "/api/types") {
        sp::JsonVal o;
        o["ok"] = true;
        sp::JsonVal types;
        types.type = sp::JsonVal::Array;
        o["types"] = types;
        return GuiReply{200, "application/json; charset=utf-8", o.dump()};
    }
    if (path == "/api/proposals") {
        sp::JsonVal o;
        o["ok"] = true;
        sp::JsonVal proposals;
        proposals.type = sp::JsonVal::Array;
        o["proposals"] = proposals;
        return GuiReply{200, "application/json; charset=utf-8", o.dump()};
    }
    sp::JsonVal o;
    o["ok"]      = false;
    o["code"]    = "NoWorkspace";
    o["message"] = "未加载任何方案";
    return GuiReply{404, "application/json; charset=utf-8", o.dump()};
}

} // namespace

int main(int argc, char** argv) {
    using namespace sp_type_gui::http;
    try {
        Config cfg = parse_config(argc, argv);

        // 方案根：可热切换（为空 = 未加载任何方案）。
        // CoreApi 只读 config + 解析路径，构造失败（config 损坏）时视为「未加载」。
        fs::path                 current_root = cfg.root;
        std::optional<sp_type::CoreApi> core;
        auto rebuild_core = [&]() {
            core.reset();
            if (current_root.empty()) return;
            try {
                core.emplace(current_root);
            } catch (std::exception const&) {
                core.reset();
            }
        };
        rebuild_core();

        std::string const token          = make_token();
        std::string const allowed_origin = "http://127.0.0.1:" + std::to_string(cfg.port);

        // sp-gen.exe 定位：--gen-exe 优先，否则找本程序同目录
        fs::path gen_exe = cfg.gen_exe;
#ifdef _WIN32
        if (gen_exe.empty()) {
            wchar_t buf[MAX_PATH] = {0};
            if (::GetModuleFileNameW(nullptr, buf, MAX_PATH) != 0) {
                gen_exe = fs::path(buf).parent_path() / "sp-gen.exe";
            }
        }
#endif
        std::cerr << "[sp-type-gui] sp-gen: "
                  << (gen_exe.empty() ? std::string("(未找到，跨语言生成会跳过)")
                                      : gen_exe.string())
                  << "\n";

        if (!init_net()) {
            std::cerr << "[sp-type-gui] 网络初始化失败\n";
            return 1;
        }

        Socket const srv = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (srv == kBadSocket) {
            std::cerr << "[sp-type-gui] socket 创建失败\n";
            cleanup_net();
            return 1;
        }
        set_reuseaddr(srv);

        sockaddr_in addr{};
        addr.sin_family      = AF_INET;
        addr.sin_port        = htons(static_cast<unsigned short>(cfg.port));
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);   // 只监听回环，不对外暴露

        if (::bind(srv, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
            std::cerr << "[sp-type-gui] bind 127.0.0.1:" << cfg.port << " 失败\n";
            close_socket(srv);
            cleanup_net();
            return 1;
        }
        if (::listen(srv, 64) != 0) {
            std::cerr << "[sp-type-gui] listen 失败\n";
            close_socket(srv);
            cleanup_net();
            return 1;
        }

        std::cerr << "[sp-type-gui] 监听 http://127.0.0.1:" << cfg.port
                  << "（可编辑（本地）：只读浏览 + 受控写入，root " << cfg.root.string() << "）\n";

        // 单线程串行处理连接：写操作本身由 run_cli 的写锁保证跨进程安全，
        // 这里串行只是让审计追加与内置 Core 读取不交错。
        for (;;) {
            Socket const c = ::accept(srv, nullptr, nullptr);
            if (c == kBadSocket) continue;

            Request req;
            if (!read_request(c, req)) {
                close_socket(c);
                continue;
            }

            GuiReply reply;
            std::string const path = path_of(req.target);
            if (path == "/api/write/workspace/switch") {
                reply = handle_workspace_switch(req, token, allowed_origin, current_root, rebuild_core);
            } else if (path == "/api/write/workspace/browse") {
                reply = handle_workspace_browse(req, token, allowed_origin);
            } else if (path == "/api/write/workspace/create") {
                reply = handle_workspace_create(req, token, allowed_origin, current_root, rebuild_core);
            } else if (path == "/api/write/gen") {
                reply = handle_gen(req, token, allowed_origin, current_root, gen_exe);
            } else if (path.rfind("/api/write/", 0) == 0) {
                if (current_root.empty()) {
                    reply = empty_state_reply(path, cfg.root);
                } else {
                    sp_type_gui::WriteRequest wreq;
                    wreq.method       = req.method;
                    wreq.path         = path;
                    wreq.content_type = req.header("content-type");
                    wreq.body         = req.body;
                    wreq.token        = req.header("x-sp-token");
                    wreq.origin       = req.header("origin");

                    sp_type_gui::WriteReply const wr =
                        sp_type_gui::handle_write(current_root, wreq, token, allowed_origin);
                    reply = GuiReply{wr.status, "application/json; charset=utf-8", wr.body};
                }
            } else if (core) {
                reply = sp_type_gui::handle_request(*core, req.method, req.target);
                if (path == "/" && reply.status == 200) {
                    reply.body = inject_token(reply.body, token);
                }
            } else {
                reply = empty_state_reply(path, cfg.root);
            }

            Reply const wire{reply.status, reply.content_type, reply.body};
            send_reply(c, wire);
            std::cerr << "[sp-type-gui] " << req.method << ' ' << req.target << " -> "
                      << reply.status << '\n';
            close_socket(c);
        }
    } catch (std::exception const& e) {
        std::cerr << "[sp-type-gui] 启动失败: " << e.what() << "\n";
        cleanup_net();
        return 1;
    }
}
