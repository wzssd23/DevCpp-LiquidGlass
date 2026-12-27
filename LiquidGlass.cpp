// Start LiquidGlass.exe to enable. Run again or press Ctrl+Alt+G to restore.
// g++ LiquidGlass.cpp -O2 -mwindows -loleacc -loleaut32 -lole32 -luuid -lgdi32 -luser32 -o LiquidGlass.exe
#define WINVER 0x0501
#define _WIN32_WINNT 0x0501
#include <windows.h>
#include <olectl.h>
#include <oleacc.h>
#include <math.h>

static const WCHAR exe[] = L"D:\\Dev-Cpp\\devcpp.exe";
static HWND ide;
static DWORD pid;
static const int W = 384, H = 216;
static DWORD bg[H][W], frame[H][W];
static BITMAPINFO bmi;

static BOOL CALLBACK findIDE(HWND h, LPARAM) {
    WCHAR name[64], path[MAX_PATH];
    if (!GetClassNameW(h, name, 64) || lstrcmpiW(name, L"TMainForm"))
        return TRUE;
    DWORD id, n = MAX_PATH;
    GetWindowThreadProcessId(h, &id);
    HANDLE p = OpenProcess(0x1000, FALSE, id);
    if (!p) return TRUE;
    typedef BOOL (WINAPI *QueryPath)(HANDLE, DWORD, LPWSTR, PDWORD);
    QueryPath query = (QueryPath)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                               "QueryFullProcessImageNameW");
    BOOL match = query && query(p, 0, path, &n) && !lstrcmpiW(path, exe);
    CloseHandle(p);
    if (match) { ide = h; pid = id; }
    return !match;
}

static bool alive() {
    DWORD id = 0;
    return ide && GetWindowThreadProcessId(ide, &id) && id == pid;
}

static void loadGlass() {
    BITMAPINFOHEADER &b = bmi.bmiHeader;
    b.biSize = sizeof(b);
    b.biWidth = W;
    b.biHeight = -H;
    b.biPlanes = 1;
    b.biBitCount = 32;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            bg[y][x] = RGB(232, 85 + y / 2, 60 + x / 3);

    WCHAR file[MAX_PATH] = {0};
    IPicture *pic = NULL;
    if (!SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, file, 0) ||
        !file[0] || FAILED(OleLoadPicturePath(file, NULL, 0, 0, IID_IPicture,
                                              (void**)&pic)) || !pic) return;
    HDC dc = CreateCompatibleDC(NULL);
    void *data = NULL;
    HBITMAP bitmap = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, &data, NULL, 0);
    if (dc && bitmap && data) {
        HGDIOBJ old = SelectObject(dc, bitmap);
        LONG w = 0, h = 0;
        pic->get_Width(&w);
        pic->get_Height(&h);
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, NULL);
        if (w && h && SUCCEEDED(pic->Render(dc, 0, 0, W, H, 0, h, w, -h, NULL))) {
            GdiFlush();
            CopyMemory(bg, data, sizeof(bg));
        }
        SelectObject(dc, old);
    }
    if (bitmap) DeleteObject(bitmap);
    if (dc) DeleteDC(dc);
    pic->Release();
}

static int clamp(int v, int n) { return v < 0 ? 0 : v > n ? n : v; }

static LRESULT CALLBACK paint(HWND glass, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg != WM_PAINT) return DefWindowProc(glass, msg, wp, lp);
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(glass, &ps);
    RECT r = {0};
    POINT mouse = {0};
    GetClientRect(glass, &r);
    GetCursorPos(&mouse);
    ScreenToClient(glass, &mouse);
    int w = r.right, h = r.bottom;
    if (w <= 0 || h <= 0) { EndPaint(glass, &ps); return 0; }
    for (int y = 0; y < H; ++y) {
        double py = (y + 0.5) * h / H;
        double dy = py - mouse.y;
        double ey = 1.0 / (1.0 + (py < h/2.0 ? py : h-py) / 14.0);
        for (int x = 0; x < W; ++x) {
            double px = (x + 0.5) * w / W, dx = px - mouse.x;
            double ex = 1.0 / (1.0 + (px < w/2.0 ? px : w-px) / 14.0);
            double lens = 1.0 / (1.0 + (dx*dx + dy*dy) / 36000.0);
            int u = clamp(x + int(((px < w/2.0 ? 28 : -28)*ex*ex
                          - dx*lens*0.13)*W/w), W-1);
            int v = clamp(y + int(((py < h/2.0 ? 28 : -28)*ey*ey
                          - dy*lens*0.13)*H/h), H-1);
            DWORD c = bg[v][u];
            int light = int(18 + 78*lens*lens + 135*(ex*ex + ey*ey));
            int red = clamp(((c >> 16) & 255)*3/4 + light, 255);
            int green = clamp(((c >> 8) & 255)*3/4 + light + 12, 255);
            int blue = clamp((c & 255)*3/4 + light + 26, 255);
            frame[y][x] = RGB(blue, green, red);
        }
    }
    SetStretchBltMode(dc, HALFTONE);
    SetBrushOrgEx(dc, 0, 0, NULL);
    StretchDIBits(dc, 0, 0, w, h, 0, 0, W, H, frame, &bmi, DIB_RGB_COLORS, SRCCOPY);
    EndPaint(glass, &ps);
    return 0;
}

