#include "Screen.h"

#include <cstdint>
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <vector>
#include <string>

#pragma comment(lib, "gdiplus.lib")

using namespace Gdiplus;

namespace Screen {

    // 1. Buscador de Codificadores (JPEG, PNG, etc)
    int GetEncoderClsid(const WCHAR* format, CLSID* pClsid) {
        UINT num = 0, size = 0;
        GetImageEncodersSize(&num, &size);
        if (size == 0) return -1;
        ImageCodecInfo* pImageCodecInfo = (ImageCodecInfo*)(malloc(size));
        if (pImageCodecInfo == NULL) return -1;
        GetImageEncoders(num, size, pImageCodecInfo);
        for (UINT j = 0; j < num; ++j) {
            if (wcscmp(pImageCodecInfo[j].MimeType, format) == 0) {
                *pClsid = pImageCodecInfo[j].Clsid;
                free(pImageCodecInfo);
                return j;
            }
        }
        free(pImageCodecInfo);
        return -1;
    }

    // 2. Implementación de IStream para guardar en RAM (std::vector)
    struct MemoryStream : IStream {
        std::vector<char>& buffer;
        MemoryStream(std::vector<char>& b) : buffer(b) {}

        // Único método realmente necesario para GDI+ Save
        HRESULT STDMETHODCALLTYPE Write(const void* pv, ULONG cb, ULONG* pcbWritten) override {
            if (pv == nullptr) return E_POINTER;
            const char* ptr = (const char*)pv;
            buffer.insert(buffer.end(), ptr, ptr + cb);
            if (pcbWritten) *pcbWritten = cb;
            return S_OK;
        }

        // Implementaciones obligatorias de la interfaz (vacías)
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
            if (riid == IID_IUnknown || riid == IID_IStream) {
                *ppvObject = static_cast<IStream*>(this);
                return S_OK;
            }
            *ppvObject = nullptr;
            return E_NOINTERFACE;
        }

        ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
        ULONG STDMETHODCALLTYPE Release() override { return 1; }
        HRESULT STDMETHODCALLTYPE Read(void*, ULONG, ULONG*) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Seek(LARGE_INTEGER, DWORD, ULARGE_INTEGER*) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE SetSize(ULARGE_INTEGER) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE CopyTo(IStream*, ULARGE_INTEGER, ULARGE_INTEGER*, ULARGE_INTEGER*) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Commit(DWORD) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Revert() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE LockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE UnlockRegion(ULARGE_INTEGER, ULARGE_INTEGER, DWORD) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Stat(STATSTG*, DWORD) override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE Clone(IStream**) override { return E_NOTIMPL; }
    };

    // 3. Captura Estática (Comando: screenshot)
    bool Capture(const std::string& filePath) {
        SetProcessDPIAware();
        GdiplusStartupInput gdiInput;
        ULONG_PTR gdiToken;
        GdiplusStartup(&gdiToken, &gdiInput, NULL);

        int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
        int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        int h = GetSystemMetrics(SM_CYVIRTUALSCREEN);

        HDC hdcSrc = GetDC(NULL);
        HDC hdcMem = CreateCompatibleDC(hdcSrc);
        HBITMAP hBmp = CreateCompatibleBitmap(hdcSrc, w, h);
        SelectObject(hdcMem, hBmp);

        BitBlt(hdcMem, 0, 0, w, h, hdcSrc, x, y, SRCCOPY);

        Bitmap* bmp = new Bitmap(hBmp, NULL);
        CLSID clsid;
        GetEncoderClsid(L"image/jpeg", &clsid);

        std::wstring wpath(filePath.begin(), filePath.end());
        Status s = bmp->Save(wpath.c_str(), &clsid, NULL);

        delete bmp;
        DeleteObject(hBmp);
        DeleteDC(hdcMem);
        ReleaseDC(NULL, hdcSrc);
        GdiplusShutdown(gdiToken);
        return (s == Ok);
    }

    // 4. Streaming en Tiempo Real (Comando: screen)
    void StartStream(SOCKET videoSocket) {
        SetProcessDPIAware();
        GdiplusStartupInput gdiInput;
        ULONG_PTR gdiToken;
        GdiplusStartup(&gdiToken, &gdiInput, NULL);

        CLSID clsid;
        GetEncoderClsid(L"image/jpeg", &clsid);

        // Calidad 60 para fluidez
        EncoderParameters params;
        params.Count = 1;
        params.Parameter[0].Guid = EncoderQuality;
        params.Parameter[0].Type = EncoderParameterValueTypeLong;
        params.Parameter[0].NumberOfValues = 1;
        ULONG quality = 60;
        params.Parameter[0].Value = &quality;

        while (true) {
            int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
            int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
            int w = GetSystemMetrics(SM_CXVIRTUALSCREEN);
            int h = GetSystemMetrics(SM_CYVIRTUALSCREEN);

            HDC hdcSrc = GetDC(NULL);
            HDC hdcMem = CreateCompatibleDC(hdcSrc);
            HBITMAP hBmp = CreateCompatibleBitmap(hdcSrc, w, h);
            SelectObject(hdcMem, hBmp);

            BitBlt(hdcMem, 0, 0, w, h, hdcSrc, x, y, SRCCOPY);

            {
                Bitmap bmp(hBmp, NULL);
                std::vector<char> buffer;
                MemoryStream mStream(buffer);

                if (bmp.Save(&mStream, &clsid, &params) == Ok) {
                    uint32_t size = htonl((uint32_t)buffer.size());
                    if (send(videoSocket, (const char*)&size, 4, 0) <= 0) {
                        DeleteObject(hBmp); DeleteDC(hdcMem); ReleaseDC(NULL, hdcSrc);
                        break;
                    }
                    if (send(videoSocket, buffer.data(), (int)buffer.size(), 0) <= 0) {
                        DeleteObject(hBmp); DeleteDC(hdcMem); ReleaseDC(NULL, hdcSrc);
                        break;
                    }
                }
            }

            DeleteObject(hBmp);
            DeleteDC(hdcMem);
            ReleaseDC(NULL, hdcSrc);
            Sleep(50); // ~20 FPS
        }

        closesocket(videoSocket);
        GdiplusShutdown(gdiToken);
    }
}