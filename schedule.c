/*
 * 日程管理工具 (Schedule Manager) - Windows GUI 版
 * 纯 Win32 API，无需 .rc 资源文件，无需额外依赖
 *
 * 编译: gcc -o schedule.exe schedule.c -mwindows -lcomctl32 -O2
 * 双击 compile.bat 也可编译
 *
 * 中文处理：源文件 UTF-8，内部使用 UTF-16 (WCHAR)，
 * 文件存储使用 UTF-8 以兼容 CLI 版格式。
 */

#define WIN32_LEAN_AND_MEAN
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#pragma comment(lib, "comctl32.lib")

#define MAX_EVENTS 200
#define STR_LEN    100
#define DESC_LEN   500
#define DATA_FILE  L"schedule.dat"

/* ==================== 数据结构 ==================== */

typedef struct {
    int   id;
    WCHAR date[11];        // YYYY-MM-DD
    WCHAR time[6];         // HH:MM
    WCHAR title[STR_LEN];
    WCHAR description[DESC_LEN];
    int   priority;        // 1~5
    BOOL  active;
} Event;

static Event  events[MAX_EVENTS];
static int    event_count = 0;
static int    next_id = 1;

/* ==================== 全局句柄 ==================== */

static HINSTANCE g_hInst    = NULL;
static HWND      g_hMain    = NULL;
static HWND      g_hList    = NULL;
static HWND      g_hStatus  = NULL;

/* ==================== 对话框模态管理 ==================== */

static BOOL g_dlgResult = FALSE;

/* ==================== 排序 ==================== */

static int cmp_dt(const void *a, const void *b) {
    const Event *ea = (const Event*)a, *eb = (const Event*)b;
    if (!ea->active) return 1;  if (!eb->active) return -1;
    int c = wcscmp(ea->date, eb->date);
    return c ? c : wcscmp(ea->time, eb->time);
}

static void sort_events(void) {
    qsort(events, event_count, sizeof(Event), cmp_dt);
}

/* ==================== 数据持久化（UTF-8 文件格式） ==================== */

static void load_events(void) {
    FILE *fp = _wfopen(DATA_FILE, L"rb");
    if (!fp) return;
    int cnt, nid;
    if (fread(&cnt, sizeof(int), 1, fp) != 1) { fclose(fp); return; }
    if (fread(&nid, sizeof(int), 1, fp) != 1) { fclose(fp); return; }
    if (cnt < 0 || cnt > MAX_EVENTS) { fclose(fp); return; }

    for (int i = 0; i < cnt && i < MAX_EVENTS; i++) {
        int id, pri, act, len;
        char date[20], time[20], title[STR_LEN*3], desc[DESC_LEN*3];
        if (fread(&id, sizeof(int),1,fp)!=1) break;
        if (fread(&pri, sizeof(int),1,fp)!=1) break;
        if (fread(&act, sizeof(int),1,fp)!=1) break;
        if (fread(&len, sizeof(int),1,fp)!=1||len<=0||len>20) break;
        if (fread(date,1,len,fp)!=(size_t)len) break; date[len]='\0';
        if (fread(&len,sizeof(int),1,fp)!=1||len<=0||len>20) break;
        if (fread(time,1,len,fp)!=(size_t)len) break; time[len]='\0';
        if (fread(&len,sizeof(int),1,fp)!=1||len<=0||len>(int)sizeof(title)) break;
        if (fread(title,1,len,fp)!=(size_t)len) break; title[len]='\0';
        if (fread(&len,sizeof(int),1,fp)!=1||len<0||len>(int)sizeof(desc)) break;
        if(len>0&&fread(desc,1,len,fp)!=(size_t)len) break;
        if(len>0) desc[len]='\0'; else desc[0]='\0';
        events[event_count].id=id; events[event_count].priority=pri;
        events[event_count].active=act;
        MultiByteToWideChar(CP_UTF8,0,date,-1,events[event_count].date,11);
        MultiByteToWideChar(CP_UTF8,0,time,-1,events[event_count].time,6);
        MultiByteToWideChar(CP_UTF8,0,title,-1,events[event_count].title,STR_LEN);
        if(desc[0]) MultiByteToWideChar(CP_UTF8,0,desc,-1,events[event_count].description,DESC_LEN);
        else events[event_count].description[0]=L'\0';
        event_count++;
    }
    next_id = nid; fclose(fp);
}

