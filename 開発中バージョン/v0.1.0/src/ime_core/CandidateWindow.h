#pragma once
#include <windows.h>
#include <vector>
#include <string>
#include "Dictionary.h"

class CandidateWindow {
public:
    CandidateWindow() = default;
    ~CandidateWindow() { Destroy(); }

    void Create(HINSTANCE hInst) {
        if (_hwnd) return;
        _hInst = hInst;
        static const wchar_t* kClassName = L"AddyIMECandidateWindow";
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_DROPSHADOW;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
        wc.lpszClassName = kClassName;
        RegisterClassExW(&wc);

        _hwnd = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kClassName,
            L"",
            WS_POPUP,
            0, 0, 260, 200,
            nullptr, nullptr, hInst, this);

        _fontMain = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Yu Gothic UI");
        _fontBold = CreateFontW(-15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Yu Gothic UI");
        _fontSmall = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Yu Gothic UI");
    }

    void Destroy() {
        if (_hwnd) {
            DestroyWindow(_hwnd);
            _hwnd = nullptr;
        }
        if (_fontMain) { DeleteObject(_fontMain); _fontMain = nullptr; }
        if (_fontBold) { DeleteObject(_fontBold); _fontBold = nullptr; }
        if (_fontSmall) { DeleteObject(_fontSmall); _fontSmall = nullptr; }
    }