static bool glassIsBehind(HWND target, HWND glass) {
    HWND h = GetWindow(target, GW_HWNDNEXT);
    for (int i = 0; h && i < 64; ++i) {
        if (h == glass) return true;
        if (IsWindowVisible(h) && !IsIconic(h)) return false;
        h = GetWindow(h, GW_HWNDNEXT);
    }
    return false;
}

static int stopGlass(HWND glass) {
    DWORD id = 0;
    DWORD tid = GetWindowThreadProcessId(glass, &id);
    HANDLE p = OpenProcess(0x1000 | SYNCHRONIZE, FALSE, id);
    if (!p) return 9;
    typedef BOOL (WINAPI *QueryPath)(HANDLE, DWORD, LPWSTR, PDWORD);
    QueryPath query = (QueryPath)GetProcAddress(GetModuleHandleA("kernel32.dll"),
                                               "QueryFullProcessImageNameW");
    WCHAR path[MAX_PATH], self[MAX_PATH];
    DWORD n = MAX_PATH;
    DWORD len = GetModuleFileNameW(NULL, self, MAX_PATH);
    bool ok = len && len < MAX_PATH && query && query(p, 0, path, &n)
        && !lstrcmpiW(self, path) && GetWindowThreadProcessId(glass, NULL) == tid
        && PostThreadMessage(tid, WM_QUIT, 0, 0)
        && WaitForSingleObject(p, 3000) == WAIT_OBJECT_0;
    CloseHandle(p);
    return ok ? 0 : 9;
}

struct Layer {
    HWND target, glass;
    RECT bounds;
    bool seen, changed, hover;
};
static Layer layers[64];
static POINT mouse, previous;
static const char name[] = "LiquidGlass";

static bool owned(HWND h) {
    DWORD id = 0;
    return h && GetWindowThreadProcessId(h, &id) && id == pid;
}

struct Button {
    RECT box;
    bool disabled, selected;
    double hot, down, flash;
};

static Button buttons[512], found[512];
static int total, scanWidth, scanHeight;
static double scanScale;
static int count, captured = -1;
static RECT logical, bounds;
static bool dirty, held;
static HWND active, overlay;
static HDC surface;
static HBITMAP bitmap;
static HGDIOBJ original;
static DWORD *pixels;
static int width, height;
static double scale;

static void addButton(RECT r, RECT clip, long state) {
    if (total >= 512 || (state & (STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN)))
        return;
    RECT visible;
    if (!IntersectRect(&visible, &r, &clip) ||
        !IntersectRect(&r, &visible, &logical) ||
        r.right-r.left < 6 || r.bottom-r.top < 6) return;
    OffsetRect(&r, -logical.left, -logical.top);
    r.left = MulDiv(r.left, scanWidth, logical.right-logical.left);
    r.right = MulDiv(r.right, scanWidth, logical.right-logical.left);
    r.top = MulDiv(r.top, scanHeight, logical.bottom-logical.top);
    r.bottom = MulDiv(r.bottom, scanHeight, logical.bottom-logical.top);
    Button &item = found[total++];
    item.box = r;
    item.disabled = (state & STATE_SYSTEM_UNAVAILABLE) != 0;
    item.selected = (state & (STATE_SYSTEM_SELECTED | STATE_SYSTEM_CHECKED |
                             STATE_SYSTEM_PRESSED)) != 0;
}

static void acceptButton(const Button &item) {
    Button &b = buttons[count];
    RECT r = item.box;
    bool off = item.disabled, on = item.selected;
    if (!EqualRect(&b.box, &r) || b.disabled != off) {
        if (captured == count) captured = -1;
        b.hot = b.down = b.flash = 0;
        dirty = true;
    }
    if (on != b.selected) dirty = true;
    b.box = r;
    b.disabled = off;
    b.selected = on;
    ++count;
}

