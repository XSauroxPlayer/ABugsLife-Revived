/* A Bug's Life: what the port changes in the game, without touching the executables on disk.

   - Builds: bugs_en.exe (1998-12-16, English) and bugs_it.exe (1999-04-06, Italian), recognized by the PE time
     stamp. The language of the data follows the executable.
   - CD: the game looks for a CD-ROM drive (GetDriveTypeA, current drive first) and reads root + "\pc\bugs\cd\" +
     name. GetDriveTypeA answers DRIVE_CDROM, so the root stays empty, and the 128-byte load path buffer gets
     "?:\data\". Saves go to <current directory> + "\save\" (a 64-byte buffer): GetCurrentDirectoryA answers "?:".
   - "?:\" is our virtual game folder: the file functions the game imports resolve it.
       ?:\data\X  -> <game>\data\<lang>\X, else <game>\data\common\X
       ?:\save\X  -> <game>\save\<lang>\X (written there; read from there, else the empty slots on the disc)
   - Window: an extended style bit Windows 10/11 refuses is dropped; the window is topmost and in front.
   - FMV: the game converts the path with MultiByteToWideChar and gives it to IAMMultiMediaStream::OpenFile.
*/
#include "dd.h"
#include "game.h"
#include "present.h"
#include <mmsystem.h>

static char g_dir[MAX_PATH];            /* the game folder */
static const char *g_lang = "en";
static const char VROOT[] = "?:";

