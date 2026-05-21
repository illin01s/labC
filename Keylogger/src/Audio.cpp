#include "Audio.h"
#include <windows.h>
#include <mmsystem.h>

#pragma comment(lib, "winmm.lib")

namespace Audio {
    bool Record(int durationSeconds, const std::string& outputPath) {
        // 1. Abrir dispositivo de audio
        mciSendStringA("open new type waveaudio alias myaudio", NULL, 0, NULL);
        
        // 2. Iniciar grabación
        mciSendStringA("record myaudio", NULL, 0, NULL);
        
        // 3. Esperar duración
        Sleep(durationSeconds * 1000);
        
        // 4. Detener y Guardar
        mciSendStringA("stop myaudio", NULL, 0, NULL);
        
        std::string saveCmd = "save myaudio \"" + outputPath + "\"";
        mciSendStringA(saveCmd.c_str(), NULL, 0, NULL);
        
        // 5. Cerrar
        mciSendStringA("close myaudio", NULL, 0, NULL);
        
        return (GetFileAttributesA(outputPath.c_str()) != INVALID_FILE_ATTRIBUTES);
    }
}
