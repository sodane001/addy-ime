#pragma once
#include <windows.h>
#include <vector>
#include <string>
#include <functional>
#include "Dictionary.h"

class CandidateWindow {
public:
    CandidateWindow() = default;
    ~CandidateWindow() { Destroy(); }

    void Create(HINSTANCE hInst) {
        if (_hwnd) return;
        _hInst = hInst;
        static const wchar_t* kClassName = L"AddyIMECandidateWindowV4";
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_DROPSHADOW;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)GetStockObject(NULL_BRUSH);
        wc.lpszClassName = kClassName;
        RegisterClassExW(&wc);

        _hwnd = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kClassName, L"", WS_POPUP,
            0, 0, 300, 200,
            nullptr, nullptr, hInst, this);

        _fontMain = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Yu Gothic UI");
        _fontBold = CreateFontW(-15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Yu Gothic UI");
        _fontEmoji = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Emoji");
        _fontSmall = CreateFontW(-11, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
            SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Yu Gothic UI");
        _fontSmallBold = CreateFontW(-12, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
            SHIFTJIS_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Yu Gothic UI");
    }

    void Destroy() {
        StopAutoConvertTimer();
        if (_hwnd) { DestroyWindow(_hwnd); _hwnd = nullptr; }
        if (_fontMain) { DeleteObject(_fontMain); _fontMain = nullptr; }
        if (_fontBold) { DeleteObject(_fontBold); _fontBold = nullptr; }
        if (_fontEmoji) { DeleteObject(_fontEmoji); _fontEmoji = nullptr; }
        if (_fontSmall) { DeleteObject(_fontSmall); _fontSmall = nullptr; }
        if (_fontSmallBold) { DeleteObject(_fontSmallBold); _fontSmallBold = nullptr; }
    }

    void SetTimerCallback(std::function<void()> cb) {
        _timerCallback = std::move(cb);
    }

    void StartAutoConvertTimer(UINT delayMs) {
        if (!_hwnd) return;
        KillTimer(_hwnd, kTimerAutoConvert);
        SetTimer(_hwnd, kTimerAutoConvert, delayMs, nullptr);
    }

    void StopAutoConvertTimer() {
        if (_hwnd) {
            KillTimer(_hwnd, kTimerAutoConvert);
        }
    }

    void Show(const std::vector<CandidateItem>& candidates, int selectedIndex, POINT pos,
              const std::wstring& quickAddShortcut, bool isDarkTheme, bool isAutoConvert,
              const std::vector<std::wstring>& clauseTexts = {}, int focusedClause = -1) {
        if (!_hwnd) return;
        _candidates = candidates;
        _selected = selectedIndex;
        _isDark = isDarkTheme;
        _clauseTexts = clauseTexts;
        _focusedClause = focusedClause;

        bool hasClauseBar = (_clauseTexts.size() >= 2);
        if (hasClauseBar) {
            _quickAddHint = L"←→文節移動  Shift+←→長さ調整  |  " + quickAddShortcut + L" 語句追加";
        } else {
            _quickAddHint = quickAddShortcut + L" で語句追加" + (isAutoConvert ? L"  |  自動変換" : L"");
        }

        int headerH = hasClauseBar ? 30 : 0;
        int rowH = 29;
        int footerH = 25;
        int pad = 6;
        int width = hasClauseBar ? 340 : 290;

        HDC hdc = GetDC(_hwnd);
        if (hdc) {
            HGDIOBJ old = SelectObject(hdc, _fontBold);
            for (const auto& c : _candidates) {
                std::wstring line = L"1. " + c.text + (c.annotation.empty() ? L"" : (L"   " + c.annotation));
                SIZE sz = {};
                GetTextExtentPoint32W(hdc, line.c_str(), (int)line.size(), &sz);
                if (sz.cx + 70 > width) width = sz.cx + 70;
            }
            if (hasClauseBar) {
                SelectObject(hdc, _fontSmallBold);
                std::wstring allClauses;
                for (size_t i = 0; i < _clauseTexts.size(); ++i) {
                    if (i > 0) allClauses += L" | ";
                    allClauses += _clauseTexts[i];
                }
                SIZE sz = {};
                GetTextExtentPoint32W(hdc, allClauses.c_str(), (int)allClauses.size(), &sz);
                if (sz.cx + 36 > width) width = sz.cx + 36;
            }
            SelectObject(hdc, old);
            ReleaseDC(_hwnd, hdc);
        }
        if (width > 480) width = 480;
        int height = headerH + pad * 2 + (int)_candidates.size() * rowH + footerH;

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
        if (_hwnd) ShowWindow(_hwnd, SW_HIDE);
    }

    bool IsVisible() const { return _hwnd && IsWindowVisible(_hwnd); }

private:
    static constexpr UINT_PTR kTimerAutoConvert = 1;

    HINSTANCE _hInst = nullptr;
    HWND _hwnd = nullptr;
    HFONT _fontMain = nullptr;
    HFONT _fontBold = nullptr;
    HFONT _fontEmoji = nullptr;
    HFONT _fontSmall = nullptr;
    HFONT _fontSmallBold = nullptr;
    std::vector<CandidateItem> _candidates;
    std::vector<std::wstring> _clauseTexts;
    int _focusedClause = -1;
    int _selected = 0;
    bool _isDark = false;
    std::wstring _quickAddHint = L"Ctrl+Shift+A で語句追加";
    std::function<void()> _timerCallback;

    static bool HasEmojiOrSymbol(const std::wstring& s) {
        for (wchar_t c : s) {
            if ((c >= 0xD800 && c <= 0xDFFF) || (c >= 0x2600 && c <= 0x27BF)) return true;
        }
        return false;
    }

    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        CandidateWindow* self = nullptr;
        if (msg == WM_NCCREATE) {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            self = reinterpret_cast<CandidateWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        } else {
            self = reinterpret_cast<CandidateWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        }

        if (msg == WM_TIMER && wParam == kTimerAutoConvert && self) {
            KillTimer(hwnd, kTimerAutoConvert);
            if (self->_timerCallback) self->_timerCallback();
            return 0;
        }
        if (msg == WM_PAINT && self) { self->OnPaint(); return 0; }
        if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    void OnPaint() {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(_hwnd, &ps);
        RECT rc;
        GetClientRect(_hwnd, &rc);

        COLORREF colBg        = _isDark ? RGB(24, 32, 46)    : RGB(255, 255, 255);
        COLORREF colBorder    = _isDark ? RGB(56, 72, 96)    : RGB(205, 218, 232);
        COLORREF colSelBg     = _isDark ? RGB(30, 58, 95)    : RGB(232, 244, 255);
        COLORREF colAccent    = _isDark ? RGB(56, 189, 248)  : RGB(0, 120, 242);
        COLORREF colGreen     = _isDark ? RGB(52, 211, 153)  : RGB(0, 168, 107);
        COLORREF colText      = _isDark ? RGB(241, 245, 249) : RGB(30, 41, 59);
        COLORREF colMuted     = _isDark ? RGB(148, 163, 184) : RGB(120, 134, 150);
        COLORREF colFootBg    = _isDark ? RGB(17, 24, 39)    : RGB(244, 249, 252);
        COLORREF colFootSep   = _isDark ? RGB(45, 58, 78)    : RGB(224, 234, 242);

        HBRUSH bgBrush = CreateSolidBrush(colBg);
        FillRect(hdc, &rc, bgBrush);
        DeleteObject(bgBrush);

        HPEN borderPen = CreatePen(PS_SOLID, 1, colBorder);
        HGDIOBJ oldPen = SelectObject(hdc, borderPen);
        HGDIOBJ oldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
        Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
        SelectObject(hdc, oldPen);
        SelectObject(hdc, oldBrush);
        DeleteObject(borderPen);

        SetBkMode(hdc, TRANSPARENT);
        int y = 6;

        // Draw Clause Bar if in multi-clause conversion mode
        if (_clauseTexts.size() >= 2) {
            RECT headRc = { 1, 1, rc.right - 1, 30 };
            HBRUSH headBrush = CreateSolidBrush(colFootBg);
            FillRect(hdc, &headRc, headBrush);
            DeleteObject(headBrush);

            HPEN sepPen = CreatePen(PS_SOLID, 1, colFootSep);
            oldPen = SelectObject(hdc, sepPen);
            MoveToEx(hdc, 1, 30, nullptr);
            LineTo(hdc, rc.right - 1, 30);
            SelectObject(hdc, oldPen);
            DeleteObject(sepPen);

            int cx = 10;
            for (int i = 0; i < (int)_clauseTexts.size(); ++i) {
                bool isFoc = (i == _focusedClause);
                SelectObject(hdc, isFoc ? _fontSmallBold : _fontSmall);
                SIZE sz = {};
                GetTextExtentPoint32W(hdc, _clauseTexts[i].c_str(), (int)_clauseTexts[i].size(), &sz);
                int pillW = sz.cx + 10;
                if (cx + pillW > rc.right - 8) break;

                if (isFoc) {
                    RECT pillRc = { cx, 5, cx + pillW, 25 };
                    HBRUSH pillBrush = CreateSolidBrush(colAccent);
                    FillRect(hdc, &pillRc, pillBrush);
                    DeleteObject(pillBrush);
                    SetTextColor(hdc, RGB(255, 255, 255));
                } else {
                    SetTextColor(hdc, colMuted);
                }

                RECT txtRc = { cx + 5, 4, cx + pillW - 5, 26 };
                DrawTextW(hdc, _clauseTexts[i].c_str(), -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                cx += pillW + 4;
            }
            y = 36;
        }

        int rowH = 29;
        for (int i = 0; i < (int)_candidates.size(); ++i) {
            RECT rowRc = { 4, y, rc.right - 4, y + rowH };
            if (i == _selected) {
                HBRUSH selBrush = CreateSolidBrush(colSelBg);
                FillRect(hdc, &rowRc, selBrush);
                DeleteObject(selBrush);

                RECT barRc = { 4, y + 3, 7, y + rowH - 3 };
                HBRUSH barBrush = CreateSolidBrush(colAccent);
                FillRect(hdc, &barRc, barBrush);
                DeleteObject(barBrush);
            }

            SelectObject(hdc, _fontSmall);
            SetTextColor(hdc, colMuted);
            wchar_t idxBuf[8];
            wsprintfW(idxBuf, L"%d", i + 1);
            RECT idxRc = { 12, y, 28, y + rowH };
            DrawTextW(hdc, idxBuf, -1, &idxRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            bool useEmojiFont = HasEmojiOrSymbol(_candidates[i].text);
            SelectObject(hdc, useEmojiFont ? _fontEmoji : (i == _selected ? _fontBold : _fontMain));
            RECT txtRc = { 30, y, rc.right - 96, y + rowH };
            if (_candidates[i].isUserWord) {
                SelectObject(hdc, _fontBold);
                SetTextColor(hdc, colGreen);
                DrawTextW(hdc, L"★", -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                txtRc.left += 18;
                SelectObject(hdc, useEmojiFont ? _fontEmoji : (i == _selected ? _fontBold : _fontMain));
                SetTextColor(hdc, colText);
                DrawTextW(hdc, _candidates[i].text.c_str(), -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            } else {
                SetTextColor(hdc, colText);
                DrawTextW(hdc, _candidates[i].text.c_str(), -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }

            if (!_candidates[i].annotation.empty()) {
                SelectObject(hdc, _fontSmall);
                COLORREF annCol = _candidates[i].isUserWord ? colGreen
                                : (_candidates[i].isAutoEnglish ? colAccent : colMuted);
                SetTextColor(hdc, annCol);
                RECT annRc = { rc.right - 94, y, rc.right - 10, y + rowH };
                DrawTextW(hdc, _candidates[i].annotation.c_str(), -1, &annRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }

            y += rowH;
        }

        // Footer hint bar
        RECT footRc = { 1, rc.bottom - 25, rc.right - 1, rc.bottom - 1 };
        HBRUSH footBrush = CreateSolidBrush(colFootBg);
        FillRect(hdc, &footRc, footBrush);
        DeleteObject(footBrush);

        HPEN sepPen = CreatePen(PS_SOLID, 1, colFootSep);
        oldPen = SelectObject(hdc, sepPen);
        MoveToEx(hdc, 1, rc.bottom - 25, nullptr);
        LineTo(hdc, rc.right - 1, rc.bottom - 25);
        SelectObject(hdc, oldPen);
        DeleteObject(sepPen);

        SelectObject(hdc, _fontSmall);
        SetTextColor(hdc, colGreen);
        RECT hintRc = { 10, rc.bottom - 25, rc.right - 10, rc.bottom - 1 };
        DrawTextW(hdc, _quickAddHint.c_str(), -1, &hintRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        EndPaint(_hwnd, &ps);
    }
};
