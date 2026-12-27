#include "overlay_ui.h"
#include "video_mode.h"
#include "fl_addresses.h"
#include "soundtrack.h"
#include "config.h"
#include "i18n.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

namespace overlay_ui
{

namespace
{

struct Vertex2D
{
    float x, y, z, rhw;
    DWORD color;
    float u, v;
};

constexpr DWORD kVertexFvf = flvm_d3d8::D3DFVF_XYZRHW | flvm_d3d8::D3DFVF_DIFFUSE | flvm_d3d8::D3DFVF_TEX1;

struct HitBox
{
    int         x0, y0, x1, y1; // local panel coordinates
    const char* action;
    int         dir;
    int         index;
    bool        isDragBar;
    bool        disabled;
};

// Palette matching REM's videomode.rml & Freelancer's cyan/navy HUD
constexpr uint32_t kColBgPanel     = 0xEB091C29;
constexpr uint32_t kColBgCompact   = 0xDC091C29;
constexpr uint32_t kColBorder      = 0xFF397A9E;
constexpr uint32_t kColBorderInner = 0xFF1A4359;
constexpr uint32_t kColDivider     = 0xFF294255;
constexpr uint32_t kColTab         = 0xFF112D40;
constexpr uint32_t kColTabSelected = 0xFF205472;
constexpr uint32_t kColLaunch      = 0xFF1B5367;
constexpr uint32_t kColHover       = 0xFF34566A;
constexpr uint32_t kColQuestionBg  = 0xFF1A4257;
constexpr uint32_t kColCheckBorder = 0xFF7CCBE2;

constexpr uint32_t kTextHeading    = 0xFFE6F4FF;
constexpr uint32_t kTextBody       = 0xFFB4D7ED;
constexpr uint32_t kTextMuted      = 0xFF91AFC8;
constexpr uint32_t kTextArrow      = 0xFF94D8FF;
constexpr uint32_t kTextSelected   = 0xFF98E3FF;
constexpr uint32_t kTextOn         = 0xFF84E4BC;
constexpr uint32_t kTextHover      = 0xFFFFD080;
constexpr uint32_t kTextNote       = 0xFFFFBF78;
constexpr uint32_t kTextLaunch     = 0xFFA7F2FF;
constexpr uint32_t kTextSubtitle   = 0xFF89DEFA;
constexpr uint32_t kTextExit       = 0xFFF2B13C;

// One rasterized piece of UI and its texture. Sizes are in screen pixels.
struct Canvas
{
    int width  = 0;
    int height = 0;
    int texW   = 0;
    int texH   = 0;

    std::vector<uint32_t> pixels;

    flvm_d3d8::IDirect3DDevice8*  device  = nullptr;
    flvm_d3d8::IDirect3DTexture8* texture = nullptr;
};

// GDI text rasterization scratch surface and fonts, shared by all canvases
struct TextTools
{
    HDC       memDC   = nullptr;
    HBITMAP   dibBmp  = nullptr;
    HBITMAP   oldBmp  = nullptr;
    uint32_t* gdiBits = nullptr;
    int       gdiW    = 0;
    int       gdiH    = 0;