static void parts(HWND h, DWORD object, RECT clip) {
    IAccessible *p = NULL;
    if (FAILED(AccessibleObjectFromWindow(h, object, IID_IAccessible,
                                         (void**)&p)) || !p) return;
    long n = 0;
    p->get_accChildCount(&n);
    for (int i = 1; i <= n && i <= 512; ++i) {
        VARIANT id = {0}, role = {0}, state = {0};
        id.vt = VT_I4;
        id.lVal = i;
        p->get_accRole(id, &role);
        long k = role.vt == VT_I4 ? role.lVal : 0;
        VariantClear(&role);
        if (k != ROLE_SYSTEM_PAGETAB && k != ROLE_SYSTEM_PUSHBUTTON &&
            k != ROLE_SYSTEM_CHECKBUTTON && k != ROLE_SYSTEM_RADIOBUTTON &&
            k != ROLE_SYSTEM_BUTTONDROPDOWN && k != ROLE_SYSTEM_BUTTONMENU &&
            k != ROLE_SYSTEM_BUTTONDROPDOWNGRID && k != 62) continue;
        long x=0, y=0, w=0, z=0;
        if (p->accLocation(&x, &y, &w, &z, id) != S_OK || w<=0 || z<=0) continue;
        p->get_accState(id, &state);
        long flags = state.vt == VT_I4 ? state.lVal : 0;
        VariantClear(&state);
        RECT r = {x, y, x+w, y+z};
        addButton(r, clip, flags | (IsWindowEnabled(h) ? 0 : STATE_SYSTEM_UNAVAILABLE));
    }
    p->Release();
}

static BOOL CALLBACK scanChild(HWND h, LPARAM) {
    char c[80] = {0};
    RECT r;
    if (!IsWindowVisible(h) || !GetWindowRect(h, &r) || IsRectEmpty(&r) ||
        !GetClassNameA(h, c, sizeof(c))) return TRUE;
    if (!lstrcmpiA(c,"TToolBar") || !lstrcmpiA(c,"ToolbarWindow32") ||
        !lstrcmpiA(c,"TPageControl") || !lstrcmpiA(c,"TTabControl") ||
        !lstrcmpiA(c,"SysTabControl32") || !lstrcmpiA(c,"TComboBox") ||
        !lstrcmpiA(c,"ComboBox") || !lstrcmpiA(c,"TUpDown") ||
        !lstrcmpiA(c,"msctls_updown32") || !lstrcmpiA(c,"ScrollBar")) {
        parts(h, OBJID_CLIENT, r);
    } else if (!lstrcmpiA(c,"TButton") || !lstrcmpiA(c,"TBitBtn") ||
               !lstrcmpiA(c,"TRadioButton") || !lstrcmpiA(c,"TCheckBox") ||
               !lstrcmpiA(c,"TSpeedButton") || !lstrcmpiA(c,"Button")) {
        if ((GetWindowLong(h,GWL_STYLE) & 15) == BS_GROUPBOX) return TRUE;
        RECT parent;
        if (GetWindowRect(GetParent(h), &parent))
            addButton(r, parent, IsWindowEnabled(h) ? 0 : STATE_SYSTEM_UNAVAILABLE);
    }
    return TRUE;
}

static void scanButtons(HWND h) {
    typedef HANDLE (WINAPI *SetContext)(HANDLE);
    static SetContext context = (SetContext)GetProcAddress(GetModuleHandleA("user32.dll"),
                                                    "SetThreadDpiAwarenessContext");
    HANDLE old = context ? context((HANDLE)-1) : NULL;
    total = 0;
    if (GetWindowRect(h, &logical) && !IsRectEmpty(&logical)) {
        scanScale = double(scanWidth) / (logical.right-logical.left);
        parts(h, OBJID_TITLEBAR, logical);
        HMENU menu = GetMenu(h);
        int n = menu ? GetMenuItemCount(menu) : 0;
        for (int i=0; i<n; ++i) {
            MENUITEMINFO info = {0};
            info.cbSize = sizeof(info);
            info.fMask = MIIM_STATE | MIIM_FTYPE;
            RECT r;
            if (GetMenuItemInfo(menu,i,TRUE,&info) && !(info.fType & MFT_SEPARATOR) &&
                GetMenuItemRect(h, menu, i, &r))
                addButton(r, logical, (info.fState & MFS_DISABLED) ?
                          STATE_SYSTEM_UNAVAILABLE : 0);
        }
        EnumChildWindows(h, scanChild, 0);
    }
    if (old) context(old);
}

