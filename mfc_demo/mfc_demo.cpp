// mfc_demo.cpp : 定义应用程序的入口点。
//

#include "framework.h"
#include "mfc_demo.h"
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <unordered_map>
#include <thread>
#include <atomic>

#define MAX_LOADSTRING 100

// 全局变量:
HINSTANCE hInst;                                // 当前实例
WCHAR szTitle[MAX_LOADSTRING];                  // 标题栏文本
WCHAR szWindowClass[MAX_LOADSTRING];            // 主窗口类名

HWND hEdit1, hEdit2;
HWND hStatic1, hStatic2;
std::wstring g_strFile1, g_strFile2;
std::vector<bool> g_diffLines1, g_diffLines2;
std::vector<std::wstring> g_lines1, g_lines2;
std::atomic<bool> g_isProcessing(false);

// 滚动同步相关变量
WNDPROC g_pOldEditProc1 = NULL;
WNDPROC g_pOldEditProc2 = NULL;
std::atomic<bool> g_isScrollingSync(false);

// 此代码模块中包含的函数的前向声明:
ATOM                MyRegisterClass(HINSTANCE hInstance);
BOOL                InitInstance(HINSTANCE, int);
LRESULT CALLBACK    WndProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK    About(HWND, UINT, WPARAM, LPARAM);

// 辅助函数声明
std::wstring OpenTextFile(HWND hWnd);
void CompareFilesFast();
void DisplayDiff();
std::vector<std::wstring> SplitLines(const std::wstring& str);
void SetRichEditTextFast(HWND hRichEdit, const std::wstring& text, const std::vector<bool>& diffLines);
void CreateRichEditControls(HWND hParent);
std::vector<size_t> HashLines(const std::vector<std::wstring>& lines);
void FindMatchingLines(const std::vector<size_t>& hash1, const std::vector<size_t>& hash2,
    std::vector<bool>& match1, std::vector<bool>& match2);
