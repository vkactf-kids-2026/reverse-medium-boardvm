#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <wchar.h>
#include "last_turn.c"

enum { ID_PLAY=101, ID_RESET=102, ID_MOVES=103, ID_RESULT=104 };
static const COLORREF BG=RGB(18,23,27), PANEL=RGB(26,33,37), INK=RGB(236,229,211);
static const COLORREF MUTED=RGB(151,164,166), GOLD=RGB(215,176,104), TEAL=RGB(101,194,170);
static HFONT regular, small_font, title_font, mono;
static HBRUSH panel_brush;
static HWND moves_edit, result_edit;
static uint64_t selected;
static unsigned cursor;
static const wchar_t *status=L"Смотритель ждёт вашего хода.";
static int won;

static void fill(HDC dc, RECT rect, COLORREF color) {
    HBRUSH brush=CreateSolidBrush(color);
    FillRect(dc,&rect,brush); DeleteObject(brush);
}
static void text_at(HDC dc, int x, int y, int w, int h, const wchar_t *s, HFONT font, COLORREF color) {
    RECT rect={x,y,x+w,y+h};
    SelectObject(dc,font); SetTextColor(dc,color); SetBkMode(dc,TRANSPARENT);
    DrawTextW(dc,s,-1,&rect,DT_LEFT|DT_WORDBREAK|DT_NOPREFIX);
}
static void outline(HDC dc, RECT rect, COLORREF color, int width) {
    HPEN pen=CreatePen(PS_SOLID,width,color);
    HGDIOBJ oldpen=SelectObject(dc,pen), oldbrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
    Rectangle(dc,rect.left,rect.top,rect.right,rect.bottom);
    SelectObject(dc,oldbrush); SelectObject(dc,oldpen); DeleteObject(pen);
}
static void board_view(HDC dc, int x, int y, int step, uint64_t board, int interactive, HWND hwnd) {
    for (unsigned i=0; i<64; ++i) {
        int cx=x+(int)(i%8)*step, cy=y+(int)(i/8)*step;
        RECT cell={cx+2,cy+2,cx+step-2,cy+step-2};
        int lit=(int)((board>>i)&1), chosen=interactive && ((selected>>i)&1);
        fill(dc,cell,chosen ? RGB(49,80,73) : lit ? RGB(91,78,54) : RGB(35,44,48));
        if (interactive) {
            wchar_t label[3]={(wchar_t)(L'A'+i%8),(wchar_t)(L'1'+i/8),0};
            text_at(dc,cx+10,cy+9,38,25,label,small_font,chosen?TEAL:INK);
            if (lit) fill(dc,(RECT){cx+11,cy+36,cx+18,cy+40},GOLD);
            if (chosen) {
                outline(dc,cell,TEAL,2);
                text_at(dc,cx+34,cy+30,16,20,L"+",small_font,TEAL);
            }
            if (i==cursor && GetFocus()==hwnd) {
                RECT focus={cx+5,cy+5,cx+step-5,cy+step-5};
                DrawFocusRect(dc,&focus);
            }
        }
    }
}
static void sync_moves(HWND hwnd) {
    wchar_t buf[256]; unsigned pos=0;
    for (unsigned i=0; i<64; ++i) if ((selected>>i)&1) {
        if (pos) buf[pos++]=L' ';
        buf[pos++]=(wchar_t)(L'A'+i%8); buf[pos++]=(wchar_t)(L'1'+i/8);
    }
    buf[pos]=0; SetWindowTextW(moves_edit,buf);
    SetWindowTextW(result_edit,L""); won=0;
    status=L"Карты выбраны. Сделайте ход, когда будете готовы.";
    InvalidateRect(hwnd,NULL,FALSE);
}
static void submit(HWND hwnd) {
    wchar_t wide[512]; char input[512]; uint64_t board, played;
    GetWindowTextW(moves_edit,wide,512);
    for (unsigned i=0;;++i) {
        if (wide[i]>127) { status=L"Используйте координаты A1–H8 через пробел."; goto invalid; }
        input[i]=(char)wide[i]; if (!wide[i]) break;
    }
    if (!parse_turn(input,&board,&played)) {
        status=L"Используйте координаты A1–H8 через пробел.";
        goto invalid;
    }
    selected=played;
    if (board != u64(cartridge + 24)) {
        status=L"Смотритель качает головой. Попробуйте другой набор.";
        goto invalid;
    }
    char flag[65536]; wchar_t display[65536];
    decrypt_flag(played,flag);
    MultiByteToWideChar(CP_UTF8,0,flag,-1,display,65536);
    SetWindowTextW(result_edit,display);
    status=L"Последняя партия за вами. Заберите свой приз."; won=1;
    InvalidateRect(hwnd,NULL,FALSE); return;
invalid:
    won=0; SetWindowTextW(result_edit,L""); InvalidateRect(hwnd,NULL,FALSE);
}
static void paint(HWND hwnd, HDC target) {
    RECT client; GetClientRect(hwnd,&client);
    HDC dc=CreateCompatibleDC(target);
    HBITMAP bitmap=CreateCompatibleBitmap(target,client.right,client.bottom);
    HGDIOBJ previous=SelectObject(dc,bitmap), previous_font=SelectObject(dc,regular);
    fill(dc,client,BG);
    fill(dc,(RECT){32,30,37,110},GOLD);
    text_at(dc,55,26,850,24,L"КЛУБ ЗАБЫТЫХ ИГР  /  АРХИВ № 64",small_font,GOLD);
    text_at(dc,52,55,850,60,L"Последняя партия",title_font,INK);
    text_at(dc,55,122,920,45,L"64 зачарованные карты. Одна верная расстановка. Страницы с правилами утеряны.",regular,MUTED);
    text_at(dc,55,188,470,30,L"01  ВЫБЕРИТЕ КАРТЫ",small_font,TEAL);
    text_at(dc,55,219,470,35,L"Нажмите на клетку, чтобы выбрать карту.",small_font,MUTED);
    board_view(dc,53,262,56,u64(cartridge+16),1,hwnd);
    text_at(dc,55,724,455,30,L"Золотая отметка — исходная фишка. Рамка — выбор.",small_font,MUTED);
    fill(dc,(RECT){552,185,998,711},PANEL);
    text_at(dc,578,205,390,28,L"02  ЦЕЛЬ СМОТРИТЕЛЯ",small_font,GOLD);
    board_view(dc,580,247,23,u64(cartridge+24),0,hwnd);
    text_at(dc,789,249,182,180,L"Приведите исходное поле к этому рисунку.\n\nЭффекты карт скрыты. Порядок карт не важен.",small_font,MUTED);
    text_at(dc,578,447,390,25,L"ВАШ НАБОР КАРТ",small_font,TEAL);
    text_at(dc,578,478,390,24,L"Можно вставить координаты A1 C3 H8.",small_font,MUTED);
    text_at(dc,578,648,390,55,status,small_font,won?TEAL:MUTED);
    text_at(dc,578,728,390,24,L"ПРИЗ СМОТРИТЕЛЯ",small_font,GOLD);
    BitBlt(target,0,0,client.right,client.bottom,dc,0,0,SRCCOPY);
    SelectObject(dc,previous_font); SelectObject(dc,previous); DeleteObject(bitmap); DeleteDC(dc);
}
static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        regular=CreateFontW(-18,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        small_font=CreateFontW(-15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        title_font=CreateFontW(-42,0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Georgia");
        mono=CreateFontW(-16,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Consolas");
        panel_brush=CreateSolidBrush(PANEL);
        moves_edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_BORDER|ES_MULTILINE|ES_AUTOVSCROLL,
            578,509,392,64,hwnd,(HMENU)(INT_PTR)ID_MOVES,NULL,NULL);
        SendMessageW(moves_edit,EM_SETLIMITTEXT,500,0);
        SendMessageW(moves_edit,WM_SETFONT,(WPARAM)mono,TRUE);
        HWND play=CreateWindowW(L"BUTTON",L"Сыграть",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            578,590,238,43,hwnd,(HMENU)(INT_PTR)ID_PLAY,NULL,NULL);
        HWND reset=CreateWindowW(L"BUTTON",L"Сбросить",WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,
            828,590,142,43,hwnd,(HMENU)(INT_PTR)ID_RESET,NULL,NULL);
        SendMessageW(play,WM_SETFONT,(WPARAM)regular,TRUE);
        SendMessageW(reset,WM_SETFONT,(WPARAM)regular,TRUE);
        result_edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_READONLY|ES_AUTOHSCROLL,
            578,758,392,28,hwnd,(HMENU)(INT_PTR)ID_RESULT,NULL,NULL);
        SendMessageW(result_edit,WM_SETFONT,(WPARAM)mono,TRUE);
        return 0;
    }
    case WM_PAINT: { PAINTSTRUCT ps; HDC dc=BeginPaint(hwnd,&ps); paint(hwnd,dc); EndPaint(hwnd,&ps); return 0; }
    case WM_ERASEBKGND: return 1;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp,lp==(LPARAM)result_edit?TEAL:INK);
        SetBkColor((HDC)wp,PANEL); return (LRESULT)panel_brush;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *item=(DRAWITEMSTRUCT *)lp;
        int primary=item->CtlID==ID_PLAY;
        fill(item->hDC,item->rcItem,primary?GOLD:RGB(43,54,57));
        if (item->itemState&ODS_SELECTED) outline(item->hDC,item->rcItem,TEAL,3);
        RECT r=item->rcItem;
        SelectObject(item->hDC,regular); SetBkMode(item->hDC,TRANSPARENT);
        SetTextColor(item->hDC,primary?BG:INK);
        DrawTextW(item->hDC,primary?L"Сыграть":L"Сбросить",-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        if (item->itemState&ODS_FOCUS) { InflateRect(&r,-4,-4); DrawFocusRect(item->hDC,&r); }
        return TRUE;
    }
    case WM_LBUTTONDOWN: {
        int x=GET_X_LPARAM(lp)-53, y=GET_Y_LPARAM(lp)-262;
        if (x>=0 && x<448 && y>=0 && y<448) {
            cursor=(unsigned)(y/56*8+x/56); selected^=UINT64_C(1)<<cursor;
            SetFocus(hwnd); sync_moves(hwnd);
        }
        return 0;
    }
    case WM_KEYDOWN:
        if (wp==VK_LEFT) cursor=(cursor+63)%64;
        else if (wp==VK_RIGHT) cursor=(cursor+1)%64;
        else if (wp==VK_UP) cursor=(cursor+56)%64;
        else if (wp==VK_DOWN) cursor=(cursor+8)%64;
        else if (wp==VK_SPACE) { selected^=UINT64_C(1)<<cursor; sync_moves(hwnd); }
        else if (wp==VK_RETURN) submit(hwnd);
        InvalidateRect(hwnd,NULL,FALSE); return 0;
    case WM_SETFOCUS:
    case WM_KILLFOCUS: InvalidateRect(hwnd,NULL,FALSE); return 0;
    case WM_COMMAND:
        if (LOWORD(wp)==ID_PLAY) submit(hwnd);
        else if (LOWORD(wp)==ID_RESET) { selected=0; sync_moves(hwnd); SetFocus(hwnd); }
        else if (LOWORD(wp)==ID_MOVES && HIWORD(wp)==EN_CHANGE) {
            won=0; SetWindowTextW(result_edit,L"");
            status=L"Набор изменён. Нажмите «Сыграть» для проверки.";
            wchar_t wide[512]; char input[512]; uint64_t board, mask;
            GetWindowTextW(moves_edit,wide,512);
            int ascii=1;
            for (unsigned i=0;;++i) { if (wide[i]>127) ascii=0; input[i]=(char)wide[i]; if (!wide[i]) break; }
            if (ascii && parse_turn(input,&board,&mask)) selected=mask;
            InvalidateRect(hwnd,NULL,FALSE);
        }
        return 0;
    case WM_DESTROY:
        DeleteObject(regular); DeleteObject(small_font); DeleteObject(title_font); DeleteObject(mono);
        DeleteObject(panel_brush); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR args, int show) {
    (void)previous; (void)args;
    SetProcessDPIAware();
    WNDCLASSW wc={0}; wc.lpfnWndProc=window_proc; wc.hInstance=instance;
    wc.hCursor=LoadCursor(NULL,IDC_ARROW); wc.hIcon=LoadIcon(NULL,IDI_APPLICATION);
    wc.lpszClassName=L"LastTurnBoardWindow";
    if (!RegisterClassW(&wc)) return 1;
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT rect={0,0,1030,811}; AdjustWindowRect(&rect,style,FALSE);
    HWND hwnd=CreateWindowW(wc.lpszClassName,L"Последняя партия · Клуб забытых игр",style,
        CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,NULL,NULL,instance,NULL);
    if (!hwnd) return 1;
    ShowWindow(hwnd,show); UpdateWindow(hwnd);
    MSG message;
    while (GetMessageW(&message,NULL,0,0)>0) {
        if (message.message==WM_KEYDOWN && message.wParam==VK_RETURN) { submit(hwnd); continue; }
        if (!IsDialogMessageW(hwnd,&message)) { TranslateMessage(&message); DispatchMessageW(&message); }
    }
    return (int)message.wParam;
}