static void acceptScan() {
    int last = count;
    count = 0;
    scale = scanScale;
    for (int i=0;i<total;++i) acceptButton(found[i]);
    if (count != last) dirty = true;
    if (captured >= count) captured = -1;
}

static HANDLE requestScan, scanReady, worker;
static HWND scanTarget;
static bool pending;

static DWORD WINAPI scanLoop(void *) {
    if (FAILED(OleInitialize(NULL))) return 1;
    while (WaitForSingleObject(requestScan,INFINITE)==WAIT_OBJECT_0) {
        if (!scanTarget) break;
        scanButtons(scanTarget);
        SetEvent(scanReady);
    }
    OleUninitialize();
    return 0;
}

static void refresh(HWND h, bool force) {
    static DWORD last;
    if (pending && WaitForSingleObject(scanReady,0)==WAIT_OBJECT_0) {
        pending=false;
        if (scanTarget==h && scanWidth==width && scanHeight==height) acceptScan();
        else force=true;
    }
    DWORD now=GetTickCount();
    if (!pending && (force || !count || now-last>=900)) {
        last=now;
        scanWidth=width;
        scanHeight=height;
        scanTarget=h;
        pending=SetEvent(requestScan)!=0;
    }
}

static double unit(double v) { return v<0 ? 0 : v>1 ? 1 : v; }

static void drawButton(const Button &b, POINT pt, DWORD *out=pixels,
                       int stride=width, double k=scale, bool menu=false) {
    const RECT &r = b.box;
    double h = b.hot, d = b.down, f = b.flash;
    double cx = (r.left+r.right)*.5, cy = (r.top+r.bottom)*.5;
    double inset = k*(1.05-.58*h+1.32*d-.48*f);
    double w = (r.right-r.left)*.5-inset, z = (r.bottom-r.top)*.5-inset;
    if (w<=0 || z<=0) return;
    double radius = (w<z?w:z)*.82;
    double light = cx + h*((pt.x<r.left?r.left:pt.x>r.right?r.right:pt.x)-cx);
    double accent = (b.selected?.46:0) + h*.72 + d*.18 + f*.6;
    for (int y=r.top; y<r.bottom; ++y) {
        double dy = y+.5-cy, ay = fabs(dy)-z+radius;
        double v = unit(.5+.5*dy/z);
        for (int x=r.left; x<r.right; ++x) {
            double dx = x+.5-cx, ax = fabs(dx)-w+radius;
            double sd = (ax>0 && ay>0 ? sqrt(ax*ax+ay*ay) : (ax>ay?ax:ay))-radius;
            if (sd>1.1*k) continue;
            double edge = unit(.5-sd), rim = unit(1.16-fabs(sd/k+.48));
            double shine = unit(1-(dx/w*.24+v*.92));
            double lx = (x-light)/(k*9);
            double gleam = (h+f)/(1+lx*lx);
            double a = (10+accent*23+gleam*27*(1-v))*edge;
            double red=176-98*accent, green=211-38*accent, blue=255;
            if (sd>0) {
                a = (41+36*v+accent*40)*unit(1-sd/k);
                red=38; green=71; blue=132;
            } else if (rim>0) {
                a += rim*(92+94*shine+45*gleam+30*f);
                red=136+130*shine-65*accent*v;
                green=186+84*shine-12*accent*v;
            } else {
                double bend = unit(1+sd/(3.6*k));
                a += bend*bend*(75+38*accent);
                red += 54*shine; green += 36*shine;
                if (menu) {
                    a += 28*edge;
                    red -= 48*(1-v);
                    green -= 36*unit(.5+.5*dx/w);
                }
            }
            int alpha = clamp(int(a*(b.disabled?.43:1)),235);
            out[y*stride+x] = (DWORD(alpha)<<24) |
                (clamp(int(red),255)*alpha/255<<16) |
                (clamp(int(green),255)*alpha/255<<8) | int(blue)*alpha/255;
        }
    }
}

static void freeSurface() {
    if (surface && original) SelectObject(surface, original);
    if (bitmap) DeleteObject(bitmap);
    if (surface) DeleteDC(surface);
    surface = NULL; bitmap = NULL; original = NULL; pixels = NULL;
    width = height = 0;
}

