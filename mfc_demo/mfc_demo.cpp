// mfc_demo.cpp : 定义应用程序的入口点。
//

#include "framework.h"
#include "mfc_demo.h"
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>

#define MAX_LOADSTRING 100

// 全局变量:
HINSTANCE hInst;                                // 当前实例
WCHAR szTitle[MAX_LOADSTRING];                  // 标题栏文本
WCHAR szWindowClass[MAX_LOADSTRING];            // 主窗口类名

HWND hEdit1, hEdit2;
HWND hStatic1, hStatic2;
std::wstring g_strFile1, g_strFile2;
std::vector<bool> g_diffLines1, g_diffLines2;

// 此代码模块中包含的函数的前向声明:
ATOM                MyRegisterClass(HINSTANCE hInstance);
BOOL                InitInstance(HINSTANCE, int);
LRESULT CALLBACK    WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK    About(HWND, UINT, WPARAM, LPARAM);

// 辅助函数声明
std::wstring OpenTextFile(HWND hWnd);
void CompareFiles();
void DisplayDiff();
std::vector<std::wstring> SplitLines(const std::wstring& str);
std::wstring JoinLines(const std::vector<std::wstring>& lines);
void SetRichEditText(HWND hRichEdit, const std::wstring& text, const std::vector<bool>& diffLines);
void CreateRichEditControls(HWND hParent);

