#include "../scanning/HardwareScanner.h"
#include "../scanning/HardwareWriter.h"

#include <windows.h>
#include <algorithm>
#include <chrono>
#include <future>
#include <sstream>

namespace {
constexpr int scanId = 101, saveId = 102;
HWND scanButton, saveButton, results;
std::future<HardwareInfo> pending;
std::optional<HardwareInfo> displayed;

std::wstring summary(const HardwareInfo& h) {
    std::wostringstream out;
    auto label = [](const std::wstring& value) { return value.empty() ? L"Unknown" : value; };
    out << L"CPU\r\n" << label(h.cpuName);
    if (h.cpuClockMHz) out << L" (" << h.cpuClockMHz << L" MHz)";
    out << L"\r\n\r\nGraphics\r\n";
    if (h.gpus.empty()) out << L"Details unavailable\r\n";
    for (const auto& gpu : h.gpus) out << label(gpu.name) << L"\r\n";
    out << L"\r\nMemory\r\n";
    if (h.totalRamBytes) out << h.totalRamBytes / 1073741824.0 << L" GiB installed";
    else out << L"Details unavailable";
    out << L"\r\n\r\nMotherboard\r\n" << h.motherboard.manufacturer << L" " << label(h.motherboard.name);
    out << L"\r\n\r\nDisks\r\n";
    if (!h.disks) out << L"Details unavailable\r\n";
    else if (h.disks->empty()) out << L"None detected\r\n";
    else for (const auto& disk : *h.disks) out << label(disk.name) << L"\r\n";
    out << L"\r\nMonitors\r\n";
    if (!h.monitors) out << L"Details unavailable";
    else if (h.monitors->empty()) out << L"None detected";
    else for (const auto& m : *h.monitors)
        out << label(m.name) << L"  " << m.width << L" x " << m.height << L"\r\n";
    return out.str();
}

LRESULT CALLBACK events(HWND window, UINT msg, WPARAM w, LPARAM l) {
    switch (msg) {
    case WM_CREATE: {
        auto control = [&](const wchar_t* type, const wchar_t* title, DWORD style, int id) {
            HWND child = CreateWindowW(type, title, WS_CHILD | WS_VISIBLE | style,
                0, 0, 0, 0, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
            SendMessageW(child, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
            return child;
        };
        scanButton = control(L"BUTTON", L"Scan hardware", WS_TABSTOP, scanId);
        saveButton = control(L"BUTTON", L"Save report", WS_TABSTOP | WS_DISABLED, saveId);
        results = control(L"EDIT", L"Select Scan hardware to begin.",
            ES_MULTILINE | ES_READONLY | WS_VSCROLL | WS_TABSTOP, 0);
        return scanButton && saveButton && results ? 0 : -1;
    }
    case WM_SIZE:
        MoveWindow(scanButton, 12, 12, 120, 32, TRUE);
        MoveWindow(saveButton, 140, 12, 100, 32, TRUE);
        MoveWindow(results, 12, 56, std::max(1, LOWORD(l) - 24), std::max(1, HIWORD(l) - 68), TRUE);
        return 0;
    case WM_COMMAND:
        if (LOWORD(w) == scanId && !pending.valid()) {
            try {
                if (!SetTimer(window, 1, 100, nullptr)) throw std::runtime_error("Timer unavailable");
                pending = std::async(std::launch::async, scanHardware);
                EnableWindow(scanButton, FALSE);
                EnableWindow(saveButton, FALSE);
                SetWindowTextW(results, L"Scanning hardware...");
            } catch (const std::exception& e) {
                KillTimer(window, 1);
                MessageBoxA(window, e.what(), "Could not start scan", MB_ICONERROR);
            }
        } else if (LOWORD(w) == saveId && displayed) {
            try {
                auto path = std::filesystem::absolute(writeHardwareReport(*displayed));
                MessageBoxW(window, path.c_str(), L"Report saved", MB_OK);
            } catch (const std::exception& e) {
                MessageBoxA(window, e.what(), "Could not save report", MB_ICONERROR);
            }
        }
        return 0;
    case WM_TIMER:
        if (pending.valid() && pending.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            KillTimer(window, 1);
            try {
                displayed = pending.get();
                SetWindowTextW(results, summary(*displayed).c_str());
            } catch (const std::exception& e) {
                displayed.reset();
                SetWindowTextW(results, L"Scan failed.");
                MessageBoxA(window, e.what(), "Scan failed", MB_ICONERROR);
            }
            EnableWindow(scanButton, TRUE);
            EnableWindow(saveButton, displayed.has_value());
        }
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, msg, w, l);
}
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int show) {
    WNDCLASSW wc{};
    wc.hInstance = instance;
    wc.lpfnWndProc = events;
    wc.lpszClassName = L"CoreCheckWindow";
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    if (!RegisterClassW(&wc)) return 1;
    HWND window = CreateWindowW(wc.lpszClassName, L"Core Check", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT, CW_USEDEFAULT, 640, 540, nullptr, nullptr, instance, nullptr);
    if (!window) return 1;
    ShowWindow(window, show);
    MSG msg{};
    int status;
    while ((status = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
        if (!IsDialogMessageW(window, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return status < 0 ? 1 : 0;
}