    HFONT fontHeading = nullptr;
    HFONT fontNormal  = nullptr;
    HFONT fontSmall   = nullptr;
    HFONT fontArrow   = nullptr;
    HFONT fontExit    = nullptr;
};

Canvas    g_panel;
Canvas    g_toast;
Canvas    g_editor; // keys and status while the points of a camera path are set
Canvas*   g_target = &g_panel; // the drawing helpers below paint here
TextTools g_text;

// All layout numbers in this file are logical units; the drawing helpers convert them.
float g_scale = 1.f;

int Px(int logical)
{
    return static_cast<int>(std::lround(static_cast<float>(logical) * g_scale));
}

std::vector<HitBox> g_hits;

int      g_savedX        = 16;
int      g_savedY        = 84;
int      g_panelX        = 16;
int      g_panelY        = 84;
int      g_panelW        = 0;
int      g_panelH        = 0;
bool     g_visibleNow    = false;
int      g_hoveredIdx    = -1;
uint32_t g_lastVersion   = 0;
int      g_lastHover     = -2;
bool     g_lastExitMode  = false;
bool     g_dirty         = true;
std::wstring g_toastText; // what the toast canvas currently shows
std::wstring g_editorText;

bool g_dragging     = false;
int  g_dragOffsetX  = 0;
int  g_dragOffsetY  = 0;

int NextPow2(int v)
{
    int p = 16;
    while (p < v && p < 2048) p <<= 1;
    return p;
}

// Wine and Proton replace "Segoe UI" with a serif font but always bring Tahoma along.
const wchar_t* PickFontFace()
{
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    bool wine = ntdll && GetProcAddress(ntdll, "wine_get_version");
    return wine ? L"Tahoma" : L"Segoe UI";
}

void DestroyFonts()
{
    for (HFONT* font : {&g_text.fontHeading, &g_text.fontNormal, &g_text.fontSmall, &g_text.fontArrow, &g_text.fontExit})
    {
        if (*font) DeleteObject(*font);
        *font = nullptr;
    }
}

void EnsureFonts()
{
    if (g_text.fontNormal) return;
    const wchar_t* face = PickFontFace();
    auto makeFont = [face](int height, int weight) -> HFONT
    {
        return CreateFontW(-Px(height), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, face);
    };
    g_text.fontHeading = makeFont(15, FW_SEMIBOLD);
    g_text.fontNormal  = makeFont(14, FW_NORMAL);
    g_text.fontSmall   = makeFont(12, FW_NORMAL);
    g_text.fontArrow   = makeFont(18, FW_BOLD);
    g_text.fontExit    = makeFont(18, FW_BOLD);
}

void DestroyGdi()
{
    if (g_text.memDC)
    {
        if (g_text.oldBmp) SelectObject(g_text.memDC, g_text.oldBmp);
        DeleteDC(g_text.memDC);
        g_text.memDC = nullptr;
        g_text.oldBmp = nullptr;
    }
    if (g_text.dibBmp)
    {
        DeleteObject(g_text.dibBmp);
        g_text.dibBmp = nullptr;
    }
    g_text.gdiBits = nullptr;
    g_text.gdiW = g_text.gdiH = 0;
}

void EnsureGdiSurface(int w, int h)
{
    if (g_text.memDC && g_text.gdiW >= w && g_text.gdiH >= h) return;
    DestroyGdi();
    int nw = std::max(w, 360);
    int nh = std::max(h, 520);

    HDC screen = GetDC(nullptr);
    g_text.memDC = CreateCompatibleDC(screen);
    ReleaseDC(nullptr, screen);
    if (!g_text.memDC) return;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = nw;
    bmi.bmiHeader.biHeight      = -nh; // top-down
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    g_text.dibBmp = CreateDIBSection(g_text.memDC, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!g_text.dibBmp || !bits)
    {
        DestroyGdi();
        return;
    }

    g_text.oldBmp  = static_cast<HBITMAP>(SelectObject(g_text.memDC, g_text.dibBmp));
    g_text.gdiBits = static_cast<uint32_t*>(bits);
    g_text.gdiW    = nw;
    g_text.gdiH    = nh;
    SetBkMode(g_text.memDC, TRANSPARENT);
    SetTextColor(g_text.memDC, RGB(255, 255, 255));
}

void ReleaseTexture(Canvas& cv)
{
    if (cv.texture)
    {
        flvm_d3d8::Tex_Release(cv.texture);
        cv.texture = nullptr;
    }
    cv.device = nullptr;
    cv.texW = cv.texH = 0;
}

// Software ARGB drawing helpers
inline uint32_t BlendPixel(uint32_t dst, uint32_t src, uint32_t alpha)
{
    if (alpha == 0) return dst;
    if (alpha >= 255) return (0xFFu << 24) | (src & 0x00FFFFFFu);
    uint32_t inv = 255u - alpha;
    uint32_t dr = (dst >> 16) & 0xFFu, dg = (dst >> 8) & 0xFFu, db = dst & 0xFFu, da = (dst >> 24) & 0xFFu;
    uint32_t sr = (src >> 16) & 0xFFu, sg = (src >> 8) & 0xFFu, sb = src & 0xFFu;
    uint32_t r = (sr * alpha + dr * inv) / 255u;
    uint32_t g = (sg * alpha + dg * inv) / 255u;
    uint32_t b = (sb * alpha + db * inv) / 255u;
    uint32_t a = alpha + (da * inv) / 255u;
    if (a > 255u) a = 255u;
    return (a << 24) | (r << 16) | (g << 8) | b;
}

void FillRectArgb(int x0, int y0, int x1, int y1, uint32_t argb)
{
    x0 = std::clamp(Px(x0), 0, g_target->width);
    x1 = std::clamp(Px(x1), 0, g_target->width);
    y0 = std::clamp(Px(y0), 0, g_target->height);
    y1 = std::clamp(Px(y1), 0, g_target->height);
    uint32_t a = (argb >> 24) & 0xFFu;
    for (int y = y0; y < y1; ++y)
    {
        uint32_t* row = g_target->pixels.data() + y * g_target->width;
        if (a == 255)
        {
            for (int x = x0; x < x1; ++x) row[x] = argb;
        }
        else
        {
            for (int x = x0; x < x1; ++x) row[x] = BlendPixel(row[x], argb, a);
        }
    }
}

void FillRectSolid(int x0, int y0, int x1, int y1, uint32_t argb)
{
    x0 = std::clamp(Px(x0), 0, g_target->width);
    x1 = std::clamp(Px(x1), 0, g_target->width);
    y0 = std::clamp(Px(y0), 0, g_target->height);
    y1 = std::clamp(Px(y1), 0, g_target->height);
    for (int y = y0; y < y1; ++y)
    {
        uint32_t* row = g_target->pixels.data() + y * g_target->width;
        for (int x = x0; x < x1; ++x) row[x] = argb;
    }
}

void StrokeRect(int x0, int y0, int x1, int y1, uint32_t argb)
{
    FillRectSolid(x0, y0, x1, y0 + 1, argb);
    FillRectSolid(x0, y1 - 1, x1, y1, argb);
    FillRectSolid(x0, y0, x0 + 1, y1, argb);
    FillRectSolid(x1 - 1, y0, x1, y1, argb);
}

void DrawTextBox(const wchar_t* text, int x0, int y0, int x1, int y1,
                 HFONT font, uint32_t argb, UINT flags)
{
    if (!text || !*text || !g_text.memDC || !g_text.gdiBits) return;
    x0 = Px(x0);
    y0 = Px(y0);
    x1 = Px(x1);
    y1 = Px(y1);
    int rx0 = std::clamp(x0, 0, g_target->width);
    int rx1 = std::clamp(x1, 0, g_target->width);
    int ry0 = std::clamp(y0, 0, g_target->height);
    int ry1 = std::clamp(y1, 0, g_target->height);
    if (rx1 <= rx0 || ry1 <= ry0) return;

    // Clear only the destination rectangle in the GDI scratch buffer
    for (int y = ry0; y < ry1; ++y)
        std::memset(g_text.gdiBits + y * g_text.gdiW + rx0, 0, static_cast<size_t>(rx1 - rx0) * 4);

    HGDIOBJ oldFont = SelectObject(g_text.memDC, font);
    RECT rc{x0, y0, x1, y1};
    DrawTextW(g_text.memDC, text, -1, &rc, flags | DT_NOPREFIX);
    SelectObject(g_text.memDC, oldFont);
    GdiFlush();

    uint32_t baseAlpha = (argb >> 24) & 0xFFu;
    for (int y = ry0; y < ry1; ++y)
    {
        const uint32_t* src = g_text.gdiBits + y * g_text.gdiW;
        uint32_t* dst = g_target->pixels.data() + y * g_target->width;
        for (int x = rx0; x < rx1; ++x)
        {
            uint32_t p = src[x];
            if (p == 0) continue;
            // Antialiased white text on black: use green channel as coverage
            uint32_t cov = (p >> 8) & 0xFFu;
            uint32_t a = (cov * baseAlpha) / 255u;
            if (a > 0) dst[x] = BlendPixel(dst[x], argb, a);
        }
    }
}

int AddHit(int x0, int y0, int x1, int y1, const char* action, int dir = 1, int index = 0,
           bool isDragBar = false, bool disabled = false)
{
    int id = static_cast<int>(g_hits.size());
    g_hits.push_back(HitBox{x0, y0, x1, y1, action, dir, index, isDragBar, disabled});
    return id;
}

bool IsHovered(int hitId)
{
    return hitId >= 0 && hitId == g_hoveredIdx && !g_hits[hitId].disabled;
}

void DrawButton(int x0, int y0, int x1, int y1, const wchar_t* label,
                HFONT font, uint32_t bg, uint32_t fg, const char* action,
                int dir = 1, int index = 0, UINT align = DT_CENTER | DT_VCENTER | DT_SINGLELINE,
                bool disabled = false)
{
    int id = AddHit(x0, y0, x1, y1, action, dir, index, false, disabled);
    bool hov = IsHovered(id);
    if (hov) FillRectArgb(x0, y0, x1, y1, kColHover);
    else if ((bg >> 24) != 0) FillRectArgb(x0, y0, x1, y1, bg);
    uint32_t col = disabled ? ((fg & 0x00FFFFFFu) | 0x7A000000u) : (hov ? kTextHover : fg);
    DrawTextBox(label, x0 + 4, y0, x1 - 4, y1, font, col, align);
}

void DrawSpinnerRow(int y, int pad, int w, const wchar_t* label, const wchar_t* value,
                    const char* action, bool locked = false)
{
    constexpr int kRowH = 30;
    uint32_t labelCol = locked ? 0x7AB4D7ED : kTextBody;
    uint32_t valCol   = locked ? 0x7AE6F4FF : kTextHeading;
    uint32_t arrCol   = locked ? 0x7A94D8FF : kTextArrow;

    DrawTextBox(label, pad, y, w - pad - 134, y + kRowH, g_text.fontNormal, labelCol,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    int xRight = w - pad;
    int xArrR  = xRight - 20;
    int xVal   = xArrR - 94;
    int xArrL  = xVal - 20;

    DrawButton(xArrL, y + 2, xVal, y + kRowH - 2, L"\u2039", g_text.fontArrow, 0, arrCol, action, -1, 0,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE, locked);
    DrawButton(xVal, y + 2, xArrR, y + kRowH - 2, value, g_text.fontNormal, 0, valCol, action, 1, 0,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE, locked);
    DrawButton(xArrR, y + 2, xRight, y + kRowH - 2, L"\u203A", g_text.fontArrow, 0, arrCol, action, 1, 0,
               DT_CENTER | DT_VCENTER | DT_SINGLELINE, locked);

    FillRectSolid(pad, y + kRowH - 1, w - pad, y + kRowH, kColDivider);
}

void DrawToggleRow(int y, int pad, int w, const wchar_t* label, bool state,
                   const char* action, bool locked = false)
{
    constexpr int kRowH = 30;
    const auto& S = i18n::Get(config::g_cfg.Language);
    int id = AddHit(pad, y + 1, w - pad, y + kRowH - 1, action, 1, 0, false, locked);
    bool hov = IsHovered(id);
    if (hov) FillRectArgb(pad, y + 1, w - pad, y + kRowH - 1, kColHover);

    uint32_t labelCol = locked ? 0x7AB4D7ED : (hov ? kTextHover : kTextBody);
    uint32_t valCol   = locked ? 0x7AB4D7ED : (hov ? kTextHover : (state ? kTextOn : kTextMuted));

    DrawTextBox(label, pad + 2, y, w - pad - 54, y + kRowH, g_text.fontNormal, labelCol,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawTextBox(state ? S.On : S.Off, w - pad - 54, y, w - pad - 4, y + kRowH, g_text.fontNormal, valCol,
                DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    FillRectSolid(pad, y + kRowH - 1, w - pad, y + kRowH, kColDivider);
}

// Layout metrics
constexpr int kCompactW     = 112;
constexpr int kCompactH     = 88;
constexpr int kExpandedW    = 312;
constexpr int kPanelPad     = 14;
constexpr int kRowH         = 30;
constexpr int kExitBtnX     = 24;
constexpr int kExitBtnY     = 44;
constexpr int kExitBtnW     = 38;
constexpr int kExitBtnH     = 36;

// A camera path in space has nothing to smooth, it is smooth already
bool ShowsSmoothing(const video_mode::UiState& st)
{
    return st.Mode != video_mode::PathView || st.AttachShip;
}

// Compute total height of the expanded settings panel for the active view
int ComputeExpandedHeight(const video_mode::UiState& st)
{
    int h = 10 + 32; // top padding + title bar
    if (st.HelpOpen)
        return h + 324 + 28 + 14;

    if (st.PickerOpen)
    {
        const auto& tracks = soundtrack::Tracks();
        int rowsOnPage = std::min(8, std::max(0, static_cast<int>(tracks.size()) - st.Page * 8));
        return h + kRowH + 26 + rowsOnPage * 26 + 10 + 30 + 12;
    }

    h += 34; // tabs row
    if (st.Tab == video_mode::TabCamera)
    {
        h += kRowH; // Keep cockpit / ship without HUD
        if (!st.Natural)
        {
            h += kRowH; // Camera mode
            if (st.Mode == video_mode::NpcView) h += 22;
            if (st.Mode == video_mode::ChaseView || st.Mode == video_mode::NpcView)
                h += kRowH * 4; // Viewpoint, Distance, Elevation, Orbit speed
            if (st.Mode == video_mode::FreeView)
                h += kRowH * 2 + 40; // Attached to, Look at, keys
            if (st.Mode == video_mode::PathView)
                h += kRowH * 6 + 36 * 2; // Path, Duration, Attached to, Look at, 2 toggles, 2 rows of buttons
            if (ShowsSmoothing(st)) h += kRowH;
        }
        h += kRowH; // Ship lights
    }
    else if (st.Tab == video_mode::TabAudio)
    {
        h += kRowH * 2 + 24 + 34;
    }
    else if (st.Tab == video_mode::TabCapture)
    {
        h += 36 + kRowH + 26;
    }
    else // TabFlight
    {
        if (!st.SinglePlayer) h += 22;
        h += kRowH * 7;
    }

    if (st.NpcLost) h += 22;
    return h + 8 + 34 + 18 + 10; // launch button + Esc hint + bottom pad
}

void BeginCanvas(Canvas& cv, int width, int height, uint32_t bgColor)
{
    g_target  = &cv;
    cv.width  = Px(width);
    cv.height = Px(height);
    cv.pixels.assign(static_cast<size_t>(cv.width) * static_cast<size_t>(cv.height), bgColor);
    EnsureGdiSurface(cv.width, cv.height);
    StrokeRect(0, 0, width, height, kColBorder);
    StrokeRect(1, 1, width - 1, height - 1, kColBorderInner);
}

void BeginPanelCanvas(int width, int height, uint32_t bgColor)
{
    BeginCanvas(g_panel, width, height, bgColor);
    g_panelW = g_panel.width;
    g_panelH = g_panel.height;
}

void RenderExitButton()
{
    g_panelX = Px(kExitBtnX);
    g_panelY = Px(kExitBtnY);
    BeginPanelCanvas(kExitBtnW, kExitBtnH, kColBgCompact);
    DrawButton(2, 2, kExitBtnW - 2, kExitBtnH - 2, L"X", g_text.fontExit, 0, kTextExit, "stop");
}

void RenderCompactCard(int surfW, int surfH, const video_mode::UiState& st, const i18n::Strings& S)
{
    g_panelX = std::clamp(g_savedX, 0, std::max(0, surfW - Px(kCompactW)));
    g_panelY = std::clamp(g_savedY, 0, std::max(0, surfH - Px(kCompactH)));
    BeginPanelCanvas(kCompactW, kCompactH, kColBgCompact);
    DrawButton(6, 6, kCompactW - 6, 32, S.Video, g_text.fontHeading, 0, kTextHeading, "start");
    FillRectSolid(8, 33, kCompactW - 8, 34, kColDivider);
    DrawButton(6, 35, kCompactW - 6, 57, S.Settings, g_text.fontSmall, 0, kTextMuted, "panel");
    FillRectSolid(8, 58, kCompactW - 8, 59, kColDivider);
    DrawButton(6, 60, kCompactW - 6, kCompactH - 5, L"Screenshot", g_text.fontSmall, 0, kTextMuted, "photo");
    if (st.ObsEnabled) // connection to OBS at a glance
        FillRectSolid(kCompactW - 17, 16, kCompactW - 10, 23, st.ObsGood ? kTextOn : kTextNote);
}

void RenderHelpView(int y, const i18n::Strings& S)
{
    auto drawBlock = [&](const wchar_t* head, const wchar_t* t1, const wchar_t* t2)
    {
        DrawTextBox(head, kPanelPad, y, kExpandedW - kPanelPad, y + 20, g_text.fontHeading, kTextSubtitle,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        y += 22;
        DrawTextBox(t1, kPanelPad, y, kExpandedW - kPanelPad, y + 42, g_text.fontSmall, kTextBody,
                    DT_LEFT | DT_WORDBREAK);
        y += 42;
        DrawTextBox(t2, kPanelPad, y, kExpandedW - kPanelPad, y + 42, g_text.fontSmall, kTextBody,
                    DT_LEFT | DT_WORDBREAK);
        y += 44;
    };
    drawBlock(S.HelpCamHead, S.HelpCam1, S.HelpCam2);
    drawBlock(S.HelpCruiseHead, S.HelpCruise1, S.HelpCruise2);
    drawBlock(S.HelpSoundHead, S.HelpSound1, S.HelpSound2);
    DrawButton(kPanelPad, y, kExpandedW - kPanelPad, y + 28, S.Back, g_text.fontHeading, kColLaunch, kTextLaunch, "help");
}

void RenderSoundtrackPicker(int y, const video_mode::UiState& st, const i18n::Strings& S)
{
    DrawTextBox(S.Soundtrack, kPanelPad, y, kExpandedW - kPanelPad - 110, y + kRowH, g_text.fontHeading, kTextHeading,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    DrawButton(kExpandedW - kPanelPad - 108, y + 2, kExpandedW - kPanelPad - 86, y + kRowH - 2,
               L"\u2039", g_text.fontArrow, 0, kTextArrow, "page", -1);
    DrawTextBox(st.PagesText.c_str(), kExpandedW - kPanelPad - 86, y, kExpandedW - kPanelPad - 22, y + kRowH,
                g_text.fontNormal, kTextHeading, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawButton(kExpandedW - kPanelPad - 22, y + 2, kExpandedW - kPanelPad, y + kRowH - 2,
               L"\u203A", g_text.fontArrow, 0, kTextArrow, "page", 1);
    FillRectSolid(kPanelPad, y + kRowH - 1, kExpandedW - kPanelPad, y + kRowH, kColDivider);
    y += kRowH;

    DrawButton(kPanelPad, y, kExpandedW - kPanelPad, y + 25, S.SystemDefault, g_text.fontNormal,
               st.Track == 0 ? kColTabSelected : 0, kTextOn, "track_default", 1, 0,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    FillRectSolid(kPanelPad, y + 25, kExpandedW - kPanelPad, y + 26, kColDivider);
    y += 26;

    const auto& tracks = soundtrack::Tracks();
    for (int i = 0; i < 8; ++i)
    {
        int idx = st.Page * 8 + i;
        if (idx >= static_cast<int>(tracks.size())) break;
        bool sel = (st.Track == idx + 1);
        DrawButton(kPanelPad, y, kExpandedW - kPanelPad, y + 25, tracks[idx].Label.c_str(), g_text.fontNormal,
                   sel ? kColTabSelected : 0, sel ? kTextSelected : kTextBody, "track", 1, i,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        FillRectSolid(kPanelPad, y + 25, kExpandedW - kPanelPad, y + 26, kColDivider);
        y += 26;
    }
    y += 10;
    DrawButton(kPanelPad, y, kExpandedW - kPanelPad, y + 28, S.Back, g_text.fontHeading, kColLaunch, kTextLaunch, "picker");
}

int RenderAttachAndAim(int y, const video_mode::UiState& st, const i18n::Strings& S)
{
    DrawSpinnerRow(y, kPanelPad, kExpandedW, S.AttachedTo, st.AttachShip ? S.AttachShip : S.AttachSpace, "attach");
    y += kRowH;
    DrawSpinnerRow(y, kPanelPad, kExpandedW, S.LookAt, st.LookAtShip ? S.LookShip : S.LookOwn, "look_at");
    return y + kRowH;
}

int RenderFreeCamera(int y, const video_mode::UiState& st, const i18n::Strings& S)
{
    y = RenderAttachAndAim(y, st, S);
    for (const wchar_t* line : {S.FreeKeys1, S.FreeKeys2})
    {
        DrawTextBox(line, kPanelPad + 2, y + 2, kExpandedW - kPanelPad, y + 20, g_text.fontSmall, kTextMuted,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        y += 18;
    }
    return y + 4;
}

int RenderCameraPath(int y, const video_mode::UiState& st, const i18n::Strings& S)
{
    constexpr int kMiddle = kExpandedW / 2;
    bool empty = st.PathPoints == 0;

    DrawSpinnerRow(y, kPanelPad, kExpandedW, S.Path, st.PathText.c_str(), "path_slot");
    y += kRowH;
    DrawButton(kPanelPad, y + 4, kExpandedW - kPanelPad, y + 32, S.SetPoints, g_text.fontNormal,
               kColTabSelected, kTextSelected, "path_edit");
    y += 36;
    DrawSpinnerRow(y, kPanelPad, kExpandedW, S.Duration, st.PathTimeText.c_str(), "path_time");
    y += kRowH;
    y = RenderAttachAndAim(y, st, S);
    DrawToggleRow(y, kPanelPad, kExpandedW, S.SoftStartStop, st.PathSoft, "path_soft");
    y += kRowH;
    DrawToggleRow(y, kPanelPad, kExpandedW, S.EndVideoAfter, st.PathEndsVideo, "path_end");
    y += kRowH;
    DrawButton(kPanelPad, y + 4, kMiddle - 2, y + 32, S.Preview, g_text.fontNormal, kColTab, kTextBody,
               "path_preview", 1, 0, DT_CENTER | DT_VCENTER | DT_SINGLELINE, empty);
    DrawButton(kMiddle + 2, y + 4, kExpandedW - kPanelPad, y + 32, st.ConfirmDelete ? S.DeletePathSure : S.DeletePath,
               g_text.fontNormal, kColTab, st.ConfirmDelete ? kTextNote : kTextBody,
               "path_delete", 1, 0, DT_CENTER | DT_VCENTER | DT_SINGLELINE, empty);
    return y + 36;
}

int RenderCameraTab(int y, const video_mode::UiState& st, const i18n::Strings& S)
{
    int chkId = AddHit(kPanelPad, y + 2, kExpandedW - kPanelPad, y + kRowH - 2, "natural");
    bool hov = IsHovered(chkId);
    if (hov) FillRectArgb(kPanelPad, y + 2, kExpandedW - kPanelPad, y + kRowH - 2, kColHover);
    int bx0 = kPanelPad + 2, by0 = y + 7, bx1 = bx0 + 16, by1 = by0 + 16;
    if (st.Natural) FillRectArgb(bx0, by0, bx1, by1, kColTabSelected);
    StrokeRect(bx0, by0, bx1, by1, kColCheckBorder);
    if (st.Natural)
        DrawTextBox(L"X", bx0, by0 - 1, bx1, by1, g_text.fontSmall, kTextOn, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    DrawTextBox(S.KeepCockpit, bx1 + 8, y, kExpandedW - kPanelPad, y + kRowH, g_text.fontNormal,
                hov ? kTextHover : kTextBody, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    FillRectSolid(kPanelPad, y + kRowH - 1, kExpandedW - kPanelPad, y + kRowH, kColDivider);
    y += kRowH;

    if (!st.Natural)
    {
        int modeId = AddHit(kPanelPad, y + 1, kExpandedW - kPanelPad, y + kRowH - 1, "follow");
        bool mHov = IsHovered(modeId);
        if (mHov) FillRectArgb(kPanelPad, y + 1, kExpandedW - kPanelPad, y + kRowH - 1, kColHover);
        const wchar_t* modes[video_mode::ShotCount] = {S.ModePilot, S.ModeChase, S.ModeNpc, S.ModeFree, S.ModePath};
        const wchar_t* mTxt = modes[st.Mode];
        uint32_t mCol = mHov ? kTextHover : (st.Mode != video_mode::PilotView ? kTextOn : kTextHeading);
        DrawTextBox(S.CameraMode, kPanelPad + 2, y, kExpandedW - kPanelPad - 130, y + kRowH, g_text.fontNormal,
                    mHov ? kTextHover : kTextBody, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DrawTextBox(mTxt, kExpandedW - kPanelPad - 130, y, kExpandedW - kPanelPad - 4, y + kRowH, g_text.fontNormal, mCol,
                    DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        FillRectSolid(kPanelPad, y + kRowH - 1, kExpandedW - kPanelPad, y + kRowH, kColDivider);
        y += kRowH;

        if (st.Mode == video_mode::FreeView)      y = RenderFreeCamera(y, st, S);
        else if (st.Mode == video_mode::PathView) y = RenderCameraPath(y, st, S);
        else if (st.Mode != video_mode::PilotView)
        {
            if (st.Mode == video_mode::NpcView)
            {
                const wchar_t* npcTxt = !st.TargetName.empty() ? st.TargetName.c_str() : S.SelectNpc;
                uint32_t npcCol       = !st.TargetName.empty() ? kTextOn : kTextNote;
                DrawTextBox(npcTxt, kPanelPad + 2, y, kExpandedW - kPanelPad, y + 22, g_text.fontSmall, npcCol,
                            DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                y += 22;
            }
            DrawSpinnerRow(y, kPanelPad, kExpandedW, S.Viewpoint,  st.AngleText.c_str(),    "angle");     y += kRowH;
            DrawSpinnerRow(y, kPanelPad, kExpandedW, S.Distance,   st.DistanceText.c_str(), "distance");  y += kRowH;
            DrawSpinnerRow(y, kPanelPad, kExpandedW, S.Elevation,  st.HeightText.c_str(),   "height");    y += kRowH;
            DrawSpinnerRow(y, kPanelPad, kExpandedW, S.OrbitSpeed, st.SpinText.c_str(),     "spin");      y += kRowH;
        }
        if (ShowsSmoothing(st))
        {
            DrawSpinnerRow(y, kPanelPad, kExpandedW, S.Smoothing, st.SmoothText.c_str(), "smoothing");
            y += kRowH;
        }
    }

    DrawToggleRow(y, kPanelPad, kExpandedW, S.ShipLights, st.Lights, "lights");
    return y + kRowH;
}

int RenderAudioTab(int y, const video_mode::UiState& st, const i18n::Strings& S)
{
    DrawToggleRow(y, kPanelPad, kExpandedW, S.OwnShipSounds, st.Sound,   "sound");   y += kRowH;
    DrawToggleRow(y, kPanelPad, kExpandedW, S.NpcChatter,    st.Chatter, "chatter"); y += kRowH;
    DrawTextBox(S.Soundtrack, kPanelPad + 2, y + 4, kExpandedW - kPanelPad, y + 24, g_text.fontSmall, kTextSubtitle,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    y += 24;
    DrawButton(kPanelPad, y, kExpandedW - kPanelPad, y + 28, st.SongTitle.c_str(), g_text.fontNormal,
               kColTabSelected, kTextSelected, "picker", 1, 0,
               DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    return y + 34;
}

int RenderFlightTab(int y, const video_mode::UiState& st, const i18n::Strings& S)
{
    bool locked = !st.SinglePlayer;
    if (locked)
    {
        DrawTextBox(S.LockedMp, kPanelPad + 2, y, kExpandedW - kPanelPad, y + 22, g_text.fontSmall, kTextNote,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        y += 22;
    }
    DrawSpinnerRow(y, kPanelPad, kExpandedW, S.CruiseSpeed,    st.SpeedText.c_str(),    "speed",    locked); y += kRowH;
    DrawSpinnerRow(y, kPanelPad, kExpandedW, S.TurnRate,       st.RateText.c_str(),     "rate",     locked); y += kRowH;
    DrawSpinnerRow(y, kPanelPad, kExpandedW, S.SideStrafe,     st.SideText.c_str(),     "side",     locked); y += kRowH;
    DrawSpinnerRow(y, kPanelPad, kExpandedW, S.VerticalStrafe, st.VerticalText.c_str(), "vertical", locked); y += kRowH;
    DrawToggleRow (y, kPanelPad, kExpandedW, S.NpcStealth,     st.Hidden,               "hidden",   locked); y += kRowH;
    DrawToggleRow (y, kPanelPad, kExpandedW, S.GhostMode,      st.Ghost,                "ghost",    locked); y += kRowH;
    DrawToggleRow (y, kPanelPad, kExpandedW, S.GodMode,        st.God,                  "god",      locked); y += kRowH;
    return y;
}

int RenderCaptureTab(int y, const video_mode::UiState& st, const i18n::Strings& S)
{
    DrawButton(kPanelPad, y, kExpandedW - kPanelPad, y + 28, S.TakeShot, g_text.fontNormal,
               kColTabSelected, kTextSelected, "photo");
    y += 36;
    DrawToggleRow(y, kPanelPad, kExpandedW, S.RecordObs, st.ObsEnabled, "obs");
    y += kRowH;
    uint32_t col = !st.ObsEnabled ? kTextMuted : (st.ObsGood ? kTextOn : kTextNote);
    DrawTextBox(st.ObsText.c_str(), kPanelPad + 2, y + 2, kExpandedW - kPanelPad, y + 24, g_text.fontSmall, col,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    return y + 26;
}

// Compute layout height, build hitboxes, and rasterize the active overlay into g_target->pixels
void RebuildPanel()
{
    EnsureFonts();
    g_hits.clear();

    const auto& st = video_mode::GetUiState();
    const auto& S  = i18n::Get(config::g_cfg.Language);

    if (video_mode::Recording())
    {
        RenderExitButton();
        return;
    }

    int surfW = std::max(640, fl::GetSurfaceWidth());
    int surfH = std::max(480, fl::GetSurfaceHeight());

    if (!st.PanelOpen)
    {
        RenderCompactCard(surfW, surfH, st, S);
        return;
    }

    int h = ComputeExpandedHeight(st);
    g_panelX = std::clamp(g_savedX, 0, std::max(0, surfW - Px(kExpandedW)));
    g_panelY = std::clamp(g_savedY, 0, std::max(0, surfH - Px(h)));
    BeginPanelCanvas(kExpandedW, h, kColBgPanel);

    // Title bar (left portion acts as drag handle)
    int y = 10;
    AddHit(kPanelPad, y, kExpandedW - kPanelPad - 150, y + 24, "", 1, 0, true, false);
    DrawTextBox(S.Video, kPanelPad, y, kExpandedW - kPanelPad - 150, y + 24, g_text.fontHeading, kTextHeading,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    if (!st.HelpOpen && !st.PickerOpen)
        DrawButton(kExpandedW - kPanelPad - 148, y, kExpandedW - kPanelPad - 52, y + 24, S.Reset, g_text.fontSmall, 0, kTextMuted, "reset");
    DrawButton(kExpandedW - kPanelPad - 48, y + 1, kExpandedW - kPanelPad - 26, y + 23, L"?", g_text.fontNormal, kColQuestionBg, kTextSelected, "help");
    DrawButton(kExpandedW - kPanelPad - 22, y + 1, kExpandedW - kPanelPad, y + 23, L"\u2014", g_text.fontNormal, 0, kTextHeading, "panel");
    y += 32;

    if (st.HelpOpen)
    {
        RenderHelpView(y, S);
        return;
    }
    if (st.PickerOpen)
    {
        RenderSoundtrackPicker(y, st, S);
        return;
    }

    // Tab selector row
    int tabW = (kExpandedW - kPanelPad * 2 - 12) / 4;
    auto drawTab = [&](int slot, const wchar_t* label, const char* act, bool sel)
    {
        int x0 = kPanelPad + slot * (tabW + 4);
        DrawButton(x0, y, x0 + tabW, y + 26, label, g_text.fontSmall,
                   sel ? kColTabSelected : kColTab, sel ? kTextSelected : kTextBody, act);
    };
    drawTab(0, S.TabCamera, "tab_camera", st.Tab == video_mode::TabCamera);
    drawTab(1, S.TabAudio,  "tab_audio",  st.Tab == video_mode::TabAudio);
    drawTab(2, S.TabFlight, "tab_flight", st.Tab == video_mode::TabFlight);
    drawTab(3, S.TabCapture, "tab_capture", st.Tab == video_mode::TabCapture);
    y += 34;

    if (st.Tab == video_mode::TabCamera)      y = RenderCameraTab(y, st, S);
    else if (st.Tab == video_mode::TabAudio)  y = RenderAudioTab(y, st, S);
    else if (st.Tab == video_mode::TabCapture) y = RenderCaptureTab(y, st, S);
    else                                      y = RenderFlightTab(y, st, S);

    if (st.NpcLost)
    {
        DrawTextBox(S.NpcLost, kPanelPad + 2, y, kExpandedW - kPanelPad, y + 22, g_text.fontSmall, kTextNote,
                    DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        y += 22;
    }

    y += 8;
    DrawButton(kPanelPad, y, kExpandedW - kPanelPad, y + 30, S.StartVideo, g_text.fontHeading, kColLaunch, kTextLaunch, "start");
    y += 34;
    DrawTextBox(S.EscToExit, kPanelPad, y, kExpandedW - kPanelPad, y + 18, g_text.fontSmall, kTextMuted,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

bool UploadTexture(flvm_d3d8::IDirect3DDevice8* dev, Canvas& cv)
{
    int reqW = NextPow2(cv.width);
    int reqH = NextPow2(cv.height);
    if (!cv.texture || cv.device != dev || cv.texW != reqW || cv.texH != reqH)
    {
        ReleaseTexture(cv);
        HRESULT hr = flvm_d3d8::Dev_CreateTexture(
            dev, static_cast<UINT>(reqW), static_cast<UINT>(reqH), 1,
            0, flvm_d3d8::D3DFMT_A8R8G8B8, flvm_d3d8::D3DPOOL_MANAGED, &cv.texture);
        if (FAILED(hr) || !cv.texture) return false;
        cv.device = dev;
        cv.texW = reqW;
        cv.texH = reqH;
    }

    flvm_d3d8::D3DLOCKED_RECT lr{};
    if (FAILED(flvm_d3d8::Tex_LockRect(cv.texture, 0, &lr, nullptr, 0)) || !lr.pBits)
        return false;

    auto* dst = static_cast<uint8_t*>(lr.pBits);
    for (int y = 0; y < cv.height; ++y)
    {
        std::memcpy(dst + y * lr.Pitch, cv.pixels.data() + y * cv.width, static_cast<size_t>(cv.width) * 4);
        if (cv.width < cv.texW)
            std::memset(dst + y * lr.Pitch + cv.width * 4, 0, static_cast<size_t>(cv.texW - cv.width) * 4);
    }
    for (int y = cv.height; y < cv.texH; ++y)
        std::memset(dst + y * lr.Pitch, 0, static_cast<size_t>(cv.texW) * 4);

    flvm_d3d8::Tex_UnlockRect(cv.texture, 0);
    return true;
}

bool PointInPanel(int sx, int sy)
{
    return g_visibleNow && sx >= g_panelX && sx < g_panelX + g_panelW &&
           sy >= g_panelY && sy < g_panelY + g_panelH;
}

int HitTest(int sx, int sy)
{
    if (!g_visibleNow) return -1;
    if (!PointInPanel(sx, sy)) return -1;
    int lx = static_cast<int>(static_cast<float>(sx - g_panelX) / g_scale);
    int ly = static_cast<int>(static_cast<float>(sy - g_panelY) / g_scale);
    for (int i = static_cast<int>(g_hits.size()) - 1; i >= 0; --i)
    {
        const auto& h = g_hits[i];
        if (lx >= h.x0 && lx < h.x1 && ly >= h.y0 && ly < h.y1)
            return i;
    }
    return -1;
}

void SetupOverlayRenderStates(flvm_d3d8::IDirect3DDevice8* dev, flvm_d3d8::IDirect3DTexture8* texture)
{
    flvm_d3d8::Dev_SetPixelShader(dev, 0);
    flvm_d3d8::Dev_SetVertexShader(dev, kVertexFvf);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_ZENABLE, FALSE);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_ZWRITEENABLE, FALSE);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_CULLMODE, flvm_d3d8::D3DCULL_NONE);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_LIGHTING, FALSE);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_FOGENABLE, FALSE);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_STENCILENABLE, FALSE);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_ALPHATESTENABLE, FALSE);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_ALPHABLENDENABLE, TRUE);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_SRCBLEND, flvm_d3d8::D3DBLEND_SRCALPHA);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_DESTBLEND, flvm_d3d8::D3DBLEND_INVSRCALPHA);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_FILLMODE, flvm_d3d8::D3DFILL_SOLID);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_CLIPPING, FALSE);
    flvm_d3d8::Dev_SetRenderState(dev, flvm_d3d8::D3DRS_COLORWRITEENABLE, 0x0F);

    flvm_d3d8::Dev_SetTexture(dev, 0, texture);
    flvm_d3d8::Dev_SetTexture(dev, 1, nullptr);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_COLOROP, flvm_d3d8::D3DTOP_SELECTARG1);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_COLORARG1, flvm_d3d8::D3DTA_TEXTURE);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_ALPHAOP, flvm_d3d8::D3DTOP_SELECTARG1);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_ALPHAARG1, flvm_d3d8::D3DTA_TEXTURE);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_TEXCOORDINDEX, 0);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_TEXTURETRANSFORMFLAGS, flvm_d3d8::D3DTTFF_DISABLE);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_MINFILTER, flvm_d3d8::D3DTEXF_POINT);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_MAGFILTER, flvm_d3d8::D3DTEXF_POINT);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_MIPFILTER, flvm_d3d8::D3DTEXF_NONE);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_ADDRESSU, flvm_d3d8::D3DTADDRESS_CLAMP);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_ADDRESSV, flvm_d3d8::D3DTADDRESS_CLAMP);
    flvm_d3d8::Dev_SetTextureStageState(dev, 1, flvm_d3d8::D3DTSS_COLOROP, flvm_d3d8::D3DTOP_DISABLE);
    flvm_d3d8::Dev_SetTextureStageState(dev, 1, flvm_d3d8::D3DTSS_ALPHAOP, flvm_d3d8::D3DTOP_DISABLE);
}

// Freelancer's D3D8 state is saved for the lifetime of this object, so that we can draw on the whole surface
class DrawScope
{
public:
    DrawScope(flvm_d3d8::IDirect3DDevice8* dev, flvm_d3d8::IDirect3DTexture8* texture) : m_dev(dev)
    {
        m_saved = SUCCEEDED(flvm_d3d8::Dev_CreateStateBlock(dev, flvm_d3d8::D3DSBT_ALL, &m_block)) && m_block != 0;
        if (m_saved) flvm_d3d8::Dev_CaptureStateBlock(dev, m_block);
        flvm_d3d8::Dev_GetViewport(dev, &m_viewport);

        int surfW = fl::GetSurfaceWidth();
        int surfH = fl::GetSurfaceHeight();
        if (surfW > 0 && surfH > 0)
        {
            flvm_d3d8::D3DVIEWPORT8 vp{0, 0, static_cast<DWORD>(surfW), static_cast<DWORD>(surfH), 0.f, 1.f};
            flvm_d3d8::Dev_SetViewport(dev, &vp);
        }
        SetupOverlayRenderStates(dev, texture);
    }