LRESULT CALLBACK EditSubclassProc1(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
LRESULT CALLBACK EditSubclassProc2(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
void SyncScrollPosition(HWND hSource, HWND hTarget);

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

    // 子类化Rich Edit控件以捕获滚动消息
    if (hEdit1)
    {
        g_pOldEditProc1 = (WNDPROC)SetWindowLongPtr(hEdit1, GWLP_WNDPROC, (LONG_PTR)EditSubclassProc1);
    }
    if (hEdit2)
    {
        g_pOldEditProc2 = (WNDPROC)SetWindowLongPtr(hEdit2, GWLP_WNDPROC, (LONG_PTR)EditSubclassProc2);
    }
}

// 简单的字符串哈希函数
size_t HashString(const std::wstring& str)
{
    size_t hash = 5381;
    for (wchar_t c : str)
    {
        hash = ((hash << 5) + hash) + c; // hash * 33 + c
    }
    return hash;
}

// 计算所有行的哈希值
std::vector<size_t> HashLines(const std::vector<std::wstring>& lines)
{
    std::vector<size_t> hashes;
    hashes.reserve(lines.size());
    for (const auto& line : lines)
    {
        hashes.push_back(HashString(line));
    }
    return hashes;
}

// 使用哈希快速查找匹配的行（基于贪心算法）
void FindMatchingLines(const std::vector<size_t>& hash1, const std::vector<size_t>& hash2,
    std::vector<bool>& match1, std::vector<bool>& match2)
{
    size_t m = hash1.size();
    size_t n = hash2.size();
    
    match1.assign(m, false);
    match2.assign(n, false);
    
    // 构建hash到行索引的映射（对于重复的行，只记录第一个）
    std::unordered_map<size_t, std::vector<size_t>> hashToLines2;
    for (size_t j = 0; j < n; j++)
    {
        hashToLines2[hash2[j]].push_back(j);
    }
    
    // 使用贪心算法：从前往后匹配
    size_t lastJ = 0;
    for (size_t i = 0; i < m; i++)
    {
        auto it = hashToLines2.find(hash1[i]);
        if (it != hashToLines2.end())
        {
            // 找到第一个 >= lastJ 的匹配行
            for (size_t j : it->second)
            {
                if (j >= lastJ)
                {
                    match1[i] = true;
                    match2[j] = true;
                    lastJ = j + 1;
                    break;
                }
            }
        }
    }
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
        std::ifstream file(szFile, std::ios::binary | std::ios::ate);
        if (file.is_open())
        {
            std::streampos size = file.tellg();
            file.seekg(0, std::ios::beg);
            
            std::string strContent(static_cast<size_t>(size), '\0');
            file.read(&strContent[0], size);
            file.close();

            // 转换为宽字符 - 先尝试UTF-8
            int nLen = MultiByteToWideChar(CP_UTF8, 0, strContent.c_str(), -1, NULL, 0);
            if (nLen > 1)
            {
                std::wstring wstrContent(nLen - 1, 0);
                MultiByteToWideChar(CP_UTF8, 0, strContent.c_str(), -1, &wstrContent[0], nLen);
                return wstrContent;
            }
            else
            {
                // 尝试使用ANSI编码
                nLen = MultiByteToWideChar(CP_ACP, 0, strContent.c_str(), -1, NULL, 0);
                if (nLen > 1)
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
    if (str.empty())
        return lines;
    
    lines.reserve(10000); // 预分配空间
    
    size_t pos = 0;
    size_t prev = 0;
    
    while ((pos = str.find_first_of(L"\r\n", prev)) != std::wstring::npos)
    {
        lines.push_back(str.substr(prev, pos - prev));
        
        // 处理 \r\n 组合
        if (str[pos] == L'\r' && pos + 1 < str.length() && str[pos + 1] == L'\n')
        {
            prev = pos + 2;
        }
        else
        {
            prev = pos + 1;
        }
    }
    
    // 添加最后一行
    if (prev < str.length())
    {
        lines.push_back(str.substr(prev));
    }
    else if (prev == str.length() && !str.empty())
    {
        // 文件以换行符结尾
        lines.push_back(L"");
    }
    
    return lines;
}

// 快速比对文件（使用基于哈希的贪心算法）
void CompareFilesFast()
{
    g_diffLines1.clear();
    g_diffLines2.clear();
    g_lines1.clear();
    g_lines2.clear();
    
    if (g_strFile1.empty() && g_strFile2.empty())
        return;
    
    // 分割行
    if (!g_strFile1.empty())
    {
        g_lines1 = SplitLines(g_strFile1);
        g_diffLines1.resize(g_lines1.size(), true);
    }
    
    if (!g_strFile2.empty())
    {
        g_lines2 = SplitLines(g_strFile2);
        g_diffLines2.resize(g_lines2.size(), true);
    }
    
    // 如果只有一个文件，不需要比对
    if (g_strFile1.empty() || g_strFile2.empty())
        return;
    
    // 计算哈希值
    std::vector<size_t> hash1 = HashLines(g_lines1);
    std::vector<size_t> hash2 = HashLines(g_lines2);
    
    // 查找匹配的行
    std::vector<bool> match1, match2;
    FindMatchingLines(hash1, hash2, match1, match2);
    
    // 标记差异行
    for (size_t i = 0; i < match1.size(); i++)
    {
        if (match1[i])
        {
            g_diffLines1[i] = false;
        }
    }
    
    for (size_t j = 0; j < match2.size(); j++)
    {
        if (match2[j])
        {
            g_diffLines2[j] = false;
        }
    }
}

// 快速设置Rich Edit文本和颜色
void SetRichEditTextFast(HWND hRichEdit, const std::wstring& text, const std::vector<bool>& diffLines)
{
    if (!hRichEdit)
        return;
    
    // 禁止重绘以提高性能
    SendMessage(hRichEdit, WM_SETREDRAW, FALSE, 0);
    
    // 先设置所有文本
    SendMessage(hRichEdit, WM_SETTEXT, 0, (LPARAM)text.c_str());
    
    // 设置默认字体和颜色（黑色）
    CHARFORMAT cf = { 0 };
    cf.cbSize = sizeof(CHARFORMAT);
    cf.dwMask = CFM_COLOR | CFM_FACE | CFM_SIZE;
    cf.crTextColor = RGB(0, 0, 0); // 黑色
    cf.yHeight = 14 * 20;
    wcscpy_s(cf.szFaceName, _countof(cf.szFaceName), L"Consolas");
    
    // 全选并应用默认格式
    SendMessage(hRichEdit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
    
    // 如果没有差异标记，直接返回
    if (diffLines.empty())
    {
        SendMessage(hRichEdit, WM_SETREDRAW, TRUE, 0);
        return;
    }
    
    // 计算每一行的起始和结束位置
    std::vector<long> lineStarts;
    lineStarts.reserve(diffLines.size() + 1);
    
    long pos = 0;
    lineStarts.push_back(0);
    
    for (size_t i = 0; i < text.length(); i++)
    {
        if (text[i] == L'\n')
        {
            pos = static_cast<long>(i + 1);
            if (lineStarts.size() <= diffLines.size())
            {
                lineStarts.push_back(pos);
            }
        }
    }
    
    // 确保有足够的行起始位置
    while (lineStarts.size() <= diffLines.size())
    {
        lineStarts.push_back(static_cast<long>(text.length()));
    }
    
    // 设置红色用于差异行
    cf.crTextColor = RGB(255, 0, 0); // 红色
    
    for (size_t i = 0; i < diffLines.size(); i++)
    {
        if (diffLines[i] && i < lineStarts.size() - 1)
        {
            long start = lineStarts[i];
            long end = lineStarts[i + 1];
            
            // 选中当前行并设置红色
            SendMessage(hRichEdit, EM_SETSEL, start, end);
            SendMessage(hRichEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
        }
    }
    
    // 滚动到顶部
    SendMessage(hRichEdit, EM_SETSEL, 0, 0);
    SendMessage(hRichEdit, EM_SCROLLCARET, 0, 0);
    
    // 恢复重绘
    SendMessage(hRichEdit, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hRichEdit, NULL, TRUE);
}

// 显示差异
void DisplayDiff()
{
    if (hEdit1 && !g_strFile1.empty())
    {
        SetRichEditTextFast(hEdit1, g_strFile1, g_diffLines1);
    }
    
    if (hEdit2 && !g_strFile2.empty())
    {
        SetRichEditTextFast(hEdit2, g_strFile2, g_diffLines2);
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
                    // 检查是否正在处理
                    if (g_isProcessing)
                    {
                        MessageBox(hWnd, L"正在处理文件，请稍候...", L"提示", MB_OK | MB_ICONINFORMATION);
                        break;
                    }
                    
                    std::wstring content = OpenTextFile(hWnd);
                    if (!content.empty())
                    {
                        g_strFile1 = content;
                        if (g_strFile2.empty())
                        {
                            // 只打开了文件1，直接显示
                            std::vector<bool> emptyDiff;
                            SetRichEditTextFast(hEdit1, g_strFile1, emptyDiff);
                        }
                        else
                        {
                            // 两个文件都已打开，进行比对
                            g_isProcessing = true;
                            SetCursor(LoadCursor(NULL, IDC_WAIT));
                            
                            CompareFilesFast();
                            DisplayDiff();
                            
                            SetCursor(LoadCursor(NULL, IDC_ARROW));
                            g_isProcessing = false;
                        }
                    }
                }
                break;
            case IDM_OPEN_FILE2:
                {
                    // 检查是否正在处理
                    if (g_isProcessing)
                    {
                        MessageBox(hWnd, L"正在处理文件，请稍候...", L"提示", MB_OK | MB_ICONINFORMATION);
                        break;
                    }
                    
                    std::wstring content = OpenTextFile(hWnd);
                    if (!content.empty())
                    {
                        g_strFile2 = content;
                        if (g_strFile1.empty())
                        {
                            // 只打开了文件2，直接显示
                            std::vector<bool> emptyDiff;
                            SetRichEditTextFast(hEdit2, g_strFile2, emptyDiff);
                        }
                        else
                        {
                            // 两个文件都已打开，进行比对
                            g_isProcessing = true;
                            SetCursor(LoadCursor(NULL, IDC_WAIT));
                            
                            CompareFilesFast();
                            DisplayDiff();
                            
                            SetCursor(LoadCursor(NULL, IDC_ARROW));
                            g_isProcessing = false;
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

// "关于"框的消息处理程序。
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

// 同步两个Rich Edit控件的垂直滚动位置
void SyncScrollPosition(HWND hSource, HWND hTarget)
{
    if (!hSource || !hTarget || g_isScrollingSync)
        return;
    
    g_isScrollingSync = true;
    
    // 获取源控件的滚动位置
    POINT ptSource = { 0 };
    SendMessage(hSource, EM_GETSCROLLPOS, 0, (LPARAM)&ptSource);
    
    // 设置目标控件的滚动位置
    POINT ptTarget = { 0, ptSource.y };
    SendMessage(hTarget, EM_SETSCROLLPOS, 0, (LPARAM)&ptTarget);
    
    g_isScrollingSync = false;
}

// Rich Edit控件1的子类化窗口过程
LRESULT CALLBACK EditSubclassProc1(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    // 先调用原始窗口过程
    LRESULT lResult = CallWindowProc(g_pOldEditProc1, hWnd, message, wParam, lParam);
    
    // 处理可能导致滚动的消息
    switch (message)
    {
    case WM_VSCROLL:
    case WM_MOUSEWHEEL:
    case WM_KEYDOWN:
    case WM_KEYUP:
        {
            // 对于按键消息，只处理可能导致滚动的键
            if (message == WM_KEYDOWN || message == WM_KEYUP)
            {
                switch (wParam)
                {
                case VK_UP:
                case VK_DOWN:
                case VK_PRIOR:
                case VK_NEXT:
                case VK_HOME:
                case VK_END:
                    break;
                default:
                    return lResult;
                }
            }
            
            // 同步滚动到另一个控件
            if (hEdit2 && !g_isScrollingSync)
            {
                SyncScrollPosition(hEdit1, hEdit2);
            }
        }
        break;
    
    case WM_DESTROY:
        {
            // 恢复原始窗口过程
            if (g_pOldEditProc1)
            {
                SetWindowLongPtr(hWnd, GWLP_WNDPROC, (LONG_PTR)g_pOldEditProc1);
                g_pOldEditProc1 = NULL;
            }
        }
        break;
    }
    
    return lResult;
}

// Rich Edit控件2的子类化窗口过程
LRESULT CALLBACK EditSubclassProc2(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    // 先调用原始窗口过程
    LRESULT lResult = CallWindowProc(g_pOldEditProc2, hWnd, message, wParam, lParam);
    
    // 处理可能导致滚动的消息
    switch (message)
    {
    case WM_VSCROLL:
    case WM_MOUSEWHEEL:
    case WM_KEYDOWN:
    case WM_KEYUP:
        {
            // 对于按键消息，只处理可能导致滚动的键
            if (message == WM_KEYDOWN || message == WM_KEYUP)
            {
                switch (wParam)
                {
                case VK_UP:
                case VK_DOWN:
                case VK_PRIOR:
                case VK_NEXT:
                case VK_HOME:
                case VK_END:
                    break;
                default:
                    return lResult;
                }
            }
            
            // 同步滚动到另一个控件
            if (hEdit1 && !g_isScrollingSync)
            {
                SyncScrollPosition(hEdit2, hEdit1);
            }
        }
        break;
    
    case WM_DESTROY:
        {
            // 恢复原始窗口过程
            if (g_pOldEditProc2)
            {
                SetWindowLongPtr(hWnd, GWLP_WNDPROC, (LONG_PTR)g_pOldEditProc2);
                g_pOldEditProc2 = NULL;
            }
        }
        break;
    }
    
    return lResult;
}
