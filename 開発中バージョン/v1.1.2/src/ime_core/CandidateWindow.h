#pragma once
#include <windows.h>
#include <windowsx.h>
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
        static const wchar_t* kClassName = L"AddyIMECandidateWindowV9";
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.style = CS_DROPSHADOW;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = hInst;
        wc.hCursor = LoadCursor(nullptr, IDC_HAND);
        wc.hbrBackground = nullptr; // Double-buffered custom paint (zero flicker!)
        wc.lpszClassName = kClassName;
        RegisterClassExW(&wc);

        _hwnd = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kClassName, L"", WS_POPUP,
            0, 0, 310, 200,
            nullptr, nullptr, hInst, this);

        ApplyWin11RoundedCorners(_hwnd);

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

    void SetTimerCallback(std::function<void()> cb) { _timerCallback = std::move(cb); }
    void SetClickCallback(std::function<void(int)> cb) { _clickCallback = std::move(cb); }
    void SetWheelCallback(std::function<void(int)> cb) { _wheelCallback = std::move(cb); }
    // action: 1=PinTop, -1=DemoteBottom, -2=Hide, 10=QuickAdd, 0=Reset
    void SetContextActionCallback(std::function<void(int, int)> cb) { _contextActionCallback = std::move(cb); }

    void StartAutoConvertTimer(UINT delayMs) {
        if (!_hwnd) return;
        KillTimer(_hwnd, kTimerAutoConvert);
        SetTimer(_hwnd, kTimerAutoConvert, delayMs, nullptr);
    }

    void StopAutoConvertTimer() {
        if (_hwnd) KillTimer(_hwnd, kTimerAutoConvert);
    }

    void Show(const std::vector<CandidateItem>& candidates, int selectedIndex, POINT pos,
              const std::wstring& quickAddShortcut, bool isDarkTheme, bool isAutoConvert,
              const std::vector<std::wstring>& clauseTexts = {}, int focusedClause = -1) {
        if (!_hwnd) return;
        _candidates = candidates;
        _selected = selectedIndex;
        _hovered = -1;
        _isDark = isDarkTheme;
        _clauseTexts = clauseTexts;
        _focusedClause = focusedClause;

        bool hasClauseBar = (_clauseTexts.size() >= 2);
        if (hasClauseBar) {
            _quickAddHint = L"←→文節  Shift+←→長さ  |  " + quickAddShortcut + L" 追加";
        } else {
            _quickAddHint = quickAddShortcut + L" 語句追加" + (isAutoConvert ? L"  |  自動変換" : L"");
        }

        _listStartY = hasClauseBar ? 38 : 6;
        int rowH = 30;
        int footerH = 26;
        int pad = 6;
        int width = hasClauseBar ? 350 : 300;

        int pageIdx = (_selected >= 0 && !_candidates.empty()) ? (_selected / kPageSize) : 0;
        int pageStart = pageIdx * kPageSize;
        int pageEnd = (int)_candidates.size();
        if (pageStart + kPageSize < pageEnd) pageEnd = pageStart + kPageSize;
        int visibleRows = (pageEnd > pageStart) ? (pageEnd - pageStart) : 0;

        HDC hdc = GetDC(_hwnd);
        if (hdc) {
            HGDIOBJ old = SelectObject(hdc, _fontBold);
            for (int i = pageStart; i < pageEnd; ++i) {
                const auto& c = _candidates[i];
                std::wstring line = L"1. " + c.text + (c.annotation.empty() ? L"" : (L"   " + c.annotation));
                SIZE sz = {};
                GetTextExtentPoint32W(hdc, line.c_str(), (int)line.size(), &sz);
                if (sz.cx + 76 > width) width = sz.cx + 76;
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
                if (sz.cx + 40 > width) width = sz.cx + 40;
            }
            SelectObject(hdc, old);
            ReleaseDC(_hwnd, hdc);
        }
        if (width > 490) width = 490;
        int height = _listStartY + visibleRows * rowH + pad + footerH;

        HMONITOR hMon = MonitorFromPoint(pos, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi = { sizeof(mi) };
        if (GetMonitorInfoW(hMon, &mi)) {
            if (pos.x + width > mi.rcWork.right) pos.x = mi.rcWork.right - width;
            if (pos.x < mi.rcWork.left) pos.x = mi.rcWork.left;
            if (pos.y + height > mi.rcWork.bottom) pos.y = pos.y - height - 28;
            if (pos.y < mi.rcWork.top) pos.y = mi.rcWork.top;
        }

        SetWindowPos(_hwnd, HWND_TOPMOST, pos.x, pos.y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(_hwnd, nullptr, FALSE);
    }

    void Hide() {
        _hovered = -1;
        if (_hwnd) ShowWindow(_hwnd, SW_HIDE);
    }

    bool IsVisible() const { return _hwnd && IsWindowVisible(_hwnd); }

private:
    static constexpr UINT_PTR kTimerAutoConvert = 1;
    static constexpr int kRowHeight = 30;
    static constexpr int kPageSize = 9;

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
    int _hovered = -1;
    int _listStartY = 6;
    bool _isDark = false;
    std::wstring _quickAddHint = L"Ctrl+Shift+A 語句追加";
    std::function<void()> _timerCallback;
    std::function<void(int)> _clickCallback;
    std::function<void(int)> _wheelCallback;
    std::function<void(int, int)> _contextActionCallback;

    static void ApplyWin11RoundedCorners(HWND hwnd) {
        if (!hwnd) return;
        HMODULE hDwm = LoadLibraryW(L"dwmapi.dll");
        if (!hDwm) return;
        typedef HRESULT (WINAPI *PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
        auto pfn = (PFN_DwmSetWindowAttribute)GetProcAddress(hDwm, "DwmSetWindowAttribute");
        if (pfn) {
            DWORD pref = 2; // DWMWCP_ROUND
            pfn(hwnd, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */, &pref, sizeof(pref));
        }
        FreeLibrary(hDwm);
    }

    static bool HasEmojiOrSymbol(const std::wstring& s) {
        for (wchar_t c : s) {
            if ((c >= 0xD800 && c <= 0xDFFF) || (c >= 0x2600 && c <= 0x27BF)) return true;
        }
        return false;
    }

    int HitTestRow(int y) const {
        if (y < _listStartY || _candidates.empty()) return -1;
        int pageStart = (_selected >= 0 ? (_selected / kPageSize) : 0) * kPageSize;
        int localRow = (y - _listStartY) / kRowHeight;
        if (localRow < 0 || localRow >= kPageSize) return -1;
        int idx = pageStart + localRow;
        if (idx >= 0 && idx < (int)_candidates.size()) return idx;
        return -1;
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

        if (!self) return DefWindowProcW(hwnd, msg, wParam, lParam);

        switch (msg) {
        case WM_TIMER:
            if (wParam == kTimerAutoConvert) {
                KillTimer(hwnd, kTimerAutoConvert);
                if (self->_timerCallback) self->_timerCallback();
                return 0;
            }
            break;
        case WM_ERASEBKGND:
            return 1; // Prevent flicker; OnPaint handles full double-buffered paint
        case WM_PAINT:
            self->OnPaint();
            return 0;
        case WM_MOUSEMOVE: {
            int row = self->HitTestRow(GET_Y_LPARAM(lParam));
            if (row != self->_hovered) {
                self->_hovered = row;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int row = self->HitTestRow(GET_Y_LPARAM(lParam));
            if (row >= 0 && self->_clickCallback) {
                self->_clickCallback(row);
            }
            return 0;
        }
        case WM_RBUTTONUP: {
            int row = self->HitTestRow(GET_Y_LPARAM(lParam));
            if (row >= 0 && row < (int)self->_candidates.size() && self->_contextActionCallback) {
                POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                ClientToScreen(hwnd, &pt);
                HMENU hMenu = CreatePopupMenu();
                if (hMenu) {
                    std::wstring label = self->_candidates[row].text;
                    if (label.size() > 14) label = label.substr(0, 14) + L"…";
                    AppendMenuW(hMenu, MF_STRING | MF_DISABLED | MF_GRAYED, 0, (L"「" + label + L"」").c_str());
                    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
                    AppendMenuW(hMenu, MF_STRING, 1, L"▲ 最優先にする（1番上に固定）");
                    AppendMenuW(hMenu, MF_STRING, 2, L"▼ 下に下げる（優先度を下げる）");
                    AppendMenuW(hMenu, MF_STRING, 3, L"✕ この候補を非表示にする");
                    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
                    AppendMenuW(hMenu, MF_STRING, 4, L"＋ ユーザー辞書に追加...");
                    AppendMenuW(hMenu, MF_STRING, 5, L"↺ この読みの優先度をリセット");

                    UINT cmd = TrackPopupMenuEx(
                        hMenu,
                        TPM_LEFTALIGN | TPM_TOPALIGN | TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
                        pt.x, pt.y, hwnd, nullptr);
                    DestroyMenu(hMenu);

                    if (cmd == 1) self->_contextActionCallback(row, 1);
                    else if (cmd == 2) self->_contextActionCallback(row, -1);
                    else if (cmd == 3) self->_contextActionCallback(row, -2);
                    else if (cmd == 4) self->_contextActionCallback(row, 10);
                    else if (cmd == 5) self->_contextActionCallback(row, 0);
                }
            }
            return 0;
        }
        case WM_MOUSEWHEEL: {
            int delta = GET_WHEEL_DELTA_WPARAM(wParam);
            if (self->_wheelCallback) {
                self->_wheelCallback(delta > 0 ? -1 : +1);
            }
            return 0;
        }
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        }
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    void OnPaint() {
        PAINTSTRUCT ps;
        HDC hdcScreen = BeginPaint(_hwnd, &ps);
        RECT rc;
        GetClientRect(_hwnd, &rc);
        int w = rc.right - rc.left;
        int h = rc.bottom - rc.top;
        if (w <= 0 || h <= 0) { EndPaint(_hwnd, &ps); return; }

        // Double-buffered offscreen DC (zero flicker!)
        HDC hdc = CreateCompatibleDC(hdcScreen);
        HBITMAP hBmp = CreateCompatibleBitmap(hdcScreen, w, h);
        HGDIOBJ oldBmp = SelectObject(hdc, hBmp);

        COLORREF colBg        = _isDark ? RGB(22, 30, 44)    : RGB(255, 255, 255);
        COLORREF colBorder    = _isDark ? RGB(56, 72, 96)    : RGB(205, 218, 232);
        COLORREF colSelBg     = _isDark ? RGB(30, 58, 95)    : RGB(230, 243, 255);
        COLORREF colHoverBg   = _isDark ? RGB(32, 44, 62)    : RGB(244, 248, 252);
        COLORREF colAccent    = _isDark ? RGB(56, 189, 248)  : RGB(0, 120, 242);
        COLORREF colGreen     = _isDark ? RGB(52, 211, 153)  : RGB(0, 168, 107);
        COLORREF colAmber     = _isDark ? RGB(251, 191, 36)  : RGB(217, 119, 6);
        COLORREF colViolet    = _isDark ? RGB(192, 132, 252) : RGB(124, 58, 237);
        COLORREF colText      = _isDark ? RGB(241, 245, 249) : RGB(30, 41, 59);
        COLORREF colMuted     = _isDark ? RGB(148, 163, 184) : RGB(120, 134, 150);
        COLORREF colFootBg    = _isDark ? RGB(15, 23, 38)    : RGB(246, 250, 253);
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
        int y = _listStartY;

        // Draw Clause Bar if in multi-clause conversion mode
        if (_clauseTexts.size() >= 2) {
            RECT headRc = { 1, 1, rc.right - 1, 32 };
            HBRUSH headBrush = CreateSolidBrush(colFootBg);
            FillRect(hdc, &headRc, headBrush);
            DeleteObject(headBrush);

            HPEN sepPen = CreatePen(PS_SOLID, 1, colFootSep);
            oldPen = SelectObject(hdc, sepPen);
            MoveToEx(hdc, 1, 32, nullptr);
            LineTo(hdc, rc.right - 1, 32);
            SelectObject(hdc, oldPen);
            DeleteObject(sepPen);

            int cx = 10;
            for (int i = 0; i < (int)_clauseTexts.size(); ++i) {
                bool isFoc = (i == _focusedClause);
                SelectObject(hdc, isFoc ? _fontSmallBold : _fontSmall);
                SIZE sz = {};
                GetTextExtentPoint32W(hdc, _clauseTexts[i].c_str(), (int)_clauseTexts[i].size(), &sz);
                int pillW = sz.cx + 12;
                if (cx + pillW > rc.right - 8) break;

                if (isFoc) {
                    RECT pillRc = { cx, 6, cx + pillW, 26 };
                    HBRUSH pillBrush = CreateSolidBrush(colAccent);
                    FillRect(hdc, &pillRc, pillBrush);
                    DeleteObject(pillBrush);
                    SetTextColor(hdc, RGB(255, 255, 255));
                } else {
                    SetTextColor(hdc, colMuted);
                }

                RECT txtRc = { cx + 6, 5, cx + pillW - 6, 27 };
                DrawTextW(hdc, _clauseTexts[i].c_str(), -1, &txtRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
                cx += pillW + 4;
            }
        }

        int pageIdx = (_selected >= 0 && !_candidates.empty()) ? (_selected / kPageSize) : 0;
        int pageStart = pageIdx * kPageSize;
        int pageEnd = (int)_candidates.size();
        if (pageStart + kPageSize < pageEnd) pageEnd = pageStart + kPageSize;

        for (int i = pageStart; i < pageEnd; ++i) {
            RECT rowRc = { 5, y, rc.right - 5, y + kRowHeight };
            if (i == _selected) {
                HBRUSH selBrush = CreateSolidBrush(colSelBg);
                FillRect(hdc, &rowRc, selBrush);
                DeleteObject(selBrush);

                RECT barRc = { 5, y + 4, 8, y + kRowHeight - 4 };
                HBRUSH barBrush = CreateSolidBrush(colAccent);
                FillRect(hdc, &barRc, barBrush);
                DeleteObject(barBrush);
            } else if (i == _hovered) {
                HBRUSH hovBrush = CreateSolidBrush(colHoverBg);
                FillRect(hdc, &rowRc, hovBrush);
                DeleteObject(hovBrush);
            }

            SelectObject(hdc, _fontSmall);
            SetTextColor(hdc, colMuted);
            wchar_t idxBuf[8];
            wsprintfW(idxBuf, L"%d", (i - pageStart) + 1);
            RECT idxRc = { 14, y, 30, y + kRowHeight };
            DrawTextW(hdc, idxBuf, -1, &idxRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

            bool useEmojiFont = HasEmojiOrSymbol(_candidates[i].text);
            SelectObject(hdc, useEmojiFont ? _fontEmoji : (i == _selected ? _fontBold : _fontMain));
            RECT txtRc = { 32, y, rc.right - 98, y + kRowHeight };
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
                COLORREF annCol = colMuted;
                if (_candidates[i].isUserWord) annCol = colGreen;
                else if (_candidates[i].isAutoCorrected) annCol = colAmber;
                else if (_candidates[i].isLearned) annCol = colViolet;
                else if (_candidates[i].isAutoEnglish) annCol = colAccent;
                SetTextColor(hdc, annCol);
                RECT annRc = { rc.right - 96, y, rc.right - 12, y + kRowHeight };
                DrawTextW(hdc, _candidates[i].annotation.c_str(), -1, &annRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
            }

            y += kRowHeight;
        }

        // Footer hint bar + page count indicator (e.g. "1/9")
        RECT footRc = { 1, rc.bottom - 26, rc.right - 1, rc.bottom - 1 };
        HBRUSH footBrush = CreateSolidBrush(colFootBg);
        FillRect(hdc, &footRc, footBrush);
        DeleteObject(footBrush);

        HPEN sepPen = CreatePen(PS_SOLID, 1, colFootSep);
        oldPen = SelectObject(hdc, sepPen);
        MoveToEx(hdc, 1, rc.bottom - 26, nullptr);
        LineTo(hdc, rc.right - 1, rc.bottom - 26);
        SelectObject(hdc, oldPen);
        DeleteObject(sepPen);

        SelectObject(hdc, _fontSmall);
        SetTextColor(hdc, colGreen);
        RECT hintRc = { 10, rc.bottom - 26, rc.right - 46, rc.bottom - 1 };
        DrawTextW(hdc, _quickAddHint.c_str(), -1, &hintRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        if (!_candidates.empty()) {
            int totalPages = ((int)_candidates.size() + kPageSize - 1) / kPageSize;
            int curPage = (_selected >= 0 ? (_selected / kPageSize) : 0) + 1;
            wchar_t pageBuf[32];
            if (totalPages > 1) {
                wsprintfW(pageBuf, L"P%d/%d (%d/%d)", curPage, totalPages, _selected + 1, (int)_candidates.size());
            } else {
                wsprintfW(pageBuf, L"%d/%d", _selected + 1, (int)_candidates.size());
            }
            SetTextColor(hdc, colMuted);
            RECT pageRc = { rc.right - 96, rc.bottom - 26, rc.right - 10, rc.bottom - 1 };
            DrawTextW(hdc, pageBuf, -1, &pageRc, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        }

        BitBlt(hdcScreen, 0, 0, w, h, hdc, 0, 0, SRCCOPY);
        SelectObject(hdc, oldBmp);
        DeleteObject(hBmp);
        DeleteDC(hdc);
        EndPaint(_hwnd, &ps);
    }
};