    ~DrawScope()
    {
        if (m_saved)
        {
            flvm_d3d8::Dev_ApplyStateBlock(m_dev, m_block);
            flvm_d3d8::Dev_DeleteStateBlock(m_dev, m_block);
        }
        flvm_d3d8::Dev_SetViewport(m_dev, &m_viewport);
    }

    DrawScope(const DrawScope&) = delete;
    DrawScope& operator=(const DrawScope&) = delete;

private:
    flvm_d3d8::IDirect3DDevice8* m_dev;
    flvm_d3d8::D3DVIEWPORT8 m_viewport{};
    DWORD m_block = 0;
    bool  m_saved = false;
};

void DrawCanvas(flvm_d3d8::IDirect3DDevice8* dev, const Canvas& cv, int x, int y)
{
    if (!cv.texture || cv.texW <= 0 || cv.texH <= 0) return;
    DrawScope scope(dev, cv.texture);

    float x0 = static_cast<float>(x) - 0.5f;
    float y0 = static_cast<float>(y) - 0.5f;
    float x1 = x0 + static_cast<float>(cv.width);
    float y1 = y0 + static_cast<float>(cv.height);
    float u1 = static_cast<float>(cv.width) / static_cast<float>(cv.texW);
    float v1 = static_cast<float>(cv.height) / static_cast<float>(cv.texH);

    Vertex2D quad[4] = {
        {x0, y0, 0.f, 1.f, 0xFFFFFFFFu, 0.f, 0.f},
        {x1, y0, 0.f, 1.f, 0xFFFFFFFFu, u1,  0.f},
        {x0, y1, 0.f, 1.f, 0xFFFFFFFFu, 0.f, v1 },
        {x1, y1, 0.f, 1.f, 0xFFFFFFFFu, u1,  v1 }
    };
    flvm_d3d8::Dev_DrawPrimitiveUP(dev, flvm_d3d8::D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex2D));
}