int APIENTRY wWinMain(_In_ HINSTANCE hInstance,
                     _In_opt_ HINSTANCE hPrevInstance,
                     _In_ LPWSTR    lpCmdLine,
                     _In_ int       nCmdShow)
{
    UNREFERENCED_PARAMETER(hPrevInstance);
    UNREFERENCED_PARAMETER(lpCmdLine);

    // 初始化Rich Edit库
    LoadLibrary(L"Msftedit.dll");

    // 初始化全局字符串
    LoadStringW(hInstance, IDS_APP_TITLE, szTitle, MAX_LOADSTRING);
    LoadStringW(hInstance, IDC_MFCDEMO, szWindowClass, MAX_LOADSTRING);
    MyRegisterClass(hInstance);

    // 执行应用程序初始化:
    if (!InitInstance (hInstance, nCmdShow))
    {
        return FALSE;
    }

    HACCEL hAccelTable = LoadAccelerators(hInstance, MAKEINTRESOURCE(IDC_MFCDEMO));

    MSG msg;

    // 主消息循环:
    while (GetMessage(&msg, nullptr, 0, 0))
    {
        if (!TranslateAccelerator(msg.hwnd, hAccelTable, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    return (int) msg.wParam;
}


//
//  函数: MyRegisterClass()
//
//  目标: 注册窗口类。
//
ATOM MyRegisterClass(HINSTANCE hInstance)
{
    WNDCLASSEXW wcex;

    wcex.cbSize = sizeof(WNDCLASSEX);

    wcex.style          = CS_HREDRAW | CS_VREDRAW;
    wcex.lpfnWndProc    = WndProc;
    wcex.cbClsExtra     = 0;
    wcex.cbWndExtra     = 0;
    wcex.hInstance      = hInstance;
    wcex.hIcon          = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_MFCDEMO));
    wcex.hCursor        = LoadCursor(nullptr, IDC_ARROW);
    wcex.hbrBackground  = (HBRUSH)(COLOR_WINDOW+1);
    wcex.lpszMenuName   = MAKEINTRESOURCEW(IDC_MFCDEMO);
    wcex.lpszClassName  = szWindowClass;
    wcex.hIconSm        = LoadIcon(wcex.hInstance, MAKEINTRESOURCE(IDI_SMALL));

    return RegisterClassExW(&wcex);
}

//
//   函数: InitInstance(HINSTANCE, int)
//
//   目标: 保存实例句柄并创建主窗口
//
//   注释:
//
//        在此函数中，我们在全局变量中保存实例句柄并
//        创建和显示主程序窗口。
//
BOOL InitInstance(HINSTANCE hInstance, int nCmdShow)
{
   hInst = hInstance; // 将实例句柄存储在全局变量中

   HWND hWnd = CreateWindowW(szWindowClass, szTitle, WS_OVERLAPPEDWINDOW,
      CW_USEDEFAULT, 0, CW_USEDEFAULT, 0, nullptr, nullptr, hInstance, nullptr);

   if (!hWnd)
   {
      return FALSE;
   }

   ShowWindow(hWnd, nCmdShow);
   UpdateWindow(hWnd);

   return TRUE;
}

// 创建Rich Edit控件
void CreateRichEditControls(HWND hParent)
{
    RECT rcClient;
    GetClientRect(hParent, &rcClient);
    
    int nWidth = rcClient.right - rcClient.left;
    int nHeight = rcClient.bottom - rcClient.top;
    int nHalfWidth = nWidth / 2;

    // 创建静态文本标签
    hStatic1 = CreateWindowEx(0, L"STATIC", L"文件1", 
        WS_VISIBLE | WS_CHILD | SS_CENTER,
        10, 10, nHalfWidth - 20, 20,
        hParent, (HMENU)1001, hInst, NULL);

    hStatic2 = CreateWindowEx(0, L"STATIC", L"文件2", 
        WS_VISIBLE | WS_CHILD | SS_CENTER,
        nHalfWidth + 10, 10, nHalfWidth - 20, 20,
        hParent, (HMENU)1002, hInst, NULL);

    // 设置标签字体
    HFONT hFont = CreateFont(14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
    
    SendMessage(hStatic1, WM_SETFONT, (WPARAM)hFont, TRUE);
    SendMessage(hStatic2, WM_SETFONT, (WPARAM)hFont, TRUE);

    // 创建Rich Edit控件用于显示文件1
    hEdit1 = CreateWindowEx(WS_EX_CLIENTEDGE, MSFTEDIT_CLASS, L"",
        WS_VISIBLE | WS_CHILD | ES_MULTILINE | ES_READONLY | 
        WS_VSCROLL | WS_HSCROLL | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
        10, 35, nHalfWidth - 20, nHeight - 45,
        hParent, (HMENU)1003, hInst, NULL);

    // 创建Rich Edit控件用于显示文件2
    hEdit2 = CreateWindowEx(WS_EX_CLIENTEDGE, MSFTEDIT_CLASS, L"",
        WS_VISIBLE | WS_CHILD | ES_MULTILINE | ES_READONLY | 
        WS_VSCROLL | WS_HSCROLL | ES_AUTOVSCROLL | ES_AUTOHSCROLL,
        nHalfWidth + 10, 35, nHalfWidth - 20, nHeight - 45,
        hParent, (HMENU)1004, hInst, NULL);

    // 设置Rich Edit控件的字体
    HFONT hEditFont = CreateFont(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        DEFAULT_QUALITY, DEFAULT_PITCH | FF_MODERN, L"Consolas");
    
    CHARFORMAT cf = { 0 };
    cf.cbSize = sizeof(CHARFORMAT);
    cf.dwMask = CFM_FACE | CFM_SIZE;
    cf.yHeight = 14 * 20;
    wcscpy_s(cf.szFaceName, _countof(cf.szFaceName), L"Consolas");
    
    SendMessage(hEdit1, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
    SendMessage(hEdit2, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
}

// 打开文本文件
std::wstring OpenTextFile(HWND hWnd)
{
    OPENFILENAME ofn;
    WCHAR szFile[MAX_PATH] = { 0 };
    WCHAR szFilter[] = L"文本文件 (*.txt)\0*.txt\0所有文件 (*.*)\0*.*\0";

    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hWnd;
    ofn.lpstrFilter = szFilter;
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"选择文本文件";
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;

    if (GetOpenFileName(&ofn))
    {
        // 读取文件内容
        std::ifstream file(szFile, std::ios::binary);
        if (file.is_open())
        {
            std::string strContent((std::istreambuf_iterator<char>(file)),
                std::istreambuf_iterator<char>());
            file.close();

            // 转换为宽字符
            int nLen = MultiByteToWideChar(CP_UTF8, 0, strContent.c_str(), -1, NULL, 0);
            if (nLen > 0)
            {
                std::wstring wstrContent(nLen - 1, 0);
                MultiByteToWideChar(CP_UTF8, 0, strContent.c_str(), -1, &wstrContent[0], nLen);
                return wstrContent;
            }
            else
            {
                // 尝试使用ANSI编码
                nLen = MultiByteToWideChar(CP_ACP, 0, strContent.c_str(), -1, NULL, 0);
                if (nLen > 0)
                {
                    std::wstring wstrContent(nLen - 1, 0);
                    MultiByteToWideChar(CP_ACP, 0, strContent.c_str(), -1, &wstrContent[0], nLen);
                    return wstrContent;
                }
            }
        }
    }
    return L"";
}

// 分割字符串为行
std::vector<std::wstring> SplitLines(const std::wstring& str)
{
    std::vector<std::wstring> lines;
    std::wstring line;
    std::wistringstream stream(str);
    
    while (std::getline(stream, line))
    {
        // 移除回车符
        if (!line.empty() && line.back() == L'\r')
        {
            line.pop_back();
        }
        lines.push_back(line);
    }
    return lines;
}

// 连接行
std::wstring JoinLines(const std::vector<std::wstring>& lines)
{
    std::wstring result;
    for (const auto& line : lines)
    {
        result += line + L"\r\n";
    }
    return result;
}

// 计算最长公共子序列
std::vector<std::pair<int, int>> LCS(const std::vector<std::wstring>& lines1, const std::vector<std::wstring>& lines2)
{
    int m = lines1.size();
    int n = lines2.size();
    
    std::vector<std::vector<int>> dp(m + 1, std::vector<int>(n + 1, 0));
    
    for (int i = 1; i <= m; i++)
    {
        for (int j = 1; j <= n; j++)
        {
            if (lines1[i - 1] == lines2[j - 1])
            {
                dp[i][j] = dp[i - 1][j - 1] + 1;
            }
            else
            {
                dp[i][j] = max(dp[i - 1][j], dp[i][j - 1]);
            }
        }
    }
    
    // 回溯找到匹配的行
    std::vector<std::pair<int, int>> matches;
    int i = m, j = n;
    
    while (i > 0 && j > 0)
    {
        if (lines1[i - 1] == lines2[j - 1])
        {
            matches.push_back({ i - 1, j - 1 });
            i--;
            j--;
        }
        else if (dp[i - 1][j] > dp[i][j - 1])
        {
            i--;
        }
        else
        {
            j--;
        }
    }
    
    std::reverse(matches.begin(), matches.end());
    return matches;
}

// 比对文件
void CompareFiles()
{
    g_diffLines1.clear();
    g_diffLines2.clear();
    
    if (g_strFile1.empty() && g_strFile2.empty())
        return;
    
    std::vector<std::wstring> lines1 = SplitLines(g_strFile1);
    std::vector<std::wstring> lines2 = SplitLines(g_strFile2);
    
    // 初始化所有行为不同
    g_diffLines1.resize(lines1.size(), true);
    g_diffLines2.resize(lines2.size(), true);
    
    // 找到匹配的行
    std::vector<std::pair<int, int>> matches = LCS(lines1, lines2);
    
    // 标记匹配的行为相同
    for (const auto& match : matches)
    {
        g_diffLines1[match.first] = false;
        g_diffLines2[match.second] = false;
    }
}

// 设置Rich Edit文本和颜色
void SetRichEditText(HWND hRichEdit, const std::wstring& text, const std::vector<bool>& diffLines)
{
    std::vector<std::wstring> lines = SplitLines(text);
    
    // 清空现有内容
    SendMessage(hRichEdit, WM_SETTEXT, 0, (LPARAM)L"");
    
    CHARFORMAT cf = { 0 };
    cf.cbSize = sizeof(CHARFORMAT);
    cf.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE;
    cf.yHeight = 14 * 20;
    wcscpy_s(cf.szFaceName, _countof(cf.szFaceName), L"Consolas");
    
    for (size_t i = 0; i < lines.size(); i++)
    {
        // 设置颜色
        if (i < diffLines.size() && diffLines[i])
        {
            cf.crTextColor = RGB(255, 0, 0); // 红色 - 不同
        }
        else
        {
            cf.crTextColor = RGB(0, 0, 0); // 黑色 - 相同
        }
        
        SendMessage(hRichEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
        
        // 获取当前选择位置
        CHARRANGE cr;
        SendMessage(hRichEdit, EM_EXGETSEL, 0, (LPARAM)&cr);
        
        // 插入文本
        std::wstring lineWithNewline = lines[i] + L"\r\n";
        SendMessage(hRichEdit, EM_REPLACESEL, FALSE, (LPARAM)lineWithNewline.c_str());
    }
    
    // 滚动到顶部
    SendMessage(hRichEdit, EM_SETSEL, 0, 0);
    SendMessage(hRichEdit, EM_SCROLLCARET, 0, 0);
}

// 显示差异
void DisplayDiff()
{
    if (hEdit1 && !g_strFile1.empty())
    {
        SetRichEditText(hEdit1, g_strFile1, g_diffLines1);
    }
    
    if (hEdit2 && !g_strFile2.empty())
    {
        SetRichEditText(hEdit2, g_strFile2, g_diffLines2);
    }
}

//
//  函数: WndProc(HWND, UINT, WPARAM, LPARAM)
//
//  目标: 处理主窗口的消息。
//
//  WM_COMMAND  - 处理应用程序菜单
//  WM_PAINT    - 绘制主窗口
//  WM_DESTROY  - 发送退出消息并返回
//
//
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message)
    {
    case WM_CREATE:
        {
            // 创建Rich Edit控件
            CreateRichEditControls(hWnd);
        }
        break;
    case WM_SIZE:
        {
            // 调整控件大小
            if (hEdit1 && hEdit2 && hStatic1 && hStatic2)
            {
                RECT rcClient;
                GetClientRect(hWnd, &rcClient);
                
                int nWidth = rcClient.right - rcClient.left;
                int nHeight = rcClient.bottom - rcClient.top;
                int nHalfWidth = nWidth / 2;
                
                MoveWindow(hStatic1, 10, 10, nHalfWidth - 20, 20, TRUE);
                MoveWindow(hStatic2, nHalfWidth + 10, 10, nHalfWidth - 20, 20, TRUE);
                MoveWindow(hEdit1, 10, 35, nHalfWidth - 20, nHeight - 45, TRUE);
                MoveWindow(hEdit2, nHalfWidth + 10, 35, nHalfWidth - 20, nHeight - 45, TRUE);
            }
        }
        break;
    case WM_COMMAND:
        {
            int wmId = LOWORD(wParam);
            // 分析菜单选择:
            switch (wmId)
            {
            case IDM_ABOUT:
                DialogBox(hInst, MAKEINTRESOURCE(IDD_ABOUTBOX), hWnd, About);
                break;
            case IDM_EXIT:
                DestroyWindow(hWnd);
                break;
            case IDM_OPEN_FILE1:
                {
                    std::wstring content = OpenTextFile(hWnd);
                    if (!content.empty())
                    {
                        g_strFile1 = content;
                        if (g_strFile2.empty())
                        {
                            // 只打开了文件1，直接显示
                            SendMessage(hEdit1, WM_SETTEXT, 0, (LPARAM)g_strFile1.c_str());
                        }
                        else
                        {
                            // 两个文件都已打开，进行比对
                            CompareFiles();
                            DisplayDiff();
                        }
                    }
                }
                break;
            case IDM_OPEN_FILE2:
                {
                    std::wstring content = OpenTextFile(hWnd);
                    if (!content.empty())
                    {
                        g_strFile2 = content;
                        if (g_strFile1.empty())
                        {
                            // 只打开了文件2，直接显示
                            SendMessage(hEdit2, WM_SETTEXT, 0, (LPARAM)g_strFile2.c_str());
                        }
                        else
                        {
                            // 两个文件都已打开，进行比对
                            CompareFiles();
                            DisplayDiff();
                        }
                    }
                }
                break;
            default:
                return DefWindowProc(hWnd, message, wParam, lParam);
            }
        }
        break;
    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            EndPaint(hWnd, &ps);
        }
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        break;
    default:
        return DefWindowProc(hWnd, message, wParam, lParam);
    }
    return 0;
}

// “关于”框的消息处理程序。
INT_PTR CALLBACK About(HWND hDlg, UINT message, WPARAM wParam, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    switch (message)
    {
    case WM_INITDIALOG:
        return (INT_PTR)TRUE;

    case WM_COMMAND:
        if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        {
            EndDialog(hDlg, LOWORD(wParam));
            return (INT_PTR)TRUE;
        }
        break;
    }
    return (INT_PTR)FALSE;
}
