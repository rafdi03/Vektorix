#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <wincodec.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace Vektorix {

struct RgbaImage {
    UINT width = 0;
    UINT height = 0;
    std::vector<std::uint8_t> pixels;
};

struct WicReleaser {
    template <typename T>
    void operator()(T* value) const {
        if (value) value->Release();
    }
};

inline std::filesystem::path chooseImageFile() {
    wchar_t fileName[MAX_PATH] = {};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.lpstrFile = fileName;
    dialog.nMaxFile = MAX_PATH;
    dialog.lpstrFilter = L"Image files\0*.png;*.jpg;*.jpeg;*.bmp;*.tif;*.tiff\0All files\0*.*\0";
    dialog.nFilterIndex = 1;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    dialog.lpstrTitle = L"Choose an equation image";

    if (!GetOpenFileNameW(&dialog)) {
        const DWORD error = CommDlgExtendedError();
        if (error != 0) throw std::runtime_error("Dialog pemilihan gambar gagal.");
        return {};
    }
    return std::filesystem::path(fileName);
}

inline RgbaImage loadRgbaImage(const std::filesystem::path& path) {
    const HRESULT initResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool shouldUninitialize = SUCCEEDED(initResult);
    if (FAILED(initResult) && initResult != RPC_E_CHANGED_MODE)
        throw std::runtime_error("Inisialisasi Windows Imaging Component gagal.");

    struct ComCleanup {
        bool uninitialize;
        ~ComCleanup() { if (uninitialize) CoUninitialize(); }
    } cleanup{shouldUninitialize};

    IWICImagingFactory* factoryRaw = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&factoryRaw));
    std::unique_ptr<IWICImagingFactory, WicReleaser> factory(factoryRaw);
    IWICBitmapDecoder* decoderRaw = nullptr;
    if (SUCCEEDED(hr)) {
        hr = factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                WICDecodeMetadataCacheOnLoad, &decoderRaw);
    }
    std::unique_ptr<IWICBitmapDecoder, WicReleaser> decoder(decoderRaw);
    IWICBitmapFrameDecode* frameRaw = nullptr;
    if (SUCCEEDED(hr)) hr = decoder->GetFrame(0, &frameRaw);
    std::unique_ptr<IWICBitmapFrameDecode, WicReleaser> frame(frameRaw);

    UINT width = 0, height = 0;
    if (SUCCEEDED(hr)) hr = frame->GetSize(&width, &height);
    if (SUCCEEDED(hr) && (width == 0 || height == 0 ||
        static_cast<std::uint64_t>(width) * height > 80000000ULL)) {
        throw std::runtime_error("Ukuran gambar tidak valid atau terlalu besar (maks 80 megapiksel).");
    }
    IWICFormatConverter* converterRaw = nullptr;
    if (SUCCEEDED(hr)) hr = factory->CreateFormatConverter(&converterRaw);
    std::unique_ptr<IWICFormatConverter, WicReleaser> converter(converterRaw);
    if (SUCCEEDED(hr)) {
        hr = converter->Initialize(frame.get(), GUID_WICPixelFormat32bppRGBA,
                                  WICBitmapDitherTypeNone, nullptr, 0.0,
                                  WICBitmapPaletteTypeCustom);
    }

    RgbaImage image;
    if (SUCCEEDED(hr)) {
        image.width = width;
        image.height = height;
        image.pixels.resize(static_cast<std::size_t>(width) * height * 4);
        hr = converter->CopyPixels(nullptr, width * 4,
                                   static_cast<UINT>(image.pixels.size()), image.pixels.data());
    }
    if (FAILED(hr)) throw std::runtime_error("Gagal membaca atau mendekode file gambar.");
    return image;
}

inline std::string imagePathToUtf8(const std::filesystem::path& path) {
    if (path.empty()) return {};
    const std::wstring wide = path.wstring();
    const int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return {};
    std::string utf8(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, utf8.data(), size, nullptr, nullptr);
    utf8.pop_back();
    return utf8;
}

} // namespace Vektorix
