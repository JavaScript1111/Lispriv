/* display the game's exit message as a Windows notification. */
#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#include <string.h>
#include <wchar.h>

#include "platform/pc/pc_icon.h"

static int pc_notice_utf8(const char *text, WCHAR *out, int cap) {
    if (!text || !out || cap < 1)
        return 0;
    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, out, cap) > 0;
}

void bye_notice_show(const char *text) {
    NOTIFYICONDATAW notice;
    HINSTANCE instance = GetModuleHandleW(NULL);
    HWND hwnd = FindWindowW(L"CubicBattle4PC", NULL);
    if (!hwnd)
        hwnd = GetDesktopWindow();
    memset(&notice, 0, sizeof(notice));
    notice.cbSize = sizeof(notice);
    notice.hWnd = hwnd;
    notice.uID = 1;
    notice.hIcon = (HICON)LoadImageW(instance, MAKEINTRESOURCEW(PC_ICON_ID), IMAGE_ICON,
                                     GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
                                     LR_DEFAULTCOLOR | LR_SHARED);
    if (!notice.hIcon)
        notice.hIcon = LoadIconW(NULL, MAKEINTRESOURCEW(32512));
    notice.uFlags = NIF_ICON | NIF_TIP;
    wcscpy(notice.szTip, L"Cubic Battle 4");
    if (!Shell_NotifyIconW(NIM_ADD, &notice))
        return;

    notice.uFlags = NIF_INFO;
    notice.dwInfoFlags = NIIF_INFO;
    wcscpy(notice.szInfoTitle, L"Cubic Battle 4");
    if (!pc_notice_utf8(text, notice.szInfo, (int)(sizeof(notice.szInfo) / sizeof(notice.szInfo[0])))) {
        (void)Shell_NotifyIconW(NIM_DELETE, &notice);
        return;
    }
    (void)Shell_NotifyIconW(NIM_MODIFY, &notice);
}
#else
void bye_notice_show(const char *text) { (void)text; }
#endif