// Automatic scale: drawn for 1080 lines, so that 4K gets the same size on the monitor.
void UpdateScale()
{
    float want = config::g_cfg.UiScale;
    if (want <= 0.f)
        want = std::clamp(static_cast<float>(fl::GetSurfaceHeight()) / 1080.f, 1.f, 3.f);
    if (want == g_scale) return;
    g_scale = want;
    DestroyFonts();
    g_dirty = true;
    g_lastVersion = 0; // forces a complete rebuild, the UI version never becomes 0
    g_toastText.clear();
    g_editorText.clear();
}

void AddQuad(std::vector<Vertex2D>& out, const Vertex2D (&c)[4])
{
    for (int i : {0, 1, 2, 2, 1, 3}) out.push_back(c[i]);
}

// The camera path in the picture: a line, and a square for every point that has been set
void DrawPath(flvm_d3d8::IDirect3DDevice8* dev, const std::vector<video_mode::GuidePoint>& curve,
              const std::vector<video_mode::GuidePoint>& points)
{
    constexpr DWORD kLine = 0xD07CCBE2, kPoint = 0xFFFFD080;
    std::vector<Vertex2D> corners;
    auto at = [](float x, float y, DWORD color) { return Vertex2D{x, y, 0.f, 1.f, color, 0.f, 0.f}; };

    for (size_t i = 1; i < curve.size(); ++i)
    {
        const auto& a = curve[i - 1];
        const auto& b = curve[i];
        float dx = b.X - a.X, dy = b.Y - a.Y, len = std::sqrt(dx * dx + dy * dy);
        if (!a.Visible || !b.Visible || len < 0.01f) continue;
        float nx = -dy / len * g_scale, ny = dx / len * g_scale;
        AddQuad(corners, {at(a.X + nx, a.Y + ny, kLine), at(b.X + nx, b.Y + ny, kLine),
                          at(a.X - nx, a.Y - ny, kLine), at(b.X - nx, b.Y - ny, kLine)});
    }
    for (const auto& p : points)
    {
        if (!p.Visible) continue;
        float r = 4.f * g_scale;
        AddQuad(corners, {at(p.X - r, p.Y - r, kPoint), at(p.X + r, p.Y - r, kPoint),
                          at(p.X - r, p.Y + r, kPoint), at(p.X + r, p.Y + r, kPoint)});
    }
    if (corners.empty()) return;

    DrawScope scope(dev, nullptr);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_COLORARG1, flvm_d3d8::D3DTA_DIFFUSE);
    flvm_d3d8::Dev_SetTextureStageState(dev, 0, flvm_d3d8::D3DTSS_ALPHAARG1, flvm_d3d8::D3DTA_DIFFUSE);
    flvm_d3d8::Dev_DrawPrimitiveUP(dev, flvm_d3d8::D3DPT_TRIANGLELIST, static_cast<UINT>(corners.size() / 3),
                                   corners.data(), sizeof(Vertex2D));
}