static bool resizeSurface(int w, int h) {
    if (w<=0 || h<=0 || w>16384 || h>16384 || w*h>36000000) return false;
    if (width==w && height==h && pixels) return true;
    freeSurface();
    BITMAPINFO bi = {0};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    surface = CreateCompatibleDC(NULL);
    bitmap = CreateDIBSection(surface,&bi,DIB_RGB_COLORS,(void**)&pixels,NULL,0);
    if (!surface || !bitmap || !pixels || !(original=SelectObject(surface,bitmap))) {
        freeSurface();
        return false;
    }
    width=w; height=h;
    return true;
}

static bool approach(double &v, double target, double speed) {
    if (v==target) return false;
    v += (target-v)*speed;
    if (fabs(v-target)<.018) v=target;
    return true;
}

static void animate(POINT pt, bool down) {
    int hit=-1;
    for (int i=0; i<count; ++i)
        if (!buttons[i].disabled && PtInRect(&buttons[i].box,pt)) hit=i;
    if (down && !held) captured=hit;
    if (!down && held && captured>=0 && hit==captured) {
        buttons[hit].flash=1;
        dirty=true;
    }
    if (!down) captured=-1;
    held=down;
    if (hit>=0 && (mouse.x!=previous.x || mouse.y!=previous.y)) dirty=true;
    for (int j=0; j<count; ++j) {
        Button &b=buttons[j];
        if (approach(b.hot,j==hit?1:0,.39)) dirty=true;
        if (approach(b.down,j==hit && j==captured?1:0,.62)) dirty=true;
        if (approach(b.flash,0,.22)) dirty=true;
    }
}

static void hideButtons() {
    if (IsWindowVisible(overlay)) ShowWindow(overlay, SW_HIDE);
    active=NULL; count=0; captured=-1; held=false;
}

static void updateButtons(HWND h) {
    RECT r;
    if (!overlay || !owned(h) || !IsWindowVisible(h) || IsIconic(h) ||
        !IsWindowEnabled(h) || IsHungAppWindow(h) || !GetWindowRect(h,&r) ||
        !resizeSurface(r.right-r.left,r.bottom-r.top)) {
        hideButtons();
        return;
    }
    if (h!=active || r.right-r.left!=bounds.right-bounds.left ||
        r.bottom-r.top!=bounds.bottom-bounds.top) {
        hideButtons();
        ZeroMemory(buttons,sizeof(buttons));
        active=h;
        dirty=true;
    }
    if (!EqualRect(&bounds,&r)) { bounds=r; dirty=true; }
    bool down=(GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON)?VK_RBUTTON:VK_LBUTTON)&0x8000)!=0;
    refresh(h,dirty || (!down && held));
    POINT pt={mouse.x-r.left,mouse.y-r.top};
    animate(pt,down);
    if (!count || GetForegroundWindow()!=h) { hideButtons(); return; }
    if (dirty) {
        ZeroMemory(pixels,width*height*sizeof(DWORD));
        for (int i=0; i<count; ++i) drawButton(buttons[i],pt);
        POINT dst={r.left,r.top}, src={0,0};
        SIZE size={width,height};
        BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        if (!UpdateLayeredWindow(overlay,NULL,&dst,&size,surface,&src,0,&blend,ULW_ALPHA)) {
            hideButtons();
            return;
        }
        dirty=false;
    }
    HWND above=GetWindow(h,GW_HWNDPREV);
    if (above!=overlay || !IsWindowVisible(overlay)) {
        UINT flags=SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW;
        if (above==overlay) flags|=SWP_NOZORDER;
        SetWindowPos(overlay,above?above:HWND_TOP,0,0,0,0,flags);
    }
}

// Windows gives each level of a native popup menu its own window.
struct Popup {
    HWND target, glass;
    HMENU menu;
    RECT rect;
    Button rows[256];
    int visible;
    bool seen;
};
static Popup menus[16];

static void rememberMenu(HWND h) {
    Popup *slot=NULL;
    for (int i=0; i<16; ++i) {
        if (menus[i].target==h) { slot=menus+i; break; }
        if (!slot && !menus[i].target) slot=menus+i;
    }
    if (slot) { slot->target=h; slot->seen=true; }
}

