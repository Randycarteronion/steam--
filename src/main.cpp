// ================================================================
//  HQ_Remap - Steam Remote Play 客机大键盘映射小键盘
//  原理: 拦截 LLKHF_INJECTED (Steam 注入) → 查表 → 阻断 → 注入新键
//  编译:  cl /EHsc /std:c++17 /utf-8 src\main.cpp /FeHQ_Remap.exe User32.lib
// ================================================================

#include <windows.h>
#include <iostream>
#include <map>
#include <string>
#include <algorithm>
#include <cstdio>

// ==================== 全局状态 ====================

HHOOK g_hook = nullptr;
std::map<UINT, UINT> g_keyMap;     // 源VK → 目标VK
bool g_isInjecting = false;        // 防递归

// ==================== 工具函数 ====================

static std::string Trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

static std::string ToLower(std::string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

// ==================== 极简 INI 解析器 ====================

static std::map<std::string, std::map<std::string, std::string>> ParseINI(const std::string& path) {
    std::map<std::string, std::map<std::string, std::string>> ini;
    FILE* fp = nullptr;
    if (fopen_s(&fp, path.c_str(), "r") != 0 || !fp)
        return ini;

    char buf[1024];
    std::string section = "";   // 无 section 的键存这里

    while (fgets(buf, sizeof(buf), fp)) {
        std::string line = Trim(buf);

        // 跳过空行和注释
        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;

        // [section]
        if (line[0] == '[') {
            size_t end = line.find(']');
            if (end != std::string::npos)
                section = ToLower(Trim(line.substr(1, end - 1)));
            continue;
        }

        // key = value
        size_t eq = line.find('=');
        if (eq == std::string::npos)
            continue;

        std::string key = Trim(line.substr(0, eq));
        std::string val = Trim(line.substr(eq + 1));

        // 去掉行内注释  val  # comment
        size_t cp = val.find('#');
        if (cp != std::string::npos) val = Trim(val.substr(0, cp));
        cp = val.find(';');
        if (cp != std::string::npos) val = Trim(val.substr(0, cp));

        ini[section][ToLower(key)] = val;
    }

    fclose(fp);
    return ini;
}

// ==================== 按键名 → 虚拟键码 ====================

UINT StringToVK(const std::string& raw) {
    static std::map<std::string, UINT> vkMap;
    if (vkMap.empty()) {
        // 数字小键盘
        for (int i = 0; i <= 9; i++)
            vkMap["numpad" + std::to_string(i)] = 0x60 + i;
        vkMap["numpadadd"]       = 0x6B;  vkMap["numpadplus"]     = 0x6B;
        vkMap["numpadsubtract"]  = 0x6D;  vkMap["numpadminus"]    = 0x6D;
        vkMap["numpadmultiply"]  = 0x6A;
        vkMap["numpaddivide"]    = 0x6F;
        vkMap["numpaddecimal"]   = 0x6E;  vkMap["numpaddot"]      = 0x6E;
        vkMap["numpadenter"]     = 0x0D;

        // 字母
        for (int i = 0; i < 26; i++) {
            std::string ch(1, 'a' + i);
            vkMap[ch] = 0x41 + i;
        }

        // 数字行
        for (int i = 0; i <= 9; i++)
            vkMap[std::to_string(i)] = 0x30 + i;

        // 功能键
        for (int i = 1; i <= 12; i++)
            vkMap["f" + std::to_string(i)] = 0x6F + i;

        // 控制 / 修饰键
        vkMap["enter"]     = 0x0D;  vkMap["return"]      = 0x0D;
        vkMap["space"]     = 0x20;
        vkMap["escape"]    = 0x1B;  vkMap["esc"]         = 0x1B;
        vkMap["tab"]       = 0x09;
        vkMap["backspace"] = 0x08;
        vkMap["capslock"]  = 0x14;
        vkMap["lshift"]    = 0xA0;  vkMap["rshift"]      = 0xA1;
        vkMap["shift"]     = 0xA0;
        vkMap["lcontrol"]  = 0xA2;  vkMap["rcontrol"]    = 0xA3;
        vkMap["control"]   = 0xA2;  vkMap["ctrl"]        = 0xA2;
        vkMap["lalt"]      = 0xA4;  vkMap["ralt"]        = 0xA5;
        vkMap["alt"]       = 0xA4;
        vkMap["lwin"]      = 0x5B;  vkMap["rwin"]        = 0x5C;
        vkMap["menu"]      = 0x5D;  vkMap["apps"]        = 0x5D;

        // 方向键
        vkMap["up"]    = 0x26;  vkMap["down"]  = 0x28;
        vkMap["left"]  = 0x25;  vkMap["right"] = 0x27;

        // 导航
        vkMap["insert"]   = 0x2D;  vkMap["delete"]    = 0x2E;
        vkMap["home"]     = 0x24;  vkMap["end"]       = 0x23;
        vkMap["pageup"]   = 0x21;  vkMap["pagedown"]  = 0x22;
        vkMap["scrolllock"] = 0x91; vkMap["printscreen"] = 0x2C;
        vkMap["pause"]    = 0x13;
        vkMap["numlock"]  = 0x90;
    }

    auto it = vkMap.find(ToLower(raw));
    return (it != vkMap.end()) ? it->second : 0;
}

// ==================== 加载 INI 配置 ====================

bool LoadConfig(const std::string& filename) {
    auto ini = ParseINI(filename);

    // 没 [key_map] 就用顶层（无 section）的键
    auto& km = ini.count("key_map") ? ini["key_map"] : ini[""];

    if (km.empty()) {
        std::cerr << "Error: No mappings found in " << filename << std::endl;
        return false;
    }

    for (auto& [from, to] : km) {
        UINT fromVK = StringToVK(from);
        UINT toVK   = StringToVK(to);
        if (fromVK && toVK) {
            g_keyMap[fromVK] = toVK;
            std::cout << "  " << from << " -> " << to << std::endl;
        } else {
            if (!fromVK) std::cerr << "  Unknown source key: " << from << std::endl;
            if (!toVK)   std::cerr << "  Unknown target key: " << to << std::endl;
        }
    }
    return !g_keyMap.empty();
}

// ==================== 注入按键 ====================

void InjectKey(UINT vk, bool isUp) {
    INPUT input = {};
    input.type = INPUT_KEYBOARD;
    input.ki.wVk = (WORD)vk;
    input.ki.dwFlags = isUp ? KEYEVENTF_KEYUP : 0;
    SendInput(1, &input, sizeof(INPUT));
}

// ==================== 低级键盘钩子 ====================

LRESULT CALLBACK KeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION) {
        KBDLLHOOKSTRUCT* kb = (KBDLLHOOKSTRUCT*)lParam;

        // 仅处理 Steam Remote Play 注入的按键
        // 主机本地物理键盘没有此标志，直接放行
        if (kb->flags & LLKHF_INJECTED) {
            // 防止自己注入的键被再次拦截 → 死循环
            if (g_isInjecting)
                return CallNextHookEx(g_hook, nCode, wParam, lParam);

            auto it = g_keyMap.find(kb->vkCode);
            if (it != g_keyMap.end()) {
                g_isInjecting = true;

                bool isUp = (wParam == WM_KEYUP || wParam == WM_SYSKEYUP);
                InjectKey(it->second, isUp);

                g_isInjecting = false;
                return 1;  // 阻止原始按键
            }
        }
    }
    return CallNextHookEx(g_hook, nCode, wParam, lParam);
}