void RenderPathEditor(flvm_d3d8::IDirect3DDevice8* dev)
{
    std::wstring status;
    std::vector<video_mode::GuidePoint> curve, points;
    if (!video_mode::GetPathEditor(status, curve, points)) return;
    DrawPath(dev, curve, points);

    if (status != g_editorText || !g_editor.texture || g_editor.device != dev)
    {
        constexpr int kEditorW = 660, kEditorH = 74;
        const auto& S = i18n::Get(config::g_cfg.Language);
        EnsureFonts();
        BeginCanvas(g_editor, kEditorW, kEditorH, kColBgCompact);
        auto line = [&](int y, const wchar_t* text, HFONT font, uint32_t color)
        {
            DrawTextBox(text, 8, y, kEditorW - 8, y + 22, font, color, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        };
        line(4,  status.c_str(), g_text.fontHeading, kTextHeading);
        line(27, S.EditorKeys2, g_text.fontNormal, kTextSelected);
        line(48, S.EditorKeys1, g_text.fontSmall, kTextBody);
        if (!UploadTexture(dev, g_editor)) return;
        g_editorText = status;
    }
    DrawCanvas(dev, g_editor, (fl::GetSurfaceWidth() - g_editor.width) / 2,
               fl::GetSurfaceHeight() - g_editor.height - Px(24));
}

void RenderToast(flvm_d3d8::IDirect3DDevice8* dev)
{
    std::wstring text;
    bool isError = false;
    if (!video_mode::GetToast(text, isError)) return;
    if (text != g_toastText || !g_toast.texture || g_toast.device != dev)
    {
        constexpr int kToastW = 440, kToastH = 34;
        EnsureFonts();
        BeginCanvas(g_toast, kToastW, kToastH, kColBgPanel);
        DrawTextBox(text.c_str(), 12, 0, kToastW - 12, kToastH, g_text.fontNormal, isError ? kTextNote : kTextOn,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (!UploadTexture(dev, g_toast)) return;
        g_toastText = text;
    }
    DrawCanvas(dev, g_toast, (fl::GetSurfaceWidth() - g_toast.width) / 2, fl::GetSurfaceHeight() * 3 / 4);
}

} // namespace

void Init()
{
    g_savedX = g_panelX = config::g_cfg.PosX;
    g_savedY = g_panelY = config::g_cfg.PosY;
    g_dirty  = true;
}

void Shutdown()
{
    ReleaseTexture(g_panel);
    ReleaseTexture(g_toast);
    ReleaseTexture(g_editor);
    DestroyGdi();
    DestroyFonts();
}

float Scale()
{
    return g_scale;
}

void OnLostDevice()
{
    ReleaseTexture(g_panel);
    ReleaseTexture(g_toast);
    ReleaseTexture(g_editor);
    g_dirty = true;
}

void OnResetDevice(flvm_d3d8::IDirect3DDevice8*)
{
    g_dirty = true;
}

static void RenderPanel(flvm_d3d8::IDirect3DDevice8* dev)
{
    bool rec = video_mode::Recording();
    bool show = rec ? video_mode::ShowExit()
                    : (video_mode::InFlight() && video_mode::GetUiState().ButtonVisible);
    g_visibleNow = show;
    if (g_dragging && (!show || rec)) // filming started in the middle of the movement
    {
        g_dragging = false;
        config::SavePosition(g_savedX, g_savedY);
    }
    if (!show)
    {
        g_hoveredIdx = -1;
        return;
    }

    int mx = fl::GetCursorX();
    int my = fl::GetCursorY();

    if (g_dragging)
    {
        if (!fl::IsPrimaryMouseButtonDown())
        {
            g_dragging = false;
            config::SavePosition(g_savedX, g_savedY);
        }
        else
        {
            int surfW = std::max(640, fl::GetSurfaceWidth());
            int surfH = std::max(480, fl::GetSurfaceHeight());
            g_savedX = g_panelX = std::clamp(mx - g_dragOffsetX, 0, std::max(0, surfW - g_panelW));
            g_savedY = g_panelY = std::clamp(my - g_dragOffsetY, 0, std::max(0, surfH - g_panelH));
        }
    }

    if (g_panel.texture && g_panel.device != dev)
    {
        ReleaseTexture(g_panel);
        g_dirty = true;
    }

    uint32_t ver = video_mode::GetUiVersion();
    int rebuiltHover = -2;
    if (ver != g_lastVersion || rec != g_lastExitMode)
    {
        g_dirty = true;
        g_lastVersion = ver;
        g_lastExitMode = rec;
        g_hoveredIdx = -1;
        g_lastHover = -2;
        // Refresh panel geometry and hitboxes before testing hover on the new view
        RebuildPanel();
        rebuiltHover = -1;
    }

    g_hoveredIdx = g_dragging ? -1 : HitTest(mx, my);
    if (g_hoveredIdx != g_lastHover)
    {
        g_lastHover = g_hoveredIdx;
        g_dirty = true;
    }

    if (g_dirty)
    {
        if (rebuiltHover != g_hoveredIdx)
            RebuildPanel();
        if (!UploadTexture(dev, g_panel)) return;
        g_dirty = false;
    }

    DrawCanvas(dev, g_panel, g_panelX, g_panelY);
}

void Render(flvm_d3d8::IDirect3DDevice8* dev)
{
    if (!dev) return;
    UpdateScale();
    RenderPathEditor(dev);
    RenderPanel(dev);
    RenderToast(dev);
}

bool HandleMouseButton(int buttonIndex, bool isDown)
{
    if (!g_visibleNow) return false;

    int mx = fl::GetCursorX();
    int my = fl::GetCursorY();

    if (g_dragging && buttonIndex == 0 && !isDown)
    {
        g_dragging = false;
        config::SavePosition(g_savedX, g_savedY);
        return true;
    }

    if (!PointInPanel(mx, my))
        return false;

    if (buttonIndex == 0 && isDown)
    {
        int hit = HitTest(mx, my);
        if (hit >= 0)
        {
            const auto& h = g_hits[hit];
            if (h.isDragBar)
            {
                g_dragging = true;
                g_dragOffsetX = mx - g_panelX;
                g_dragOffsetY = my - g_panelY;
            }
            else if (!h.disabled && h.action && *h.action)
            {
                video_mode::OnAction(h.action, h.dir, h.index);
                g_dirty = true;
            }
        }
    }
    // Consume all mouse clicks inside the overlay so Freelancer doesn't fire or steer
    return true;
}

bool HandleMouseWheel(int notches)
{
    if (!g_visibleNow || video_mode::Recording()) return false;
    int mx = fl::GetCursorX();
    int my = fl::GetCursorY();
    if (!PointInPanel(mx, my)) return false;

    const auto& st = video_mode::GetUiState();
    if (st.PanelOpen && st.PickerOpen)
    {
        video_mode::OnAction("page", notches < 0 ? 1 : -1);
        g_dirty = true;
    }
    return true;
}

} // namespace overlay_ui