static bool paintMenu(Popup &p, POINT pt) {
    int w=p.rect.right-p.rect.left, h=p.rect.bottom-p.rect.top;
    if (w<=0 || h<=0 || w>8192 || h>16384 || w*h>16000000) return false;
    BITMAPINFO bi={0};
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth=w;
    bi.bmiHeader.biHeight=-h;
    bi.bmiHeader.biPlanes=1;
    bi.bmiHeader.biBitCount=32;
    DWORD *data=NULL;
    HDC dc=CreateCompatibleDC(NULL);
    if (!dc) return false;
    HBITMAP dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&data,NULL,0);
    HGDIOBJ old=dib ? SelectObject(dc,dib) : NULL;
    bool ok=false;
    if (old && data) {
        double k=GetDeviceCaps(dc,LOGPIXELSX)/96.0;
        if (k<1) k=1;
        for (int y=0; y<h; ++y) {
            int v=6*y/h;
            DWORD tint=0x1c00001c | ((18+v)<<16) | ((24-v)<<8);
            for (int x=0; x<w; ++x) data[y*w+x]=tint;
        }
        for (int i=0; i<p.visible; ++i)
            drawButton(p.rows[i],pt,data,w,k,true);
        POINT dst={p.rect.left,p.rect.top}, src={0,0};
        SIZE size={w,h};
        BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        ok=UpdateLayeredWindow(p.glass,NULL,&dst,&size,dc,&src,0,&blend,ULW_ALPHA)!=0;
    }
    if (old) SelectObject(dc,old);
    if (dib) DeleteObject(dib);
    DeleteDC(dc);
    return ok;
}

static bool updateMenu(Popup &p) {
    HWND h=p.target;
    RECT r;
    DWORD handle=0;
    const UINT getMenuHandle=0x01e1; // MN_GETHMENU
    if (!owned(h) || !IsWindowVisible(h) ||
        !SendMessageTimeoutA(h,getMenuHandle,0,0,SMTO_BLOCK|SMTO_ABORTIFHUNG,25,&handle) ||
        !GetWindowRect(h,&r) || IsRectEmpty(&r)) return false;
    HMENU menu=(HMENU)handle;
    int n=GetMenuItemCount(menu);
    if (n<=0) return false;
    bool redraw=!p.glass || p.menu!=menu || !EqualRect(&p.rect,&r);
    if (p.menu!=menu) p.visible=0;
    p.menu=menu;
    p.rect=r;
    POINT pt={mouse.x-r.left,mouse.y-r.top};
    bool pressed=(GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON)?VK_RBUTTON:VK_LBUTTON)&0x8000)!=0;
    // Menu item coordinates follow the menu owner's DPI context.
    typedef HANDLE (WINAPI *SetContext)(HANDLE);
    typedef HANDLE (WINAPI *GetContext)(HWND);
    static SetContext setContext=(SetContext)GetProcAddress(GetModuleHandleA("user32.dll"),
                                                           "SetThreadDpiAwarenessContext");
    static GetContext getContext=(GetContext)GetProcAddress(GetModuleHandleA("user32.dll"),
                                                           "GetWindowDpiAwarenessContext");
    HANDLE old=setContext ? setContext(getContext?getContext(h):(HANDLE)-1) : NULL;
    RECT local;
    if (!GetWindowRect(h,&local) || IsRectEmpty(&local)) {
        if (old) setContext(old);
        return false;
    }
    int lw=local.right-local.left, lh=local.bottom-local.top;
    int w=r.right-r.left, heightPx=r.bottom-r.top;
    int used=0;
    for (int i=0; i<n && used<256; ++i) {
        MENUITEMINFOA info={0};
        info.cbSize=sizeof(info);
        info.fMask=MIIM_STATE|MIIM_FTYPE;
        RECT screen, box;
        if (!GetMenuItemInfoA(menu,i,TRUE,&info) || (info.fType&MFT_SEPARATOR) ||
            !GetMenuItemRect(NULL,menu,i,&screen) || !IntersectRect(&box,&screen,&local)) continue;
        OffsetRect(&box,-local.left,-local.top);
        box.left=MulDiv(box.left,w,lw);
        box.right=MulDiv(box.right,w,lw);
        box.top=MulDiv(box.top,heightPx,lh);
        box.bottom=MulDiv(box.bottom,heightPx,lh);
        Button &b=p.rows[used];
        if (used>=p.visible || !EqualRect(&box,&b.box)) {
            ZeroMemory(&b,sizeof(b));
            b.box=box;
            redraw=true;
        }
        ++used;
        bool disabled=(info.fState&MFS_DISABLED)!=0;
        bool selected=(info.fState&(MFS_CHECKED|MFS_HILITE))!=0;
        if (disabled!=b.disabled || selected!=b.selected) redraw=true;
        b.disabled=disabled;
        b.selected=selected;
        bool hover=!disabled && PtInRect(&box,pt);
        if (hover && (mouse.x!=previous.x || mouse.y!=previous.y)) redraw=true;
        if (approach(b.hot,hover?1:0,.39)) redraw=true;
        if (approach(b.down,hover && pressed?1:0,.62)) redraw=true;
    }
    if (old) setContext(old);
    if (!used) return false;
    if (used!=p.visible) redraw=true;
    p.visible=used;
    bool top=(GetWindowLong(h,GWL_EXSTYLE)&WS_EX_TOPMOST)!=0;
    if (!p.glass) {
        DWORD ex=WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_LAYERED|WS_EX_TRANSPARENT;
        p.glass=CreateWindowExA(ex|(top?WS_EX_TOPMOST:0),name,"Menu",WS_POPUP,
            0,0,0,0,NULL,NULL,GetModuleHandle(NULL),NULL);
        if (!p.glass) return false;
    }
    if (redraw && !paintMenu(p,pt)) return false;
    if (!owned(h) || !IsWindowVisible(h)) return false;
    HWND above=GetWindow(h,GW_HWNDPREV);
    if (above==p.glass && IsWindowVisible(p.glass)) return true;
    UINT flags=SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW;
    if (above==p.glass) flags|=SWP_NOZORDER;
    return SetWindowPos(p.glass,above?above:(top?HWND_TOPMOST:HWND_TOP),
                        0,0,0,0,flags)!=0;
}

