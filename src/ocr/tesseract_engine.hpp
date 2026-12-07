#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace Vektorix {

struct OcrResult {
    bool success = false;
    std::string text;
    std::string errorMessage;
};

class TesseractEngine {
public:
    static std::filesystem::path executablePath() {
        wchar_t configured[MAX_PATH] = {};
        const DWORD configuredLength = GetEnvironmentVariableW(
            L"VEKTORIX_TESSERACT_PATH", configured, MAX_PATH);
        if (configuredLength > 0) {
            if (configuredLength >= MAX_PATH)
                throw std::runtime_error("VEKTORIX_TESSERACT_PATH is too long.");
            std::filesystem::path path(configured);
            if (!std::filesystem::is_regular_file(path))
                throw std::runtime_error("File at VEKTORIX_TESSERACT_PATH not found.");
            return path;
        }

        wchar_t resolved[MAX_PATH] = {};
        const DWORD length = SearchPathW(nullptr, L"tesseract.exe", nullptr, MAX_PATH, resolved, nullptr);
        if (length > 0 && length < MAX_PATH) return std::filesystem::path(resolved);

        const wchar_t* installRoots[] = {L"ProgramFiles", L"ProgramFiles(x86)"};
        for (const wchar_t* rootName : installRoots) {
            wchar_t root[MAX_PATH] = {};
            const DWORD rootLength = GetEnvironmentVariableW(rootName, root, MAX_PATH);
            if (rootLength == 0 || rootLength >= MAX_PATH) continue;
            const std::filesystem::path candidate =
                std::filesystem::path(root) / L"Tesseract-OCR" / L"tesseract.exe";
            if (std::filesystem::is_regular_file(candidate)) return candidate;
        }
        return {};
    }

    static OcrResult recognize(const std::filesystem::path& imagePath,
                               const std::string& language = "eng") {
        OcrResult result;
        if (language.empty() || language.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ+-") !=
                                    std::string::npos) {
            result.errorMessage = "Invalid OCR language code.";
            return result;
        }
        std::filesystem::path executable;
        try {
            executable = executablePath();
        } catch (const std::exception& error) {
            result.errorMessage = error.what();
            return result;
        }
        if (executable.empty()) {
            result.errorMessage =
                "Tesseract not found. Install Tesseract OCR or set VEKTORIX_TESSERACT_PATH.";
            return result;
        }
        if (!std::filesystem::is_regular_file(imagePath)) {
            result.errorMessage = "Image file not found.";
            return result;
        }
        static std::atomic<unsigned long> sequence{0};
        std::filesystem::path tempDir;
        try {
            std::error_code fsError;
            for (int attempt = 0; attempt < 8; ++attempt) {
                tempDir = std::filesystem::temp_directory_path() /
                    (L"vektorix_ocr_" + std::to_wstring(GetCurrentProcessId()) + L"_" +
                     std::to_wstring(sequence.fetch_add(1)));
                if (std::filesystem::create_directory(tempDir, fsError)) break;
                if (fsError && fsError != std::errc::file_exists) {
                    result.errorMessage = "Cannot create temporary OCR directory.";
                    return result;
                }
                fsError.clear();
                tempDir.clear();
            }
        } catch (const std::exception& error) {
            result.errorMessage = std::string("Failed to prepare temporary OCR file: ") + error.what();
            return result;
        }
        if (tempDir.empty()) {
            result.errorMessage = "Cannot create temporary OCR directory.";
            return result;
        }

        struct TempDirectory {
            std::filesystem::path path;
            ~TempDirectory() {
                std::error_code error;
                std::filesystem::remove_all(path, error);
            }
        } cleanup{tempDir};

        const std::filesystem::path outputBase = tempDir / L"recognized";
        const std::filesystem::path outputText = tempDir / L"recognized.txt";
        std::wstring command = quote(executable.wstring()) + L" " +
            quote(imagePath.wstring()) + L" " + quote(outputBase.wstring()) +
            L" -l " + widenAscii(language) + L" --psm 6";
        std::vector<wchar_t> mutableCommand(command.begin(), command.end());
        mutableCommand.push_back(L'\0');

        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(executable.c_str(), mutableCommand.data(), nullptr, nullptr, FALSE,
                            CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process)) {
            result.errorMessage = "Failed to launch Tesseract (Windows code " +
                                  std::to_string(GetLastError()) + ").";
            return result;
        }

        const DWORD waitResult = WaitForSingleObject(process.hProcess, 60000);
        if (waitResult == WAIT_TIMEOUT) {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, INFINITE);
            result.errorMessage = "OCR process timed out after 60 seconds.";
        } else if (waitResult != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, INFINITE);
            result.errorMessage = "Failed while waiting for OCR process.";
        } else {
            DWORD exitCode = 1;
            if (!GetExitCodeProcess(process.hProcess, &exitCode)) {
                result.errorMessage = "Unable to read OCR process status.";
            } else if (exitCode != 0) {
                result.errorMessage = "Tesseract failed to process image (exit code " +
                                      std::to_string(exitCode) + "). Check OCR language data.";
            } else {
                std::ifstream input(outputText, std::ios::binary);
                if (!input) {
                    result.errorMessage = "Tesseract did not produce a text file.";
                } else {
                    std::ostringstream text;
                    text << input.rdbuf();
                    result.text = text.str();
                    if (result.text.empty()) {
                        result.errorMessage = "No text was recognized from the image.";
                    } else {
                        result.success = true;
                    }
                }
            }
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
        return result;
    }

private:
    static std::wstring quote(const std::wstring& argument) {
        std::wstring quoted = L"\"";
        std::size_t backslashes = 0;
        for (wchar_t ch : argument) {
            if (ch == L'\\') {
                ++backslashes;
            } else if (ch == L'"') {
                quoted.append(backslashes * 2 + 1, L'\\');
                quoted += ch;
                backslashes = 0;
            } else {
                quoted.append(backslashes, L'\\');
                quoted += ch;
                backslashes = 0;
            }
        }
        quoted.append(backslashes * 2, L'\\');
        quoted += L'"';
        return quoted;
    }

    static std::wstring widenAscii(const std::string& value) {
        return std::wstring(value.begin(), value.end());
    }
};

} // namespace Vektorix