    void Show(const std::vector<CandidateItem>& candidates, int selectedIndex, POINT pos, const std::wstring& quickAddShortcut) {
        if (!_hwnd) return;
        _candidates = candidates;
        _selected = selectedIndex;
        _quickAddHint = quickAddShortcut + L" で語句追加";

        int rowH = 28;
        int footerH = 24;
        int pad = 6;
        int width = 260;

        // Calculate needed width
        HDC hdc = GetDC(_hwnd);
        if (hdc) {
            HGDIOBJ old = SelectObject(hdc, _fontBold);
            for (const auto& c : _candidates) {
                std::wstring line = L"1. " + c.text + (c.annotation.empty() ? L"" : (L"  " + c.annotation));
                SIZE sz = {};
                GetTextExtentPoint32W(hdc, line.c_str(), (int)line.size(), &sz);
                if (sz.cx + 56 > width) width = sz.cx + 56;
            }
            SelectObject(hdc, old);
            ReleaseDC(_hwnd, hdc);
        }
        if (width > 420) width = 420;
        int height = pad * 2 + (int)_candidates.size() * rowH + footerH;

        // Keep on-screen within work area
        HMONITOR hMon = MonitorFromPoint(pos, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = { sizeof(mi) };
        if (GetMonitorInfoW(hMon, &mi)) {
            if (pos.x + width > mi.rcWork.right) pos.x = mi.rcWork.right - width;
            if (pos.x < mi.rcWork.left) pos.x = mi.rcWork.left;
            if (pos.y + height > mi.rcWork.bottom) pos.y = pos.y - height - 28;
            if (pos.y < mi.rcWork.top) pos.y = mi.rcWork.top;
        }

        SetWindowPos(_hwnd, HWND_TOPMOST, pos.x, pos.y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(_hwnd, nullptr, TRUE);
    }

    void Hide() {
        if (_hwnd) {
            ShowWindow(_hwnd, SW_HIDE);
        }
    }

    bool IsVisible() const {
        return _hwnd && IsWindowVisible(_hwnd);
    }

private:
    HINSTANCE _hInst = nullptr;
    HWND _hwnd = nullptr;
    HFONT _fontMain = nullptr;
    HFONT _fontBold = nullptr;
    HFONT _fontSmall = nullptr;
    std::vector<CandidateItem> _candidates;
    int _selected = 0;
    std::wstring _quickAddHint = L"Ctrl+Shift+A で語句追加";

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        CandidateWindow* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            self = reinterpret_cast<CandidateWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        } else {
            self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }

        if (msg == WM_PAINT && self) {
            self->OnPaint();
            return 0;
        }
        if (msg == WM_MOUSEACTIVATE) {
            return MA_NOACTIVATE;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    void OnPaint() {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(_hwnd, &ps);
        RECT rc;
        GetClientRect(_hwnd, &rc);

        // Background
        HBRUSH bgBrush = CreateSolidBrush(RGB(255, 255, 255));
        FillRect(hdc, &rc, bgBrush);
        DeleteObject(bgBrush);

        // Border
        HPEN borderPen = CreatePen(PS_SOLID, 1, RGB(205, 218, 232));
        HGDIOBJ oldPen = SelectObject(hdc, borderPen);
        HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
        SelectObject(hdc, oldPen);
        SelectObject(hdc, oldBrush);
        DeleteObject(borderPen);

        SetBkMode(hdc, TRANSPARENT);
        int rowH = 28;
        int y = 6;

        for (int i = 0; i < (int)_candidates.size(); ++i) {
            RECT rowRc = { 4, y, rc.right - 4, y + rowH };
            if (i == _selected) {
                HBRUSH selBrush = CreateSolidBrush(RGB(232, 244, 255));
                FillRect(hdc, &rowRc, selBrush);
                DeleteObject(selBrush);

                RECT barRc = { 4, y + 3, 7, y + rowH - 3 };
                HBRUSH barBrush = CreateSolidBrush(RGB(0, 120, 242));
                FillRect(hdc, &barRc, barBrush);
                DeleteObject(barBrush);
            }

            // Index number
            SelectObject(hdc, _fontSmall);
            SetTextColor(hdc, RGB(120, 134, 150));
            wchar_t idxBuf[8];
            wsprintfW(idxBuf, L"%d", i + 1);
            RECT idxRc = { 12, y, 28, y + rowH };
            DrawTextW(hdc, idxBuf, -1, &idxRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            // Candidate text
            SelectObject(hdc, i == _selected ? _fontBold : _fontMain);
            SetTextColor(hdc, RGB(35, 43, 56));
            std::wstring label = _candidates[i].isUserWord ? (L"★ " + _candidates[i].text) : _candidates[i].text;
            RECT txtRc = { 30, y, rc.right - 88, y + rowH };
            if (_candidates[i].isUserWord) {
                // Draw star in Addy green, text in dark slate
                SetTextColor(hdc, RGB(0, 168, 107));
                DrawTextW(hdc, L"★", -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                txtRc.left += 18;
                SetTextColor(hdc, RGB(28, 36, 48));
                DrawTextW(hdc, _candidates[i].text.c_str(), -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            } else {
                DrawTextW(hdc, _candidates[i].text.c_str(), -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }

            // Annotation
            if (!_candidates[i].annotation.empty()) {
                SelectObject(hdc, _fontSmall);
                SetTextColor(hdc, _candidates[i].isUserWord ? RGB(0, 145, 95) : RGB(130, 142, 158));
                RECT annRc = { rc.right - 86, y, rc.right - 10, y + rowH };
                DrawTextW(hdc, _candidates[i].annotation.c_str(), -1, &annRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }

            y += rowH;
        }

        // Footer hint bar
        RECT footRc = { 1, rc.bottom - 24, rc.right - 1, rc.bottom - 1 };
        HBRUSH footBrush = CreateSolidBrush(RGB(244, 249, 252));
        FillRect(hdc, &footRc, footBrush);
        DeleteObject(footBrush);

        HPEN sepPen = CreatePen(PS_SOLID, 1, RGB(224, 234, 242));
        oldPen = SelectObject(hdc, sepPen);
        MoveToEx(hdc, 1, rc.bottom - 24, nullptr);
        LineTo(hdc, rc.right - 1, rc.bottom - 24);
        SelectObject(hdc, oldPen);
        DeleteObject(sepPen);

        SelectObject(hdc, _fontSmall);
        SetTextColor(hdc, RGB(0, 128, 102));
        RECT hintRc = { 10, rc.bottom - 24, rc.right - 10, rc.bottom - 1 };
        DrawTextW(hdc, _quickAddHint.c_str(), -1, &hintRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        EndPaint(_hwnd, &ps);
    }
};