static void updateMenus(bool foreground) {
    for (int i=0; i<16; ++i) {
        Popup &p=menus[i];
        if (!p.target) continue;
        if (!foreground || !p.seen || !updateMenu(p)) {
            if (p.glass) DestroyWindow(p.glass);
            ZeroMemory(&p,sizeof(p));
        } else p.seen=false;
    }
}

static void releaseLayer(Layer &l) {
    if (l.changed && owned(l.target)) {
        SetLayeredWindowAttributes(l.target, 0, 255, LWA_ALPHA);
        LONG style = GetWindowLong(l.target, GWL_EXSTYLE);
        SetWindowLong(l.target, GWL_EXSTYLE, style & ~WS_EX_LAYERED);
        RedrawWindow(l.target, NULL, NULL,
                     RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
    }
    if (l.glass) DestroyWindow(l.glass);
    ZeroMemory(&l, sizeof(l));
}

static BOOL CALLBACK visit(HWND h, LPARAM) {
    if (!owned(h) || !IsWindowVisible(h) || IsIconic(h)) return TRUE;
    if (GetClassLongA(h,GCW_ATOM)==32768) {
        rememberMenu(h);
        return TRUE;
    }
    LONG style = GetWindowLong(h, GWL_STYLE);
    LONG ex = GetWindowLong(h, GWL_EXSTYLE);
    if ((style & WS_CHILD) || (style & WS_CAPTION) != WS_CAPTION ||
        (ex & (WS_EX_NOACTIVATE | WS_EX_TOPMOST))) return TRUE;
    RECT r;
    if (!GetWindowRect(h, &r) || IsRectEmpty(&r)) return TRUE;
    Layer *slot = NULL;
    for (int i = 0; i < 64; ++i) {
        if (layers[i].target == h) { slot = layers + i; break; }
        if (!layers[i].target && !slot) slot = layers + i;
    }
    if (!slot) return TRUE;
    Layer &l = *slot;
    if (!l.target) {
        if (ex & WS_EX_LAYERED) return TRUE;
        l.glass = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            name, "", WS_POPUP, 0, 0, 0, 0, NULL, NULL, GetModuleHandle(NULL), NULL);
        if (!l.glass) return TRUE;
        l.target = h;
    }
    bool moved = !EqualRect(&r, &l.bounds);
    if (moved || !glassIsBehind(h, l.glass)) {
        if (!SetWindowPos(l.glass, h, r.left, r.top, r.right-r.left, r.bottom-r.top,
                          SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER)) {
            releaseLayer(l);
            return TRUE;
        }
    }
    bool hover = PtInRect(&r, mouse) != FALSE;
    if (moved || ((hover || l.hover) &&
                  (previous.x != mouse.x || previous.y != mouse.y))) {
        InvalidateRect(l.glass, NULL, FALSE);
        UpdateWindow(l.glass);
    }
    l.bounds = r;
    l.hover = hover;
    if (!l.changed || !(ex & WS_EX_LAYERED)) {
        if (!owned(h)) { releaseLayer(l); return TRUE; }
        SetLastError(0);
        if (!SetWindowLong(h, GWL_EXSTYLE, ex | WS_EX_LAYERED) && GetLastError()) {
            releaseLayer(l);
            return TRUE;
        }
        l.changed = true;
        if (!SetLayeredWindowAttributes(h, 0, h == ide ? 209 : 222, LWA_ALPHA)) {
            releaseLayer(l);
            return TRUE;
        }
    }
    l.seen = true;
    return TRUE;
}