static void save_events(void) {
    int wc = 0; for(int i=0;i<event_count;i++) if(events[i].active) wc++;
    FILE *fp = _wfopen(DATA_FILE, L"wb");
    if(!fp) return;
    fwrite(&wc,sizeof(int),1,fp); fwrite(&next_id,sizeof(int),1,fp);
    for(int i=0;i<event_count;i++) {
        if(!events[i].active) continue;
        char date[20],time[20],title[STR_LEN*3],desc[DESC_LEN*3];
        WideCharToMultiByte(CP_UTF8,0,events[i].date,-1,date,sizeof(date),NULL,NULL);
        WideCharToMultiByte(CP_UTF8,0,events[i].time,-1,time,sizeof(time),NULL,NULL);
        WideCharToMultiByte(CP_UTF8,0,events[i].title,-1,title,sizeof(title),NULL,NULL);
        WideCharToMultiByte(CP_UTF8,0,events[i].description,-1,desc,sizeof(desc),NULL,NULL);
        int len;
        fwrite(&events[i].id,sizeof(int),1,fp);
        fwrite(&events[i].priority,sizeof(int),1,fp);
        fwrite(&events[i].active,sizeof(int),1,fp);
        len=(int)strlen(date)+1; fwrite(&len,sizeof(int),1,fp); fwrite(date,1,len,fp);
        len=(int)strlen(time)+1; fwrite(&len,sizeof(int),1,fp); fwrite(time,1,len,fp);
        len=(int)strlen(title)+1; fwrite(&len,sizeof(int),1,fp); fwrite(title,1,len,fp);
        len=(int)strlen(desc)+1; fwrite(&len,sizeof(int),1,fp);
        if(len>1) fwrite(desc,1,len,fp);
    }
    fclose(fp);
}

/* ==================== ListView 操作 ==================== */

static void refresh_list(void) {
    if(!g_hList) return;
    SendMessage(g_hList, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g_hList);
    sort_events();
    LVITEMW lvi; WCHAR buf[64]; int row=0;
    for(int i=0;i<event_count;i++) {
        if(!events[i].active) continue;
        lvi.mask=LVIF_TEXT; lvi.iItem=row; lvi.iSubItem=0;
        wsprintfW(buf,L"%d",events[i].id); lvi.pszText=buf;
        ListView_InsertItem(g_hList,&lvi);
        ListView_SetItemText(g_hList,row,1,events[i].date);
        ListView_SetItemText(g_hList,row,2,events[i].time);
        ListView_SetItemText(g_hList,row,3,events[i].title);
        WCHAR ds[60]; wcsncpy(ds,events[i].description,55); ds[55]=0;
        if(wcslen(events[i].description)>55) wcscat(ds,L"...");
        ListView_SetItemText(g_hList,row,4,ds);
        wsprintfW(buf,L"%d",events[i].priority);
        ListView_SetItemText(g_hList,row,5,buf);
        row++;
    }
    SendMessage(g_hList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_hList,NULL,TRUE);
    if(g_hStatus) {
        wsprintfW(buf,L"共 %d 条日程",row);
        SendMessageW(g_hStatus,SB_SETTEXTW,0,(LPARAM)buf);
    }
}

static int sel_id(void) {
    int s=ListView_GetNextItem(g_hList,-1,LVNI_SELECTED);
    if(s<0) return -1;
    WCHAR b[32]; ListView_GetItemText(g_hList,s,0,b,32); return _wtoi(b);
}

static Event* find_evt(int id) {
    for(int i=0;i<event_count;i++)
        if(events[i].active&&events[i].id==id) return &events[i];
    return NULL;
}

/* ==================== 自定义对话框（无资源文件） ==================== */

