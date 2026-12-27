#include "screenshot.h"
#include "config.h"
#include "text_util.h"

#include <shlobj.h>

#include <cstdint>
#include <cstdio>
#include <deque>
#include <mutex>
#include <vector>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include "third_party/stb_image_write.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace screenshot
{

namespace
{
    using namespace flvm_d3d8;

    constexpr size_t kMaxQueued = 4; // a 4K picture needs about 25 MB until it is written

    struct Image
    {
        int Width  = 0;
        int Height = 0;
        std::vector<uint8_t> Rgb;
        SYSTEMTIME Time{};
    };

    // Shared with the writer thread. Deliberately never freed: Windows ends that thread at an
    // arbitrary point on process exit, so no destructor may touch this afterwards.
    struct Shared
    {
        std::mutex         Lock;
        std::deque<Image>  Jobs;
        std::deque<Result> Done;
        size_t             InFlight = 0;
        HANDLE             Wake     = nullptr;
    };

    Shared& State()
    {
        static Shared* s = new Shared;
        return *s;
    }

    // -----------------------------------------------------------------------
    // Reading the picture back from Direct3D 8
    // -----------------------------------------------------------------------
    struct SurfacePtr
    {
        IDirect3DSurface8* p = nullptr;
        ~SurfacePtr() { if (p) Surf_Release(p); }
        SurfacePtr() = default;
        SurfacePtr(const SurfacePtr&) = delete;
        SurfacePtr& operator=(const SurfacePtr&) = delete;
    };

    uint8_t Expand5(uint32_t v) { return static_cast<uint8_t>((v << 3) | (v >> 2)); }
    uint8_t Expand6(uint32_t v) { return static_cast<uint8_t>((v << 2) | (v >> 4)); }

    bool ConvertRow(const uint8_t* src, uint8_t* dst, int width, UINT format)
    {
        switch (format)
        {
        case D3DFMT_A8R8G8B8:
        case D3DFMT_X8R8G8B8:
            for (int x = 0; x < width; ++x, src += 4, dst += 3)
            {
                dst[0] = src[2];
                dst[1] = src[1];
                dst[2] = src[0];
            }
            return true;
        case D3DFMT_R5G6B5:
        case D3DFMT_X1R5G5B5:
        case D3DFMT_A1R5G5B5:
            for (int x = 0; x < width; ++x, src += 2, dst += 3)
            {
                uint32_t v = static_cast<uint32_t>(src[0] | (src[1] << 8));
                bool is565 = (format == D3DFMT_R5G6B5);
                dst[0] = Expand5((v >> (is565 ? 11 : 10)) & 31u);
                dst[1] = is565 ? Expand6((v >> 5) & 63u) : Expand5((v >> 5) & 31u);
                dst[2] = Expand5(v & 31u);
            }
            return true;
        default:
            return false;
        }
    }

    bool ReadSurface(IDirect3DSurface8* surf, const D3DSURFACE_DESC& desc, Image& out)
    {
        D3DLOCKED_RECT lr{};
        if (FAILED(Surf_LockRect(surf, &lr, nullptr, D3DLOCK_READONLY)) || !lr.pBits) return false;

        out.Width  = static_cast<int>(desc.Width);
        out.Height = static_cast<int>(desc.Height);
        out.Rgb.resize(static_cast<size_t>(out.Width) * static_cast<size_t>(out.Height) * 3);
        bool ok = true;
        for (int y = 0; ok && y < out.Height; ++y)
        {
            const uint8_t* src = static_cast<const uint8_t*>(lr.pBits) + y * lr.Pitch;
            ok = ConvertRow(src, out.Rgb.data() + static_cast<size_t>(y) * static_cast<size_t>(out.Width) * 3,
                            out.Width, desc.Format);
        }
        Surf_UnlockRect(surf);
        return ok;
    }

    bool ReadRenderTarget(IDirect3DDevice8* dev, Image& out)
    {
        SurfacePtr target;
        if (FAILED(Dev_GetRenderTarget(dev, &target.p)) || !target.p) return false;
        D3DSURFACE_DESC desc{};
        if (FAILED(Surf_GetDesc(target.p, &desc))) return false;

        SurfacePtr readable;
        if (FAILED(Dev_CreateImageSurface(dev, desc.Width, desc.Height, desc.Format, &readable.p)) || !readable.p)
            return false;

        if (desc.MultiSampleType == 0 && SUCCEEDED(Dev_CopyRects(dev, target.p, readable.p)))
            return ReadSurface(readable.p, desc, out);

        // Antialiased targets cannot be read directly: resolve into a plain one first.
        SurfacePtr plain;
        if (FAILED(Dev_CreateRenderTarget(dev, desc.Width, desc.Height, desc.Format, 0, FALSE, &plain.p)) || !plain.p)
            return false;
        return SUCCEEDED(Dev_CopyRects(dev, target.p, plain.p)) &&
               SUCCEEDED(Dev_CopyRects(dev, plain.p, readable.p)) &&
               ReadSurface(readable.p, desc, out);
    }

    // -----------------------------------------------------------------------
    // Writing PNG files
    // -----------------------------------------------------------------------
    bool IsAbsolute(const std::wstring& p)
    {
        return p.size() >= 2 && (p[1] == L':' || (p[0] == L'\\' && p[1] == L'\\'));
    }

    bool MakeFolder(const std::wstring& dir)
    {
        int rc = SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
        return rc == ERROR_SUCCESS || rc == ERROR_ALREADY_EXISTS || rc == ERROR_FILE_EXISTS;
    }

    // Configured folder first, then <Freelancer>\SCREENSHOTS, then the user's documents
    // (Freelancer often sits below "Program Files", where normal users may not write).
    std::vector<std::wstring> CandidateFolders()
    {
        std::vector<std::wstring> dirs;
        std::wstring exe = text_util::ToWide(config::GetDllDirectory(), CP_ACP);
        auto add = [&](const std::wstring& dir)
        {
            std::wstring full = IsAbsolute(dir) ? dir : exe + L"\\" + dir;
            wchar_t clean[MAX_PATH] = {}; // resolves "..", which SHCreateDirectoryEx rejects
            DWORD n = GetFullPathNameW(full.c_str(), MAX_PATH, clean, nullptr);
            if (n > 0 && n < MAX_PATH) dirs.emplace_back(clean);
        };
        if (!config::g_cfg.ScreenshotDir.empty())
            add(text_util::ToWide(config::g_cfg.ScreenshotDir, CP_ACP));
        add(L"..\\SCREENSHOTS");
        wchar_t docs[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, docs)))
            add(std::wstring(docs) + L"\\My Games\\Freelancer\\Screenshots");
        return dirs;
    }

    void AppendBytes(void* context, void* data, int size)
    {
        auto* out = static_cast<std::vector<uint8_t>*>(context);
        auto* p   = static_cast<const uint8_t*>(data);
        out->insert(out->end(), p, p + size);
    }

    bool WriteFileBytes(const std::wstring& path, const std::vector<uint8_t>& data)
    {
        HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        bool ok = WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) &&
                  written == data.size();
        CloseHandle(f);
        if (!ok) DeleteFileW(path.c_str());
        return ok;
    }

    Result Save(const Image& img)
    {
        Result res;
        std::vector<uint8_t> png;
        if (!stbi_write_png_to_func(&AppendBytes, &png, img.Width, img.Height, 3, img.Rgb.data(), img.Width * 3) ||
            png.empty())
            return res;

        const SYSTEMTIME& t = img.Time;
        wchar_t name[80];
        std::swprintf(name, 80, L"Freelancer %04d-%02d-%02d %02d-%02d-%02d_%03d.png",
                      t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        for (const auto& dir : CandidateFolders())
        {
            if (MakeFolder(dir) && WriteFileBytes(dir + L"\\" + name, png))
            {
                res.Ok = true;
                res.FileName = name;
                break;
            }
        }
        return res;
    }

    DWORD WINAPI WriterThread(void*)
    {
        Shared& s = State();
        for (;;)
        {
            WaitForSingleObject(s.Wake, INFINITE);
            for (;;)
            {
                Image img;
                {
                    std::lock_guard<std::mutex> lock(s.Lock);
                    if (s.Jobs.empty()) break;
                    img = std::move(s.Jobs.front());
                    s.Jobs.pop_front();
                }
                Result r = Save(img);
                std::lock_guard<std::mutex> lock(s.Lock);
                --s.InFlight;
                s.Done.push_back(std::move(r));
            }
        }
    }

    bool EnsureWriter()
    {
        Shared& s = State();
        if (s.Wake) return true;
        HANDLE wake = CreateEventA(nullptr, FALSE, FALSE, nullptr);
        if (!wake) return false;
        s.Wake = wake;
        config::PinModule();
        HANDLE t = CreateThread(nullptr, 0, &WriterThread, nullptr, 0, nullptr);
        if (!t)
        {
            CloseHandle(wake);
            s.Wake = nullptr;
            return false;
        }
        SetThreadPriority(t, THREAD_PRIORITY_BELOW_NORMAL);
        CloseHandle(t);
        return true;
    }
} // namespace

bool Capture(IDirect3DDevice8* dev)
{
    if (!dev || !EnsureWriter()) return false;
    Shared& s = State();
    {
        std::lock_guard<std::mutex> lock(s.Lock);
        if (s.InFlight >= kMaxQueued) return false;
    }

    Image img;
    GetLocalTime(&img.Time);
    if (!ReadRenderTarget(dev, img)) return false;

    {
        std::lock_guard<std::mutex> lock(s.Lock);
        s.Jobs.push_back(std::move(img));
        ++s.InFlight;
    }
    SetEvent(s.Wake);
    return true;
}

bool PopResult(Result& out)
{
    Shared& s = State();
    std::lock_guard<std::mutex> lock(s.Lock);
    if (s.Done.empty()) return false;
    out = std::move(s.Done.front());
    s.Done.pop_front();
    return true;
}

} // namespace screenshot
