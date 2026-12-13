#define UNICODE
#define _UNICODE
#include <windows.h>
#include <compressapi.h>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <vector>
#include <string>

namespace fs = std::filesystem;

static void appendBytes(std::vector<uint8_t>& buf, const void* p, size_t n) {
    const uint8_t* b = static_cast<const uint8_t*>(p);
    buf.insert(buf.end(), b, b + n);
}

int wmain(int argc, wchar_t** argv) {
    if (argc != 3) {
        fwprintf(stderr, L"usage: pack.exe <dist_dir> <out_bin>\n");
        return 1;
    }
    fs::path root = argv[1];
    fs::path outPath = argv[2];

    std::vector<fs::path> files;
    for (auto& e : fs::recursive_directory_iterator(root)) {
        if (e.is_regular_file() && e.path().filename() != L"gdhe.log") files.push_back(e.path());
    }

    std::vector<uint8_t> raw;
    uint32_t count = static_cast<uint32_t>(files.size());
    appendBytes(raw, &count, sizeof(count));

    for (auto& p : files) {
        std::wstring rel = fs::relative(p, root).wstring();
        uint32_t pathLen = static_cast<uint32_t>(rel.size());
        appendBytes(raw, &pathLen, sizeof(pathLen));
        appendBytes(raw, rel.data(), pathLen * sizeof(wchar_t));

        HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            fwprintf(stderr, L"failed to open %s\n", p.c_str());
            return 1;
        }
        LARGE_INTEGER sz{};
        GetFileSizeEx(h, &sz);
        uint32_t dataLen = static_cast<uint32_t>(sz.QuadPart);
        appendBytes(raw, &dataLen, sizeof(dataLen));
        size_t oldSize = raw.size();
        raw.resize(oldSize + dataLen);
        DWORD readBytes = 0;
        if (dataLen > 0 && (!ReadFile(h, raw.data() + oldSize, dataLen, &readBytes, nullptr) || readBytes != dataLen)) {
            CloseHandle(h);
            fwprintf(stderr, L"failed to read %s\n", p.c_str());
            return 1;
        }
        CloseHandle(h);
    }

    COMPRESSOR_HANDLE comp = nullptr;
    if (!CreateCompressor(COMPRESS_ALGORITHM_XPRESS_HUFF, nullptr, &comp)) {
        fwprintf(stderr, L"CreateCompressor failed: %lu\n", GetLastError());
        return 1;
    }

    SIZE_T compSize = 0;
    Compress(comp, raw.data(), raw.size(), nullptr, 0, &compSize);
    std::vector<uint8_t> compressed(compSize);
    if (!Compress(comp, raw.data(), raw.size(), compressed.data(), compressed.size(), &compSize)) {
        fwprintf(stderr, L"Compress failed: %lu\n", GetLastError());
        CloseCompressor(comp);
        return 1;
    }
    CloseCompressor(comp);
    compressed.resize(compSize);

    HANDLE out = CreateFileW(outPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE) {
        fwprintf(stderr, L"failed to create %s\n", outPath.c_str());
        return 1;
    }
    uint32_t magic = 0x45484447; // "GDHE"
    uint64_t rawLen = raw.size();
    uint64_t cmpLen = compressed.size();
    DWORD written = 0;
    WriteFile(out, &magic, sizeof(magic), &written, nullptr);
    WriteFile(out, &rawLen, sizeof(rawLen), &written, nullptr);
    WriteFile(out, &cmpLen, sizeof(cmpLen), &written, nullptr);
    WriteFile(out, compressed.data(), static_cast<DWORD>(compressed.size()), &written, nullptr);
    CloseHandle(out);

    wprintf(L"Packed %u files (%llu -> %llu bytes)\n", count, rawLen, cmpLen);
    return 0;
}