/* 输入对话框（添加/编辑日程） */
static LRESULT CALLBACK InputWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    static Event *edit_target;
    enum { IDC_DT=2001, IDC_TM=2002, IDC_TL=2003, IDC_DS=2004, IDC_PR=2005,
           IDC_OK=2010, IDC_CL=2011 };

    switch(msg) {
    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW*)lParam;
        edit_target = (Event*)cs->lpCreateParams;

        int x0=15, y0=15, lw=60, ew=280, lh=22, gap=28;

        CreateWindowExW(0,L"STATIC",L"日期:",
            WS_CHILD|WS_VISIBLE, x0,y0,lw,lh,hWnd,0,g_hInst,0);
        CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP, x0+lw+5,y0,ew,lh,hWnd,(HMENU)IDC_DT,g_hInst,0);
        y0+=gap;

        CreateWindowExW(0,L"STATIC",L"时间:",
            WS_CHILD|WS_VISIBLE, x0,y0,lw,lh,hWnd,0,g_hInst,0);
        CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP, x0+lw+5,y0,ew,lh,hWnd,(HMENU)IDC_TM,g_hInst,0);
        y0+=gap;

        CreateWindowExW(0,L"STATIC",L"标题:",
            WS_CHILD|WS_VISIBLE, x0,y0,lw,lh,hWnd,0,g_hInst,0);
        CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP, x0+lw+5,y0,ew,lh,hWnd,(HMENU)IDC_TL,g_hInst,0);
        y0+=gap;

        CreateWindowExW(0,L"STATIC",L"描述:",
            WS_CHILD|WS_VISIBLE, x0,y0,lw,lh,hWnd,0,g_hInst,0);
        CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL,
            x0+lw+5,y0,ew,80,hWnd,(HMENU)IDC_DS,g_hInst,0);
        y0+=88;

        CreateWindowExW(0,L"STATIC",L"优先:",
            WS_CHILD|WS_VISIBLE, x0,y0,lw,lh,hWnd,0,g_hInst,0);
        HWND hPr = CreateWindowExW(WS_EX_CLIENTEDGE,L"COMBOBOX",L"",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|CBS_DROPDOWNLIST,
            x0+lw+5,y0,120,120,hWnd,(HMENU)IDC_PR,g_hInst,0);
        LPCWSTR pl[]={L"1 - 最重要",L"2 - 高",L"3 - 中",L"4 - 低",L"5 - 最低"};
        for(int i=0;i<5;i++) SendMessage(hPr,CB_ADDSTRING,0,(LPARAM)pl[i]);

        y0+=gap+5;

        CreateWindowExW(0,L"BUTTON",L"确定",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_DEFPUSHBUTTON,
            200,y0,70,28,hWnd,(HMENU)IDC_OK,g_hInst,0);
        CreateWindowExW(0,L"BUTTON",L"取消",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP,
            280,y0,70,28,hWnd,(HMENU)IDC_CL,g_hInst,0);

        /* 填充数据 */
        if(edit_target) {
            SetDlgItemTextW(hWnd,IDC_DT,edit_target->date);
            SetDlgItemTextW(hWnd,IDC_TM,edit_target->time);
            SetDlgItemTextW(hWnd,IDC_TL,edit_target->title);
            SetDlgItemTextW(hWnd,IDC_DS,edit_target->description);
            SendMessage(hPr,CB_SETCURSEL,edit_target->priority-1,0);
        } else {
            time_t t=time(NULL); struct tm *ti=localtime(&t);
            WCHAR b[32];
            swprintf(b,32,L"%04d-%02d-%02d",ti->tm_year+1900,ti->tm_mon+1,ti->tm_mday);
            SetDlgItemTextW(hWnd,IDC_DT,b);
            swprintf(b,32,L"%02d:%02d",ti->tm_hour,ti->tm_min);
            SetDlgItemTextW(hWnd,IDC_TM,b);
            SendMessage(hPr,CB_SETCURSEL,2,0);
        }
        return 0;
    }
    case WM_COMMAND: {
        int cid = LOWORD(wParam);
        if(cid==IDC_OK) {
            WCHAR dt[16],tm[16],tl[STR_LEN],ds[DESC_LEN];
            GetDlgItemTextW(hWnd,IDC_DT,dt,16);
            GetDlgItemTextW(hWnd,IDC_TM,tm,16);
            GetDlgItemTextW(hWnd,IDC_TL,tl,STR_LEN);
            GetDlgItemTextW(hWnd,IDC_DS,ds,DESC_LEN);
            int pr=(int)SendMessage(GetDlgItem(hWnd,IDC_PR),CB_GETCURSEL,0,0)+1;

            if(wcslen(dt)==0||wcslen(tm)==0||wcslen(tl)==0) {
                MessageBoxW(hWnd,L"日期、时间和标题不能为空！",
                           L"提示",MB_ICONWARNING); return 0;
            }
            if(pr<1||pr>5) pr=3;

            if(edit_target) {
                wcscpy(edit_target->date,dt);
                wcscpy(edit_target->time,tm);
                wcscpy(edit_target->title,tl);
                wcscpy(edit_target->description,ds);
                edit_target->priority=pr;
            } else {
                if(event_count>=MAX_EVENTS) {
                    MessageBoxW(hWnd,L"日程已满！",L"错误",MB_ICONERROR);
                    return 0;
                }
                Event e; memset(&e,0,sizeof(e));
                e.id=next_id++; e.active=TRUE; e.priority=pr;
                wcscpy(e.date,dt); wcscpy(e.time,tm);
                wcscpy(e.title,tl); wcscpy(e.description,ds);
                events[event_count++]=e;
            }
            save_events();
            g_dlgResult=TRUE;
            DestroyWindow(hWnd);
            return 0;
        }
        if(cid==IDC_CL) { g_dlgResult=FALSE; DestroyWindow(hWnd); return 0; }
        return 0;
    }
    case WM_CLOSE: { g_dlgResult=FALSE; DestroyWindow(hWnd); return 0; }
    }
    return DefWindowProcW(hWnd,msg,wParam,lParam);
}

