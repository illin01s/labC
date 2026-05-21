#ifndef KEYHOOK_H
#define KEYHOOK_H

#include <windows.h>
#include <string>

namespace KeyHook {
    // Instala el gancho global en el sistema
    bool InstallHook();
    
    // Libera el gancho
    void UninstallHook();
    
    // Función que procesa cada evento del teclado
    LRESULT CALLBACK KeyboardProc(int nCode, WPARAM wParam, LPARAM lParam);
    
    // Traduce el código virtual a carácter Unicode (Soporte Ñ/tildes)
    std::string TranslateKey(DWORD vkCode, bool caps, bool shift);
}

#endif