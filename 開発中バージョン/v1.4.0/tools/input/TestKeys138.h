#pragma once
// Keyboard state belongs to the simulated input, independent of the desktop.
#include <windows.h>
#include <initguid.h>
#include <msctf.h>
static bool shiftHeld=false, ctrlHeld=false;
static SHORT testKeyState(int key) {
    const bool pressed=(key==VK_SHIFT && shiftHeld) || (key==VK_CONTROL && ctrlHeld);
    return pressed ? SHORT(0x8000) : 0;
}
static BOOL testGuiInfo(DWORD,PGUITHREADINFO) { return FALSE; }
static BOOL testKeyboardState(PBYTE) { return FALSE; }  // use built-in punctuation fallback
#define GetKeyState testKeyState
#define GetKeyboardState testKeyboardState
#define GetGUIThreadInfo testGuiInfo
#include "TextService.cpp"
#undef GetGUIThreadInfo
#undef GetKeyState
#undef GetKeyboardState
#include "TestContext138.h"
#include <cstdio>
#include <fstream>
#ifndef ADDY_DISPATCH_MS
#define ADDY_DISPATCH_MS 0
#endif

HINSTANCE g_hInst=nullptr;
LONG g_cDllRef=0;

static bool press(AddyTextService& s, Context& c, WPARAM key, bool shift=false, bool control=false) {
    shiftHeld=shift;
    ctrlHeld=control;
    BOOL eaten=FALSE;
    const bool result=SUCCEEDED(s.OnTestKeyDown(&c,key,0,&eaten)) && eaten &&
        SUCCEEDED(s.OnKeyDown(&c,key,0,&eaten)) && eaten &&
        SUCCEEDED(s.OnKeyUp(&c,key,0,&eaten));
    shiftHeld=false;
    ctrlHeld=false;
    return result;
}

static bool letter(AddyTextService& s, Context& c, wchar_t key) {
    if (key>=L'a' && key<=L'z') return press(s,c,key-L'a'+'A');
    switch(key) {
        case L'-': return press(s,c,VK_OEM_MINUS);
        case L'.': return press(s,c,VK_OEM_PERIOD);
        case L',': return press(s,c,VK_OEM_COMMA);
        case L'!': return press(s,c,'1',true);
        case L'?': return press(s,c,VK_OEM_2,true);
    }
    return false;
}

static bool preview(AddyTextService& s) {
    const auto raw=s._rawAscii, reading=s._readingKana, pending=s._romajiBuf;
    s.OnAutoConvertTimer();
    return s._rawAscii==raw && s._readingKana==reading && s._romajiBuf==pending;
}