/* 搜索对话框 */
static LRESULT CALLBACK SearchWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    enum { IDC_KW=2101, IDC_OK=2110, IDC_CL=2111 };

    switch(msg) {
    case WM_CREATE: {
        CreateWindowExW(0,L"STATIC",L"请输入日期或关键词搜索：",
            WS_CHILD|WS_VISIBLE,15,20,300,22,hWnd,0,g_hInst,0);
        CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP,15,48,350,24,hWnd,(HMENU)IDC_KW,g_hInst,0);
        CreateWindowExW(0,L"BUTTON",L"搜索",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_DEFPUSHBUTTON,
            200,85,70,28,hWnd,(HMENU)IDC_OK,g_hInst,0);
        CreateWindowExW(0,L"BUTTON",L"取消",
            WS_CHILD|WS_VISIBLE|WS_TABSTOP,
            280,85,70,28,hWnd,(HMENU)IDC_CL,g_hInst,0);
        return 0;
    }
    case WM_COMMAND: {
        int cid=LOWORD(wParam);
        if(cid==IDC_OK) {
            WCHAR kw[DESC_LEN]; GetDlgItemTextW(hWnd,IDC_KW,kw,DESC_LEN);
            if(wcslen(kw)==0) {
                MessageBoxW(hWnd,L"请输入关键词！",L"提示",MB_ICONINFORMATION);
                return 0;
            }
            WCHAR buf[4096]=L"",ln[256];
            swprintf(buf,4096,L"搜索结果: \"%s\"\n\n",kw);
            int cnt=0;
            for(int i=0;i<event_count;i++) {
                if(!events[i].active) continue;
                if(wcsstr(events[i].title,kw)||wcsstr(events[i].description,kw)||
                   wcscmp(events[i].date,kw)==0) {
                    cnt++;
                    swprintf(ln,256,L"[%d] %s %s  %s\n",events[i].id,
                             events[i].date,events[i].time,events[i].title);
                    wcscat(buf,ln);
                }
            }
            if(cnt==0) swprintf(buf,4096,L"未找到匹配 \"%s\" 的日程。",kw);
            else { WCHAR t[32]; swprintf(t,32,L"\n\n共找到 %d 条",cnt); wcscat(buf,t); }
            MessageBoxW(hWnd,buf,L"搜索结果",MB_OK);
            g_dlgResult=TRUE; DestroyWindow(hWnd);
            return 0;
        }
        if(cid==IDC_CL) { g_dlgResult=FALSE; DestroyWindow(hWnd); return 0; }
        return 0;
    }
    case WM_CLOSE: { g_dlgResult=FALSE; DestroyWindow(hWnd); return 0; }
    }
    return DefWindowProcW(hWnd,msg,wParam,lParam);
}