static void blurWallpaper() {
    for (int pass = 0; pass < 4; ++pass) {
        int dx = pass & 1, dy = 1 - dx;
        for (int y = 0; y < H; ++y) {
            for (int x = 0; x < W; ++x) {
                DWORD a = bg[clamp(y-dy,H-1)][clamp(x-dx,W-1)];
                DWORD b = bg[y][x];
                DWORD c = bg[clamp(y+dy,H-1)][clamp(x+dx,W-1)];
                DWORD rb = (a & 0xff00ff) + 2*(b & 0xff00ff) + (c & 0xff00ff);
                DWORD g = (a & 0xff00) + 2*(b & 0xff00) + (c & 0xff00);
                frame[y][x] = ((rb >> 2) & 0xff00ff) | ((g >> 2) & 0xff00);
            }
        }
        CopyMemory(bg, frame, sizeof(bg));
    }
}

static int run() {
    HWND existing = FindWindowA(name, NULL);
    if (existing) return stopGlass(existing);
    if (!RegisterHotKey(NULL, 1, MOD_CONTROL | MOD_ALT, 'G')) return 3;
    EnumWindows(findIDE, 0);
    if (!ide) {
        STARTUPINFOW si = {0};
        PROCESS_INFORMATION pi = {0};
        si.cb = sizeof(si);
        if (!CreateProcessW(exe, NULL, NULL, NULL, FALSE, 0, NULL,
                            L"D:\\Dev-Cpp", &si, &pi)) return 1;
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        for (int i = 0; !ide && i < 600; ++i) {
            Sleep(100);
            EnumWindows(findIDE, 0);
        }
    }
    if (!alive()) return 2;
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = paint;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = name;
    if (!RegisterClassA(&wc)) return 4;
    HWND control = CreateWindowExA(WS_EX_TOOLWINDOW, name, "Control", WS_POPUP,
                                    0, 0, 0, 0, NULL, NULL, wc.hInstance, NULL);
    if (!control) return 5;
    overlay = CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE |
        WS_EX_TRANSPARENT | WS_EX_LAYERED, name, "Buttons", WS_POPUP,
        0,0,0,0,NULL,NULL,wc.hInstance,NULL);
    if (!overlay) { DestroyWindow(control); return 6; }
    requestScan=CreateEvent(NULL,FALSE,FALSE,NULL);
    scanReady=CreateEvent(NULL,FALSE,FALSE,NULL);
    if (!requestScan || !scanReady) return 7;
    worker=CreateThread(NULL,0,scanLoop,NULL,0,NULL);
    if (!worker) return 7;
    loadGlass();
    blurWallpaper();
    bool quit = false;
    while (!quit && alive()) {
        MSG msg;
        while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_HOTKEY || msg.message == WM_QUIT) quit = true;
            else DispatchMessage(&msg);
        }
        if (quit) break;
        previous = mouse;
        GetCursorPos(&mouse);
        for (int i = 0; i < 64; ++i) layers[i].seen = false;
        EnumWindows(visit, 0);
        for (int j = 0; j < 64; ++j)
            if (layers[j].target && !layers[j].seen) releaseLayer(layers[j]);
        updateButtons(GetForegroundWindow());
        updateMenus(owned(GetForegroundWindow()));
        MsgWaitForMultipleObjects(0, NULL, FALSE, active ? 20 : 80, QS_ALLINPUT);
    }
    updateMenus(false);
    DestroyWindow(overlay);
    freeSurface();
    for (int k = 0; k < 64; ++k) releaseLayer(layers[k]);
    if (!pending || WaitForSingleObject(scanReady,600)==WAIT_OBJECT_0) {
        scanTarget=NULL;
        SetEvent(requestScan);
        if (WaitForSingleObject(worker,600)==WAIT_OBJECT_0) {
            CloseHandle(requestScan);
            CloseHandle(scanReady);
        }
    }
    CloseHandle(worker);
    DestroyWindow(control);
    UnregisterHotKey(NULL, 1);
    return 0;
}
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    typedef BOOL (WINAPI *DpiAware)();
    DpiAware dpi = (DpiAware)GetProcAddress(GetModuleHandleA("user32.dll"),
                                            "SetProcessDPIAware");
    if (dpi) dpi();
    if (FAILED(OleInitialize(NULL))) return 8;
    int result = run();
    OleUninitialize();
    return result;
}