// ==================== Ctrl+C 安全退出 ====================

BOOL WINAPI ConsoleHandler(DWORD signal) {
    if (signal == CTRL_C_EVENT) {
        if (g_hook) { UnhookWindowsHookEx(g_hook); g_hook = nullptr; }
        ExitProcess(0);
    }
    return TRUE;
}

// ==================== main ====================

int main() {
    SetConsoleOutputCP(CP_UTF8);

    std::cout << "========================================" << std::endl;
    std::cout << "  HQ Remap - 大键盘映射小键盘" << std::endl;
    std::cout << "  适用于 Steam Remote Play 客机端" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    std::cout << "[*] Loading config..." << std::endl;
    if (!LoadConfig("config.ini")) {
        std::cerr << "\nConfig load failed! Check config.ini" << std::endl;
        std::cin.get();
        return 1;
    }
    std::cout << "[OK] Loaded " << g_keyMap.size() << " mappings" << std::endl << std::endl;

    std::cout << "[*] Installing hook..." << std::endl;
    g_hook = SetWindowsHookEx(WH_KEYBOARD_LL, KeyboardProc, GetModuleHandle(NULL), 0);
    if (!g_hook) {
        std::cerr << "Hook failed! Run as Administrator" << std::endl;
        std::cin.get();
        return 1;
    }
    std::cout << "[OK] Listening..." << std::endl;
    std::cout << "[i] Press Ctrl+C to exit" << std::endl << std::endl;

    SetConsoleCtrlHandler(ConsoleHandler, TRUE);

    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    if (g_hook) UnhookWindowsHookEx(g_hook);
    return 0;
}