static UINT (WINAPI *real_GetDriveTypeA)(LPCSTR);
static DWORD (WINAPI *real_GetCurrentDirectoryA)(DWORD, LPSTR);
static HANDLE (WINAPI *real_CreateFileA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static BOOL (WINAPI *real_DeleteFileA)(LPCSTR);
static HMMIO (WINAPI *real_mmioOpenA)(LPSTR, LPMMIOINFO, DWORD);
static int (WINAPI *real_MultiByteToWideChar)(UINT, DWORD, LPCCH, int, LPWSTR, int);
static void (WINAPI *real_OutputDebugStringA)(LPCSTR);
static HWND (WINAPI *real_CreateWindowExA)(DWORD, LPCSTR, LPCSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);

const char *game_language(void) { return g_lang; }

static BOOL exists(const char *path)
{
    DWORD a = GetFileAttributesA(path);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static BOOL starts_with(const char *s, const char *prefix)
{
    int n = lstrlenA(prefix);
    return CompareStringA(LOCALE_INVARIANT, NORM_IGNORECASE, s, min(lstrlenA(s), n), prefix, n) == CSTR_EQUAL;
}

/* Real path of a game path, in out (MAX_PATH). Returns FALSE when the path is not one of ours. */
static BOOL resolve(const char *path, BOOL write, char *out)
{
    if (!path || !starts_with(path, VROOT)) return FALSE;
    const char *rest = path + 2;
    while (*rest == '\\' || *rest == '/') rest++;
    if (starts_with(rest, "save\\")) {
        const char *name = rest + 5;
        wsprintfA(out, "%s\\save\\%s\\%s", g_dir, g_lang, name);
        if (!write && !exists(out)) {
            char disc[MAX_PATH];
            wsprintfA(disc, "%s\\data\\common\\save\\%s", g_dir, name);
            if (exists(disc)) lstrcpyA(out, disc);
        }
    } else if (starts_with(rest, "data\\")) {
        const char *name = rest + 5;
        wsprintfA(out, "%s\\data\\%s\\%s", g_dir, g_lang, name);
        if (!exists(out)) wsprintfA(out, "%s\\data\\common\\%s", g_dir, name);
    } else {
        wsprintfA(out, "%s\\%s", g_dir, rest);
    }
    return TRUE;
}

static UINT WINAPI my_GetDriveTypeA(LPCSTR root)
{
    return DRIVE_CDROM;
}

static DWORD WINAPI my_GetCurrentDirectoryA(DWORD size, LPSTR buf)
{
    if (size <= sizeof VROOT - 1) return sizeof VROOT;
    lstrcpyA(buf, VROOT);
    return sizeof VROOT - 1;
}

static HANDLE WINAPI my_CreateFileA(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp,
                                    DWORD flags, HANDLE tmpl)
{
    char real[MAX_PATH];
    BOOL write = (access & (GENERIC_WRITE | FILE_WRITE_DATA | FILE_APPEND_DATA)) != 0;
    if (!resolve(name, write, real)) return real_CreateFileA(name, access, share, sa, disp, flags, tmpl);
    if (write) {                         /* save\<lang> may not exist yet */
        char dir[MAX_PATH];
        wsprintfA(dir, "%s\\save", g_dir);
        CreateDirectoryA(dir, NULL);
        wsprintfA(dir, "%s\\save\\%s", g_dir, g_lang);
        CreateDirectoryA(dir, NULL);
    }
    HANDLE h = real_CreateFileA(real, access, share, sa, disp, flags, tmpl);
    if (h == INVALID_HANDLE_VALUE) log_debug("open %s (%s) failed: %lu", name, real, GetLastError());
    else log_trace("open %s -> %s", name, real);
    return h;
}

static BOOL WINAPI my_DeleteFileA(LPCSTR name)
{
    char real[MAX_PATH];
    return real_DeleteFileA(resolve(name, TRUE, real) ? real : name);
}

static HMMIO WINAPI my_mmioOpenA(LPSTR name, LPMMIOINFO info, DWORD flags)
{
    char real[MAX_PATH];
    BOOL write = (flags & (MMIO_WRITE | MMIO_READWRITE | MMIO_CREATE)) != 0;
    if (!resolve(name, write, real)) return real_mmioOpenA(name, info, flags);
    HMMIO h = real_mmioOpenA(real, info, flags);
    if (!h) log_debug("mmioOpen %s (%s) failed", name, real);
    return h;
}

static int WINAPI my_MultiByteToWideChar(UINT cp, DWORD flags, LPCCH src, int n, LPWSTR dst, int cap)
{
    char real[MAX_PATH];
    if (n == -1 && resolve(src, FALSE, real)) {
        log_debug("movie %s -> %s", src, real);
        return real_MultiByteToWideChar(cp, flags, real, -1, dst, cap);
    }
    return real_MultiByteToWideChar(cp, flags, src, n, dst, cap);
}

static void WINAPI my_OutputDebugStringA(LPCSTR s)
{
    char buf[512];
    lstrcpynA(buf, s ? s : "", sizeof buf);
    for (char *e = buf + lstrlenA(buf); e > buf && (e[-1] == '\n' || e[-1] == '\r'); ) *--e = 0;
    log_debug("game: %s", buf);
}

/* The main window asks for extended style 0x01000008 (topmost + 0x01000000): the undocumented 0x01000000 makes
   Windows 10/11 fail the call (ERROR_INVALID_PARAMETER), so only that bit is dropped. The window stays topmost, as
   the game wants, and is brought to the front with the keyboard focus. */
static void bring_to_front(HWND hwnd)
{
    HWND fg = GetForegroundWindow();
    DWORD fg_thread = fg ? GetWindowThreadProcessId(fg, NULL) : 0, me = GetCurrentThreadId();
    /* Windows lets a process take the foreground only in some cases: sharing the input state of the thread that
       has it lifts the restriction */
    BOOL attached = fg_thread && fg_thread != me && AttachThreadInput(me, fg_thread, TRUE);
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    BringWindowToTop(hwnd);
    SetForegroundWindow(hwnd);
    SetFocus(hwnd);
    if (attached) AttachThreadInput(me, fg_thread, FALSE);
}

static HWND WINAPI my_CreateWindowExA(DWORD ex, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h,
                                     HWND parent, HMENU menu, HINSTANCE inst, LPVOID param)
{
    DWORD fixed = ex & ~0x01000000;
    HWND hwnd = real_CreateWindowExA(fixed, cls, title, style, x, y, w, h, parent, menu, inst, param);
    log_debug("CreateWindowExA(ex 0x%lx -> 0x%lx, %s, style 0x%lx) = %p, error %lu", ex, fixed,
              HIWORD(cls) ? cls : "#atom", style, hwnd, hwnd ? 0 : GetLastError());
    if (hwnd && (fixed & WS_EX_TOPMOST)) bring_to_front(hwnd);
    return hwnd;
}

/* ---- builds ---- */

typedef struct {
    DWORD timestamp;
    const char *lang;
    const char *name;
    /* SwitchDriverScreen (it: FUN_004a93c0): the "software / hardware" choice at start-up. It stores the choice
       (1 software, 2 Direct3D) in a short and, for Direct3D, sets two flags to 0 and 1. */
    DWORD switch_screen, render_mode, flag0, flag1;
    /* Draw distance (it: addresses in FUN_0044e860, FUN_0045bc90, FUN_004549a0, FUN_00458030), see
       patch_draw_distance: where the normal pass picks level pieces (the two "lea eax, [r + r*4]"), where it fades
       polygons in (the "lea ecx, [eax*4 - 0x200]"), drops far polygons (three "shl eax, 2" and two
       "lea eax, [edx*4]"), the radius for objects (the "cdq ... sar eax, 2") and the "push 0x640" that sets the
       depth offset of the far scenery pass. */
    DWORD select[2], fade, cull[5], objects, scenery_depth;
} Build;

static const Build builds[] = {
    { 0x367800b1, "en", "English, 1998-12-16", 0x4a7600, 0x59f7f0, 0x573ff4, 0x573ff0,
      { 0x44d555, 0x44d56a }, 0x45a806, { 0x45aedc, 0x45cf6b, 0x45f8e6, 0x4608f8, 0x453131 }, 0x456cb4, 0x44db7e },
    { 0x370a14f2, "it", "Italian, 1999-04-06", 0x4a93c0, 0x5a8e00, 0x57843c, 0x578438,
      { 0x44e98e, 0x44e9a3 }, 0x45bca6, { 0x45c37c, 0x45e407, 0x460d7f, 0x461d9c, 0x4545ba }, 0x458144, 0x44efb7 },
};
static const Build *g_build;

static int __cdecl choose_hardware(void)
{
    *(short *)(ULONG_PTR)g_build->render_mode = 2;
    *(DWORD *)(ULONG_PTR)g_build->flag0 = 0;
    *(DWORD *)(ULONG_PTR)g_build->flag1 = 1;
    log_line("driver choice: Direct3D (the start-up screen is skipped)");
    return 2;
}

static void patch_jump(DWORD at, void *to)
{
    BYTE *p = (BYTE *)(ULONG_PTR)at;
    DWORD old;
    VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
    p[0] = 0xE9;
    *(DWORD *)(p + 1) = (DWORD)((BYTE *)to - (p + 5));
    VirtualProtect(p, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
}

/* [game] draw_distance, in percent. Each frame the game draws a normal pass, out to distance - 0x200 (distance =
   0x680 in Direct3D; a level piece's own offset byte * 8 brings it nearer, below 0 for big background pieces such as
   the ant hill trunk), and a quarter-scale far scenery pass for everything from distance - 0x100 on, pushed back in
   depth by 0x640 (Direct3D depth = (depth / 4 + offset) / 4096).
   Raising the distance itself put background pieces into the normal pass: the trunk lost its near polygons, then
   faded in like a ghost over the scenery. So the distance and the scenery pass stay as they are, and only the normal
   pass's checks are multiplied by K / 4: K = 5, 8 or 9 (125, 200, 225%), the factors that fit the fade-in's 7-byte
   lea. Background pieces stay out of it (a negative range stays negative). Objects get min(K, 6) / 4: farther, they
   would land behind the scenery's ground. The scenery's depth offset grows so that the normal pass, sending at most
   depth / 4 = 1152 * K / 4, stays in front of it; the scenery itself reaches depth / 4 + about 1800 at most. */
typedef struct { DWORD at; BYTE want[9], put[9]; int n; } Patch;

static void patch_draw_distance(const Build *b, const char *ini)
{
    int pct = GetPrivateProfileIntA("game", "draw_distance", 100, ini);
    int k = pct >= 225 ? 9 : pct >= 200 ? 8 : pct >= 125 ? 5 : 4;
    if (k == 4) return;
    int ko = k < 6 ? k : 6, m = (5 * k + 3) / 4, depth = 216 * k + 150 > 0x640 ? 216 * k + 150 : 0x640;
    static const BYTE fade_lea[10][3] = { [5] = { 0x8c, 0x80 }, [8] = { 0x0c, 0xc5 }, [9] = { 0x8c, 0xc0 } };
    Patch p[10] = {
        { b->select[0], { 0x8d, 0x04, 0x80 }, { 0x6b, 0xc0, (BYTE)m }, 3 },               /* imul eax, eax, m */
        { b->select[1], { 0x8d, 0x04, 0x89 }, { 0x6b, 0xc1, (BYTE)m }, 3 },               /* imul eax, ecx, m */
        { b->fade, { 0x8d, 0x0c, 0x85, 0x00, 0xfe, 0xff, 0xff },                          /* lea ecx, [eax*k - 0x200] */
          { 0x8d, fade_lea[k][0], fade_lea[k][1], 0x00, 0xfe, 0xff, 0xff }, 7 },
        { b->objects, { 0x99, 0x83, 0xe2, 0x03, 0x03, 0xc2, 0xc1, 0xf8, 0x02 },           /* imul eax, eax, ko; sar eax, 4 */
          { 0x6b, 0xc0, (BYTE)ko, 0xc1, 0xf8, 0x04, 0x0f, 0x1f, 0x00 }, 9 },
        { b->scenery_depth, { 0x40, 0x06, 0x00, 0x00 }, { (BYTE)depth, (BYTE)(depth >> 8), 0x00, 0x00 }, 4 },
    };
    int n = 5;
    for (int i = 0; i < 3; i++)                                                           /* imul eax, eax, k */
        p[n++] = (Patch){ b->cull[i], { 0xc1, 0xe0, 0x02 }, { 0x6b, 0xc0, (BYTE)k }, 3 };
    for (int i = 3; i < 5; i++)                                                           /* imul eax, edx, k */
        p[n++] = (Patch){ b->cull[i], { 0x8d, 0x04, 0x95, 0, 0, 0, 0 }, { 0x6b, 0xc2, (BYTE)k, 0x0f, 0x1f, 0x40, 0x00 }, 7 };
    for (int i = 0; i < n; i++) {
        if (memcmp((void *)(ULONG_PTR)p[i].at, p[i].want, p[i].n)) {
            log_line("draw distance: unexpected code at 0x%08lx, not patched", p[i].at);
            return;
        }
    }
    for (int i = 0; i < n; i++) {
        void *at = (void *)(ULONG_PTR)p[i].at;
        DWORD old;
        VirtualProtect(at, p[i].n, PAGE_EXECUTE_READWRITE, &old);
        memcpy(at, p[i].put, p[i].n);
        VirtualProtect(at, p[i].n, old, &old);
        FlushInstructionCache(GetCurrentProcess(), at, p[i].n);
    }
    log_line("draw distance: %d%% (objects %d%%, scenery depth offset %d)", k * 25, ko * 25, depth);
}

/* The load path buffer: "\pc\bugs\cd\" followed by zeros up to 128 bytes, in .data. */
static char *find_load_path(BYTE *base)
{
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    static const char want[] = "\\pc\\bugs\\cd\\";
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++) {
        if (memcmp(sec->Name, ".data", 6)) continue;
        BYTE *p = base + sec->VirtualAddress, *end = p + sec->Misc.VirtualSize - 128;
        for (; p < end; p++) {
            if (memcmp(p, want, sizeof want)) continue;
            BOOL zeros = TRUE;
            for (int j = sizeof want; j < 128 && zeros; j++) zeros = p[j] == 0;
            if (zeros) return (char *)p;
        }
    }
    return NULL;
}

void game_init(const char *dir, const char *ini)
{
    lstrcpynA(g_dir, dir, sizeof g_dir);
    HMODULE exe = GetModuleHandleA(NULL);
    BYTE *base = (BYTE *)exe;
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    const Build *b = NULL;
    for (int i = 0; i < ARRAYSIZE(builds); i++)
        if (builds[i].timestamp == nt->FileHeader.TimeDateStamp) b = &builds[i];
    if (!b) {
        log_line("unknown executable (time stamp 0x%08lx): not patched", nt->FileHeader.TimeDateStamp);
        return;
    }
    g_build = b;
    g_lang = b->lang;
    log_line("A Bug's Life, %s build", b->name);

    char driver[16];
    GetPrivateProfileStringA("game", "driver", "hardware", driver, sizeof driver, ini);
    static const BYTE prologue[] = { 0x81, 0xec, 0xe0, 0x00, 0x00, 0x00 };   /* sub esp, 0xe0 */
    if (lstrcmpiA(driver, "ask") && !memcmp((void *)(ULONG_PTR)b->switch_screen, prologue, sizeof prologue))
        patch_jump(b->switch_screen, choose_hardware);
    patch_draw_distance(b, ini);

    char *load_path = find_load_path(base);
    if (!load_path) {
        log_line("load path buffer not found: not patched");
        return;
    }
    DWORD old;
    VirtualProtect(load_path, 128, PAGE_READWRITE, &old);
    lstrcpyA(load_path, "?:\\data\\");
    VirtualProtect(load_path, 128, old, &old);

    hook_iat(exe, "KERNEL32.dll", "GetDriveTypeA", my_GetDriveTypeA, (void **)&real_GetDriveTypeA);
    hook_iat(exe, "KERNEL32.dll", "GetCurrentDirectoryA", my_GetCurrentDirectoryA, (void **)&real_GetCurrentDirectoryA);
    hook_iat(exe, "KERNEL32.dll", "CreateFileA", my_CreateFileA, (void **)&real_CreateFileA);
    hook_iat(exe, "KERNEL32.dll", "DeleteFileA", my_DeleteFileA, (void **)&real_DeleteFileA);
    hook_iat(exe, "KERNEL32.dll", "MultiByteToWideChar", my_MultiByteToWideChar, (void **)&real_MultiByteToWideChar);
    hook_iat(exe, "WINMM.dll", "mmioOpenA", my_mmioOpenA, (void **)&real_mmioOpenA);
    hook_iat(exe, "USER32.dll", "CreateWindowExA", my_CreateWindowExA, (void **)&real_CreateWindowExA);
    if (g_log_level >= 2)
        hook_iat(exe, "KERNEL32.dll", "OutputDebugStringA", my_OutputDebugStringA, (void **)&real_OutputDebugStringA);
    log_line("data: %s\\data\\%s over %s\\data\\common, saves in %s\\save\\%s", g_dir, g_lang, g_dir, g_dir, g_lang);
}