/* 打开模态对话框 */
static BOOL show_dialog(HWND parent, WNDPROC proc, LPCWSTR title,
                        int w, int h, void *param) {
    HWND hDlg = CreateWindowExW(WS_EX_DLGMODALFRAME, L"STATIC", title,
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        CW_USEDEFAULT, CW_USEDEFAULT, w, h,
        parent, NULL, g_hInst, NULL);
    if (!hDlg) return FALSE;

    SetWindowLongPtrW(hDlg, GWLP_WNDPROC, (LONG_PTR)proc);

    EnableWindow(parent, FALSE);
    g_dlgResult = FALSE;

    CREATESTRUCTW cs; memset(&cs,0,sizeof(cs));
    cs.lpCreateParams = param;
    SendMessageW(hDlg, WM_CREATE, 0, (LPARAM)&cs);

    /* 居中 */
    RECT pr, dr; GetWindowRect(parent, &pr); GetWindowRect(hDlg, &dr);
    int dx = (pr.right-pr.left-(dr.right-dr.left))/2;
    int dy = (pr.bottom-pr.top-(dr.bottom-dr.top))/2;
    SetWindowPos(hDlg, NULL, pr.left+dx, pr.top+dy, 0, 0, SWP_NOSIZE|SWP_NOZORDER);

    ShowWindow(hDlg, SW_SHOW);
    UpdateWindow(hDlg);

    /* 模态消息循环 */
    MSG msg;
    while(IsWindow(hDlg)) {
        while(PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
            if(msg.message==WM_QUIT) { PostQuitMessage((int)msg.wParam); return g_dlgResult; }
            if(IsDialogMessage(hDlg, &msg)) continue;
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        WaitMessage();
    }

    EnableWindow(parent, TRUE);
    SetForegroundWindow(parent);
    return g_dlgResult;
}

/* ==================== 主窗口过程 ==================== */

static LRESULT CALLBACK MainProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch(msg) {
    case WM_CREATE: {
        struct { LPCWSTR label; int id; } btns[] = {
            {L"添加",1001},{L"编辑",1002},
            {L"删除",1003},{L"搜索",1004},
            {L"今日",1005},{L"刷新",1006}
        };
        for(int i=0;i<6;i++)
            CreateWindowExW(0,L"BUTTON",btns[i].label,
                WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,
                10+i*85,10,75,30,hWnd,(HMENU)(INT_PTR)btns[i].id,g_hInst,0);

        g_hList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL,
            WS_CHILD|WS_VISIBLE|LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS,
            10,50,780,430,hWnd,(HMENU)2001,g_hInst,0);

        LVCOLUMNW lvc; lvc.mask=LVCF_TEXT|LVCF_WIDTH|LVCF_SUBITEM;
        int ws[]={50,100,70,200,250,60};
        LPCWSTR hd[]={L"ID",L"日期",L"时间",L"标题",L"描述",L"优先"};
        for(int i=0;i<6;i++){
            lvc.pszText=(LPWSTR)hd[i];lvc.cx=ws[i];
            ListView_InsertColumn(g_hList,i,&lvc);
        }
        ListView_SetExtendedListViewStyle(g_hList,
            LVS_EX_FULLROWSELECT|LVS_EX_GRIDLINES);

        g_hStatus = CreateWindowExW(0, STATUSCLASSNAMEW, NULL,
            WS_CHILD|WS_VISIBLE|SBARS_SIZEGRIP,0,0,0,0,hWnd,0,g_hInst,0);

        load_events(); refresh_list();
        return 0;
    }

    case WM_SIZE: {
        RECT rc; GetClientRect(hWnd,&rc);
        if(g_hList)
            SetWindowPos(g_hList,0,10,50,rc.right-20,rc.bottom-100,SWP_NOZORDER);
        if(g_hStatus) {
            SendMessage(g_hStatus,WM_SIZE,0,0);
            int p[]={300,-1}; SendMessage(g_hStatus,SB_SETPARTS,2,(LPARAM)p);
        }
        return 0;
    }

    case WM_COMMAND: {
        int id=LOWORD(wParam);
        switch(id) {
        case 1001:
            show_dialog(hWnd, InputWndProc, L"添加日程", 400, 290, NULL);
            refresh_list(); break;
        case 1002: {
            int eid=sel_id();
            if(eid<0){
                MessageBoxW(hWnd,L"请先选择一个日程！",L"提示",MB_ICONINFORMATION);
                break;
            }
            Event *evt=find_evt(eid);
            if(evt){
                show_dialog(hWnd,InputWndProc,L"编辑日程",400,290,evt);
                refresh_list();
            }
            break;
        }
        case 1003: {
            int eid=sel_id();
            if(eid<0){
                MessageBoxW(hWnd,L"请先选择一个日程！",L"提示",MB_ICONINFORMATION);
                break;
            }
            Event *evt=find_evt(eid); if(!evt) break;
            WCHAR m[128];
            swprintf(m,128,L"确定删除 \"%s\" (ID:%d) 吗？",evt->title,eid);
            if(MessageBoxW(hWnd,m,L"确认删除",
                           MB_YESNO|MB_ICONQUESTION)==IDYES)
                {evt->active=FALSE;save_events();refresh_list();}
            break;
        }
        case 1004:
            show_dialog(hWnd, SearchWndProc, L"搜索日程", 400, 150, NULL);
            break;
        case 1005: {
            time_t t=time(NULL); struct tm *ti=localtime(&t);
            WCHAR td[16];
            swprintf(td,16,L"%04d-%02d-%02d",
                     ti->tm_year+1900,ti->tm_mon+1,ti->tm_mday);
            WCHAR buf[4096]=L"",ln[256]; int cnt=0;
            for(int i=0;i<event_count;i++) {
                if(!events[i].active) continue;
                if(wcscmp(events[i].date,td)==0) {
                    cnt++;
                    swprintf(ln,256,L"[%d] %s  %s\n",
                             events[i].id,events[i].time,events[i].title);
                    wcscat(buf,ln);
                }
            }
            if(cnt==0)
                swprintf(buf,4096,L"今天没有日程安排。\n\n日期: %s",td);
            else {WCHAR t[32];swprintf(t,32,L"\n共 %d 项日程",cnt);wcscat(buf,t);}
            MessageBoxW(hWnd,buf,L"今日日程",MB_OK);
            break;
        }
        case 1006: refresh_list(); break;
        }
        return 0;
    }

    case WM_NOTIFY: {
        NMHDR *nm=(NMHDR*)lParam;
        if(nm->idFrom==2001&&nm->code==NM_DBLCLK) {
            int eid=sel_id();
            Event *evt=find_evt(eid);
            if(evt){
                show_dialog(hWnd,InputWndProc,L"编辑日程",400,290,evt);
                refresh_list();
            }
        }
        return 0;
    }

    case WM_CLOSE: DestroyWindow(hWnd); return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hWnd,msg,wParam,lParam);
}

/* ==================== 入口 ==================== */

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd, int show) {
    (void)hPrev; (void)cmd;
    g_hInst = hInst;

    INITCOMMONCONTROLSEX icc;
    icc.dwSize=sizeof(icc);
    icc.dwICC=ICC_LISTVIEW_CLASSES|ICC_BAR_CLASSES;
    InitCommonControlsEx(&icc);

    WNDCLASSW wc={0};
    wc.style=CS_HREDRAW|CS_VREDRAW;
    wc.lpfnWndProc=MainProc;
    wc.hInstance=hInst;
    wc.hCursor=LoadCursor(NULL,IDC_ARROW);
    wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
    wc.lpszClassName=L"ScheduleMgrClass";
    RegisterClassW(&wc);

    g_hMain=CreateWindowExW(0,L"ScheduleMgrClass",
        L"日程管理工具 v1.0",
        WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        CW_USEDEFAULT,CW_USEDEFAULT,830,560,
        NULL,NULL,hInst,NULL);
    if(!g_hMain) return 1;

    ShowWindow(g_hMain,show);
    UpdateWindow(g_hMain);

    MSG msg;
    while(GetMessage(&msg,NULL,0,0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}
